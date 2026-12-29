// The stable client (hslabs.hpp): starting the runtime, opening a client on a state folder, connecting, the frame
// step, the connection's state, visiting a star, leaving and linking a device; then the actions and views, each on the
// star the client is in now, by the ids the game gives ships and objects.
#include "client_impl.hpp"
#include <hslabs/sim.hpp>
#include "../views/shipment_drone.hpp"

#include <hslabs/unstable/actions/artifact_storage.hpp>
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/actions/building_orders.hpp>
#include <hslabs/unstable/actions/planet_orders.hpp>
#include <hslabs/unstable/actions/looks.hpp>
#include <hslabs/unstable/actions/quantum_star.hpp>
#include <hslabs/unstable/actions/diplomacy.hpp>
#include <hslabs/unstable/actions/projectile.hpp>
#include <hslabs/unstable/actions/shipment_relay.hpp>
#include <hslabs/unstable/actions/ship_orders.hpp>
#include <hslabs/unstable/actions/jump.hpp>
#include <hslabs/unstable/actions/lane_link.hpp>
#include <hslabs/unstable/actions/module.hpp>
#include <hslabs/unstable/actions/miner_program.hpp>
#include <hslabs/unstable/actions/move.hpp>
#include <hslabs/unstable/actions/research.hpp>
#include <hslabs/unstable/actions/scan.hpp>
#include <hslabs/unstable/actions/shipments.hpp>
#include <hslabs/unstable/actions/ship_design.hpp>
#include <hslabs/unstable/actions/ship_repair.hpp>
#include <hslabs/unstable/actions/weapon_link.hpp>
#include <hslabs/unstable/client/chat.hpp>
#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/client/held_orders.hpp>
#include <hslabs/unstable/client/members.hpp>
#include <hslabs/unstable/client/outcomes.hpp>
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/events.hpp>
#include <hslabs/unstable/forecast.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/rebuilt_star.hpp>
#include <hslabs/unstable/replay_recorder.hpp>
#include <hslabs/unstable/views/star_views.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <thread>
#include <utility>

namespace hslabs {

namespace {

using unstable::Callbacks;
using unstable::game::Object;
namespace game = unstable::game;
namespace names = unstable::names;
namespace objects = unstable::objects;
namespace actions = unstable::actions;
namespace client = unstable::client;
namespace outcomes = unstable::outcomes;

const game::FieldName ModeManagerField{names::ClientApplication, "m_modeManager"};
const game::FieldName InTransition{names::ClientApplication, "m_inTransition"};
const game::ClassName ModeManager{"client_lib", "client_lib", "ModeManager"};
const game::MethodName ReceiveMessage{names::ClientApplication, "ReceiveMessage", 1};
const game::FieldName GenerationCounter{names::LogicSolarSystem, "m_planetGenerationSeed"};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::MethodName CrystalsForTime{GlobalsClass, "GetNumPremiumCurrencyForTime", 1};
const game::MethodName VisitSystem{ModeManager, "visitSystem", 1};
const game::MethodName CancelTransition{ModeManager, "CancelTransition", 0};

// The one client Open has open, and whether the runtime has started.
Client::Impl *opened = nullptr;
bool started = false;

Outcome Finish(Result status, std::string reason = "", std::optional<std::string> reasonId = std::nullopt) {
    Outcome outcome;
    outcome.Status = status;
    outcome.Reason = std::move(reason);
    outcome.ReasonId = std::move(reasonId);
    return outcome;
}

// Hands LogicCallbacks.Instance and ClientApplication.Instance back to whatever held them before the client opened.
void Restore(Client::Impl &impl) {
    impl.OwnCallbacks.reset();
    if (impl.PreviousInUse) impl.PreviousInUse->Use();
    names::CallbacksInstance.Write(nullptr, impl.PreviousCallbacks.Get());
    names::ApplicationInstance.Write(nullptr, impl.PreviousApp.Get());
}

const char *const InListener = "actions are made in the program's step, not in an event's listener";

// What every action starts from: the client's star and player now.
struct Here {
    Object *App = nullptr, *System = nullptr, *Player = nullptr;
};

// Runs a call with the client's star and player, turning anything thrown into Failed. On a forecast the star is its
// copy, and an order the actions send is scheduled there (forecast::Scheduling): one the copy refuses is Refused, with
// the game's reason.
template <typename Body>
Outcome Act(const Client::Impl &impl, Body body) {
    if (unstable::events::Dispatching()) return Finish(Result::Refused, InListener);
    try {
        Here here;
        here.App = impl.App.Get();
        if (here.App) {
            here.System = impl.Copy ? impl.Copy.Get() : names::CurrentSolarSystem.Read<Object *>(here.App);
            here.Player = impl.Copy ? impl.PlayerCopy.Get() : names::LocalPlayer.Read<Object *>(here.App);
        }
        if (!here.System || !here.Player) return Finish(Result::NoStar, "the client is in no star");
        if (!impl.Copy) return body(here);
        unstable::forecast::Scheduling scheduling(here.System, here.Player);
        Outcome outcome = body(here);
        if (outcome.Status == Result::NotSent && scheduling.Refusal()) {
            outcome.Status = Result::Refused;
            outcome.ReasonId = scheduling.Refusal();
            outcome.Reason = outcomes::Text(*scheduling.Refusal());
        }
        return outcome;
    } catch (const std::exception &error) {
        return Finish(Result::Failed, error.what());
    } catch (...) {
        return Finish(Result::Failed, "an unknown error");
    }
}

// The plan's outcome: refused with the game's reason, planned, or sent by `sendIt` (which returns whether it was).
template <typename Plan, typename SendIt>
Outcome Conclude(const Plan &plan, bool send, Outcome outcome, SendIt sendIt) {
    if constexpr (requires { plan.Command.Get(); }) {
        if (plan && plan.Command.Get()) outcome.Command = unstable::held_orders::CommandName(plan.Command.Get());
    }
    if (!plan) {
        outcome.Status = Result::Refused;
        outcome.Reason = plan.Refusal;
        outcome.ReasonId = plan.ReasonId;
    } else if (!send) {
        outcome.Status = Result::Planned;
    } else if (!sendIt()) {
        outcome.Status = Result::NotSent;
        outcome.Reason = "the game's client did not send the order";
    } else {
        outcome.Status = Result::Sent;
    }
    return outcome;
}

template <typename Plan, typename SendIt>
Outcome Conclude(const Plan &plan, bool send, SendIt sendIt) {
    return Conclude(plan, send, Outcome{}, sendIt);
}

Outcome Costing(int hydrogenFP3) {
    Outcome outcome;
    outcome.HydrogenFP3 = hydrogenFP3;
    return outcome;
}

Object *ShipOf(const Here &here, int id) { return objects::Ship(here.System, id); }

// What a planned order costs, in each currency it costs, and the time an upgrade takes.
Outcome Costs(const actions::PlannedOrder &plan) {
    Outcome outcome;
    outcome.HydrogenFP3 = plan.HydrogenFP3;
    outcome.Credits = plan.Credits;
    outcome.Crystals = plan.Crystals;
    outcome.Seconds = plan.Seconds;
    return outcome;
}
Object *ObjectOf(const Here &here, int id) { return objects::StaticObject(here.System, id); }

Outcome NotFound(const std::string &what, int id) {
    return Finish(Result::NotFound, "no " + what + " " + std::to_string(id) + " in the star");
}

template <typename PlanIt>
Outcome RouteOrder(const Client::Impl &impl, int ship, bool send, PlanIt planIt) {
    return Act(impl, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedRouteOrder plan = planIt(here.Player, found);
        return Conclude(plan, send, [&] { return actions::SendRouteOrder(here.App, std::move(plan)).Sent; });
    });
}

actions::ShipmentSort SortOf(ShipmentSort sort) { return static_cast<actions::ShipmentSort>(sort); }

template <typename PlanIt>
Outcome ShipmentOrder(const Client::Impl &impl, int transport, bool send, PlanIt planIt) {
    return Act(impl, [&](const Here &here) {
        Object *found = ShipOf(here, transport);
        if (!found) return NotFound("ship", transport);
        actions::PlannedShipmentOrder plan = planIt(here.Player, found);
        Outcome counted;
        counted.Shipments = (int)plan.Shipments.size();
        return Conclude(plan, send, counted,
                        [&] { return actions::SendShipmentOrder(here.App, std::move(plan)).Sent; });
    });
}

template <typename PlanIt>
Outcome StorageOrder(const Client::Impl &impl, int storage, bool send, PlanIt planIt) {
    return Act(impl, [&](const Here &here) {
        Object *found = ObjectOf(here, storage);
        if (!found) return NotFound("object", storage);
        actions::PlannedStorageOrder plan = planIt(here.Player, found);
        return Conclude(plan, send, Costing(plan.HydrogenFP3),
                        [&] { return actions::SendStorageOrder(here.App, std::move(plan)).Sent; });
    });
}

// A load or unload at the storage with the transport picked: negative for the dialog's first.
template <typename PlanIt>
Outcome ArtifactTransfer(const Client::Impl &impl, int storage, int transport, bool send, PlanIt planIt) {
    return Act(impl, [&](const Here &here) {
        Object *found = ObjectOf(here, storage);
        if (!found) return NotFound("object", storage);
        Object *picked = transport < 0 ? nullptr : ShipOf(here, transport);
        if (transport >= 0 && !picked) return NotFound("ship", transport);
        actions::PlannedStorageOrder plan = planIt(here.Player, found, picked);
        return Conclude(plan, send, [&] { return actions::SendStorageOrder(here.App, std::move(plan)).Sent; });
    });
}

}  // namespace

std::unique_ptr<Client> Client::Impl::Wrap(Object *app, unstable::Callbacks *callbacks) {
    auto impl = std::make_unique<Impl>();
    impl->App = game::Ref(app);
    impl->Callbacks = callbacks;
    return std::unique_ptr<Client>(new Client(std::move(impl)));
}

namespace detail {

void UseStartedRuntime() { started = true; }

}  // namespace detail

Client::Client(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

void Client::Start(const std::string &library) {
    if (started) throw std::runtime_error("the runtime has started already");
    game::Start(library);
    // The client's thread works with the game's objects from here on, in managed mode for good.
    static game::Entered *life = new game::Entered();  // held for the process's life
    (void)life;
    unstable::crypto::Install();
    outcomes::Install();
    started = true;
}

namespace {

// Starts the runtime from the game folder HSLABS_GAME names (its libHs.App.Android.so), when Start was not called.
void StartFromEnvironment() {
    if (started) return;
    const char *game = std::getenv("HSLABS_GAME");
    if (!game || !*game) {
        throw std::runtime_error("the runtime has not started: call Start, or set HSLABS_GAME to the game's folder");
    }
    const std::string folder(game);
    Client::Start(folder + "/libHs.App.Android.so");
}

}  // namespace

std::unique_ptr<Client> Client::Open(const std::string &state, bool reportAndroid) {
    StartFromEnvironment();
    if (opened) throw std::runtime_error("a client is open already: one at a time");
    auto impl = std::make_unique<Impl>();
    impl->PreviousCallbacks = game::Handle(names::CallbacksInstance.Read<Object *>(nullptr));
    impl->PreviousInUse = Callbacks::InUse();
    impl->PreviousApp = game::Handle(names::ApplicationInstance.Read<Object *>(nullptr));
    try {
        // LogicCallbacks.Instance is set before the client is made: its constructor calls OnStartup.
        impl->OwnCallbacks = std::make_unique<Callbacks>(state + "/csv");
        impl->Callbacks = impl->OwnCallbacks.get();
        impl->Callbacks->Use();
        if (reportAndroid) {
            client::AppPlatform.Write(nullptr, game::Call([] { return client::PlatformAndroid.As<uint8_t>()(); }));
        }
        impl->Handle = game::Handle(client::NewApp(state));
        impl->App = game::Ref(impl->Handle.Get());
        impl->Accounts = game::Handle(client::OpenAccount(state));
        client::CurrentAccountProvider.Write(nullptr, impl->Accounts.Get());
        impl->Ticker = std::make_unique<client::Ticker>(impl->Handle.Get());
    } catch (...) {
        Restore(*impl);
        throw;
    }
    opened = impl.get();
    return std::unique_ptr<Client>(new Client(std::move(impl)));
}

Client::~Client() {
    if (!impl_->OwnCallbacks) return;  // a wrapped client: the program that made it closes it
    try {
        if (impl_->Connected && impl_->Callbacks) {
            // The game never says goodbye once the server has ended the login, nor before it reloads its tables.
            if (impl_->Callbacks->LostReason() || impl_->Callbacks->ReloadRequested()) {
                client::ShutDown(impl_->Handle.Get());
            } else {
                client::Leave(impl_->Handle.Get());
            }
        }
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): closing goes on
    }
    Restore(*impl_);
    if (opened == impl_.get()) opened = nullptr;
}

namespace {

// Runs `work` (client::Link or client::CreateAccount) with callbacks of its own, the caller's stop asked on a thread
// of the library's own, as the work polls a flag. Throws with why when it does not succeed.
void RunAccountWork(const std::string &state, const std::function<bool()> &stop, const char *failed,
                    const std::function<int(Callbacks &, const std::atomic<bool> &)> &work) {
    StartFromEnvironment();
    if (opened) throw std::runtime_error("a client is open: close it first");
    game::Handle previous(names::CallbacksInstance.Read<Object *>(nullptr));
    Callbacks *previousInUse = Callbacks::InUse();
    Callbacks callbacks(state + "/csv");
    callbacks.Use();
    std::atomic<bool> stopping{false}, done{false};
    std::thread asker([&] {
        while (!done) {
            if (stop && stop()) stopping = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    });
    int result = 1;
    try {
        result = work(callbacks, stopping);
    } catch (...) {
        done = true;
        asker.join();
        if (previousInUse) previousInUse->Use();
        names::CallbacksInstance.Write(nullptr, previous.Get());
        throw;
    }
    done = true;
    asker.join();
    if (previousInUse) previousInUse->Use();
    names::CallbacksInstance.Write(nullptr, previous.Get());
    if (result != 0) throw std::runtime_error(stopping ? "stopped" : callbacks.LinkRefusal().value_or(failed));
}

}  // namespace

void Client::LinkDevice(const std::string &state, const std::string &code, std::function<bool()> stop) {
    RunAccountWork(state, stop, "the link did not complete",
                   [&](Callbacks &callbacks, const std::atomic<bool> &stopping) {
                       return client::Link(state, code, callbacks, stopping);
                   });
}

void Client::CreateAccount(const std::string &state, std::function<bool()> stop) {
    RunAccountWork(state, stop, "no account was made (the library's log says why)",
                   [&](Callbacks &callbacks, const std::atomic<bool> &stopping) {
                       return client::CreateAccount(state, callbacks, stopping);
                   });
}

void Client::SignInWithSteamTicket(const std::string &state, const std::vector<uint8_t> &ticket,
                                   std::function<bool()> stop) {
    if (ticket.empty() || ticket.size() > client::SteamTicketLimit) {
        throw std::runtime_error("a Steam login ticket holds 1 to " + std::to_string(client::SteamTicketLimit) +
                                 " bytes");
    }
    RunAccountWork(state, stop, "not signed in (the library's log says why)",
                   [&](Callbacks &callbacks, const std::atomic<bool> &stopping) {
                       return client::SignInWithSteamTicket(state, ticket, callbacks, stopping);
                   });
}

account::Login Client::ExportAccount(const std::string &state) {
    std::optional<account::Login> login;
    RunAccountWork(state, {}, "the folder holds no account the client can read",
                   [&](Callbacks &, const std::atomic<bool> &) {
                       login = client::ReadAccount(state);
                       return login ? 0 : 1;
                   });
    return *login;
}

std::string Client::StartupKeyFingerprint() {
    StartFromEnvironment();
    return unstable::crypto::StartupKeyFingerprint(unstable::crypto::ReadStartupKey());
}

bool Client::HoldsStartupKey(const void *data, size_t size) {
    StartFromEnvironment();
    static const unstable::crypto::StartupKey key = unstable::crypto::ReadStartupKey();
    return unstable::crypto::HoldsStartupKey(key, std::string_view(static_cast<const char *>(data), size));
}

bool Client::HasAccount() const {
    try {
        return impl_->Accounts.Get() && client::HasAccount(impl_->Accounts.Get());
    } catch (const std::exception &) {
        return false;
    }
}

Outcome Client::Connect() {
    try {
        if (!impl_->OwnCallbacks) return Finish(Result::Failed, "only a client Open made connects");
        if (impl_->Connected) return Finish(Result::Refused, "the client is connected already");
        if (impl_->Replayed) return Finish(Result::Refused, "a client that replayed a recording stays offline");
        if (!HasAccount()) return Finish(Result::NotFound, "the state folder holds no account: link one first");
        impl_->Callbacks->Reset();
        client::ConnectAndLogIn(impl_->Handle.Get(), impl_->Accounts.Get(), *impl_->Callbacks);
        impl_->Connected = true;
        return Finish(Result::Sent);
    } catch (const std::exception &failure) {
        return Finish(Result::Failed, failure.what());
    }
}

void Client::Step() {
    if (impl_->Ticker) impl_->Ticker->Step();
}

Connection Client::State() const {
    Connection connection;
    connection.Connected = impl_->Connected;
    Object *app = impl_->App.Get();
    connection.InTransition = app && InTransition.Read<bool>(app);
    Object *star = app ? names::CurrentSolarSystem.Read<Object *>(app) : nullptr;
    connection.Star = star ? names::SolarSystemId.Read<int64_t>(star) : 0;
    if (!impl_->Callbacks) return connection;
    Callbacks &callbacks = *impl_->Callbacks;
    connection.LoggedIn = callbacks.LoggedIn();
    connection.StarsLoaded = callbacks.StarsLoaded();
    connection.QuantumStar = callbacks.QuantumStarId();
    std::optional<int> lost = callbacks.LostReason();
    connection.Lost = lost.has_value();
    connection.LostReason = lost.value_or(0);
    connection.LostFinal = lost && client::IsFinal(lost);
    connection.Maintenance = client::IsMaintenance(lost);
    connection.ReloadRequested = callbacks.ReloadRequested();
    if (lost) connection.LostText = client::Describe(lost);
    connection.StatusReceived = callbacks.StatusReceived();
    connection.WhiteStars = callbacks.WhiteStarIds();
    connection.VisitRefused = callbacks.VisitRefused();
    return connection;
}

Outcome Client::VisitStar(int64_t star, bool send) {
    if (unstable::events::Dispatching()) return Finish(Result::Refused, InListener);
    if (impl_->Copy) return Finish(Result::Refused, "a forecast visits no star");
    try {
        Object *app = impl_->App.Get();
        if (!app) return Finish(Result::NoStar, "no client");
        if (impl_->Callbacks && !impl_->Callbacks->LoggedIn()) {
            return Finish(Result::Refused, "the client is not logged in");
        }
        Object *modes = ModeManagerField.Read<Object *>(app);
        if (!modes) return Finish(Result::Refused, "the client has no star map yet");
        if (InTransition.Read<bool>(app)) return Finish(Result::Refused, "the client is on its way to a star");
        Object *current = names::CurrentSolarSystem.Read<Object *>(app);
        if (current && names::SolarSystemId.Read<int64_t>(current) == star) {
            return Finish(Result::Refused, "the client is in that star already");
        }
        if (!send) return Finish(Result::Planned);
        if (impl_->Callbacks) impl_->Callbacks->SetVisitRefused(false);
        game::Invoke([&] { VisitSystem.As<void>()[modes](star); });
        return Finish(Result::Sent);
    } catch (const std::exception &failure) {
        return Finish(Result::Failed, failure.what());
    }
}

Outcome Client::StopVisit() {
    if (unstable::events::Dispatching()) return Finish(Result::Refused, InListener);
    if (impl_->Copy) return Finish(Result::Refused, "a forecast visits no star");
    try {
        Object *app = impl_->App.Get();
        if (!app) return Finish(Result::NoStar, "no client");
        Object *modes = ModeManagerField.Read<Object *>(app);
        if (!modes || !InTransition.Read<bool>(app)) return Finish(Result::Refused, "no visit is under way");
        game::Invoke([&] { CancelTransition.As<void>()[modes](); });
        if (impl_->Callbacks) impl_->Callbacks->SetVisitRefused(true);
        return Finish(Result::Sent);
    } catch (const std::exception &failure) {
        return Finish(Result::Failed, failure.what());
    }
}

namespace {

// Sends a message of the client's own, made by `fill`, when the client is logged in; plans it otherwise.
Outcome AskServer(Client::Impl &impl, const unstable::messages::MessageClass &type, bool send,
                  const std::function<void(Object *)> &fill) {
    if (unstable::events::Dispatching()) return Finish(Result::Refused, InListener);
    if (impl.Copy) return Finish(Result::Refused, "a forecast asks the server nothing");
    try {
        Object *app = impl.App.Get();
        if (!app) return Finish(Result::NoStar, "no client");
        if (impl.Callbacks && !impl.Callbacks->LoggedIn())
            return Finish(Result::Refused, "the client is not logged in");
        if (!send) return Finish(Result::Planned);
        game::Invoke([&] {
            Object *message = client::NewMessage(type);
            if (fill) fill(message);
            client::Send(app, message);
        });
        return Finish(Result::Sent);
    } catch (const std::exception &failure) {
        return Finish(Result::Failed, failure.what());
    }
}

}  // namespace

Outcome Client::AskForStarStatus(bool send) {
    return AskServer(*impl_, unstable::messages::AskForWhiteStarStatus, send, nullptr);
}

Outcome Client::AskForHeldOrders(int64_t star, bool send) {
    static const game::FieldName requestStar{unstable::messages::FutureCommandsForAllianceRequest.Class(),
                                             "StarSystemId"};
    return AskServer(*impl_, unstable::messages::FutureCommandsForAllianceRequest, send,
                     [&](Object *message) { requestStar.Write<int64_t>(message, star); });
}

Outcome Client::AskForMembers(int64_t corporation, bool send) {
    static const game::FieldName allianceId{unstable::messages::AskForAllianceInfo.Class(), "AllianceId"};
    unstable::members::Install();
    return AskServer(*impl_, unstable::messages::AskForAllianceInfo, send,
                     [&](Object *message) { allianceId.Write<int64_t>(message, corporation); });
}

void Client::RecordFights(bool on) {
    if (on) {
        unstable::fights::Install();
        if (!impl_->Fights) impl_->Fights = std::make_unique<unstable::fights::Tracker>();
        if (!impl_->Departures) impl_->Departures = std::make_unique<unstable::fights::Departures>();
    } else {
        impl_->Fights.reset();
        impl_->Departures.reset();
    }
    unstable::fights::Count(on);
}

std::vector<FightEvent> Client::TakeFightEvents() {
    std::vector<FightEvent> taken;
    if (!impl_->Fights) return taken;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        for (const unstable::fights::Event &event : impl_->Fights->Step(here.System)) {
            taken.push_back(
                {static_cast<FightEventKind>(event.What), event.Ship, event.Level, event.Owner, event.By, event.Cost});
        }
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return taken;
}

std::vector<FightTally> Client::TakeFightTallies() {
    std::vector<FightTally> taken;
    for (const auto &[player, tally] : unstable::fights::Take()) {
        taken.push_back({player, tally.ToCerberus, tally.ToBases, tally.Received, tally.HydrogenMined,
                         tally.HydrogenUploaded, tally.HydrogenDelivered});
    }
    return taken;
}

std::vector<ShipDeparture> Client::TakeDepartures() {
    std::vector<ShipDeparture> taken;
    if (!impl_->Departures) return taken;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        for (unstable::fights::Departure &left :
             impl_->Departures->Take(names::SolarSystemId.Read<int64_t>(here.System))) {
            taken.push_back({left.Ship, left.Owner, std::move(left.Type), left.Level, left.Drone, left.LastDamager,
                             static_cast<DepartureKind>(left.How)});
        }
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return taken;
}

std::vector<RebuiltStar::Ship> Client::ReadShipStates() const {
    std::vector<RebuiltStar::Ship> ships;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        ships = detail::ShipStates(here.System);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return ships;
}

std::optional<hslabs::Replay> Client::ReadReplayNow() const {
    static const game::FieldName PlayerName{names::LogicPlayer, "Name"};
    static const game::MethodName CurrentSubtick{names::LogicSolarSystem, "get_CurrentSubtick", 0};
    std::optional<hslabs::Replay> replay;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        std::optional<std::string> name;
        if (auto *text = PlayerName.Read<game::String *>(here.Player)) name = game::Text(text);
        unstable::replay::Recorder recorder(here.System, game::Run<int>(CurrentSubtick, here.System),
                                            names::PlayerId(here.Player), name);
        recorder.Sample();
        replay = hslabs::Replay{names::SolarSystemId.Read<int64_t>(here.System), 0,
                                recorder.ToJson(names::SolarSystemId.Read<int64_t>(here.System)).dump()};
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::NoStar) return std::nullopt;
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return replay;
}

std::optional<int64_t> Client::PlayerCorporation(int64_t player) const {
    std::optional<int64_t> corporation;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        corporation = objects::AllianceOf(here.System, player);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return corporation;
}

std::vector<HeldOrder> Client::HeldOrders(int *answers) const {
    std::vector<HeldOrder> orders;
    if (answers) *answers = 0;
    if (!impl_->Callbacks) return orders;
    if (answers) *answers = impl_->Callbacks->HeldAnswers();
    for (const unstable::held_orders::HeldOrder &held : impl_->Callbacks->HeldOrders()) {
        std::string command = held.Command;
        orders.push_back({held.Subtick, held.Player, command, held.Target});
    }
    return orders;
}

std::map<int64_t, int> Client::MemberLevels(int *answers) const {
    if (answers) *answers = unstable::members::Answers();
    return unstable::members::Levels();
}

Outcome Client::MoveShip(int ship, int destination, bool departLater, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        Object *to = ObjectOf(here, destination);
        if (!to) return NotFound("object", destination);
        actions::MoveOptions options;
        options.DepartLater = departLater;
        actions::PlannedMove plan = actions::PlanMove(found, to, options);
        return Conclude(plan, send, Costing(plan.HydrogenFP3), [&] {
            if (!client::SendCommand(here.App, plan.Command.Get())) return false;
            actions::RecordMove(plan);
            return true;
        });
    });
}

Outcome Client::RemoveLastWaypoint(int ship, bool send) {
    return RouteOrder(*impl_, ship, send, actions::PlanRemoveLastWaypoint);
}

Outcome Client::DepartNow(int ship, bool send) { return RouteOrder(*impl_, ship, send, actions::PlanDepartNow); }

Outcome Client::CancelDeparture(int ship, bool send) {
    return RouteOrder(*impl_, ship, send, actions::PlanCancelDeparture);
}

// A module of the ship by slot, as the actions take it.
Object *SlotModule(Object *ship, int slot) {
    game::Refs modules = objects::SlotModules(ship);
    return slot < 0 || size_t(slot) >= modules.size() ? nullptr : modules[slot].Get();
}

Outcome Client::LinkWeapon(int ship, int slot, int target, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        Object *module = SlotModule(found, slot);
        if (!module) return NotFound("module in slot", slot);
        Object *picked = ShipOf(here, target);
        if (!picked) return NotFound("ship", target);
        actions::PlannedOrder plan = actions::PlanLinkWeapon(here.Player, here.System, found, module, picked);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::UnlinkWeapon(int ship, int slot, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        Object *module = SlotModule(found, slot);
        if (!module) return NotFound("module in slot", slot);
        actions::PlannedOrder plan = actions::PlanUnlinkWeapon(here.Player, here.System, found, module);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::BuyBuilding(const std::string &type, views::Point at, std::optional<views::Point> second, bool send) {
    return Act(*impl_, [&](const Here &here) {
        std::optional<objects::Vector2> secondPlace;
        if (second) secondPlace = objects::Vector2{second->X, second->Y};
        actions::PlannedOrder plan =
            actions::PlanBuyBuilding(here.Player, here.System, type, objects::Vector2{at.X, at.Y}, secondPlace);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::MoveBuilding(int building, views::Point to, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, building);
        if (!found) return NotFound("building", building);
        actions::PlannedOrder plan =
            actions::PlanMoveBuilding(here.Player, here.System, found, objects::Vector2{to.X, to.Y});
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::CheckBuildingPlace(const std::string &type, views::Point at) const {
    return Act(*impl_, [&](const Here &here) {
        std::optional<std::string> refused =
            actions::BuildingPlaceRefused(here.Player, here.System, type, objects::Vector2{at.X, at.Y});
        if (!refused) return Finish(Result::Ok);
        return Finish(Result::Refused, outcomes::Text(*refused), *refused);
    });
}

template <typename PlanIt>
Outcome PlanetOrder(const Client::Impl &impl, int planet, bool send, PlanIt planIt) {
    return Act(impl, [&](const Here &here) {
        Object *found = ObjectOf(here, planet);
        if (!found) return NotFound("planet", planet);
        actions::PlannedOrder plan = planIt(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::ColonizePlanet(int planet, bool send) {
    return PlanetOrder(*impl_, planet, send, actions::PlanColonizePlanet);
}

Outcome Client::UpgradePlanet(int planet, bool send) {
    return PlanetOrder(*impl_, planet, send, actions::PlanUpgradePlanet);
}

Outcome Client::FinishPlanetUpgradeNow(int planet, bool send) {
    return PlanetOrder(*impl_, planet, send, actions::PlanFinishPlanetUpgradeNow);
}

Outcome Client::RenameShip(int ship, const std::string &name, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanRenameShip(here.Player, here.System, found, name);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RenameObject(int object, const std::string &name, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, object);
        if (!found) return NotFound("object", object);
        actions::PlannedOrder plan = actions::PlanRenameObject(here.Player, here.System, found, name);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::DisbandShip(int ship, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanDisbandShip(here.Player, here.System, found);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SetModuleAutoActivate(int ship, int slot, bool on, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanSetModuleAutoActivate(here.Player, here.System, found, slot, on);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::InstallModule(int ship, int slot, const std::string &type, ModuleForm form, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanInstallModule(here.Player, here.System, found, slot, type,
                                                                static_cast<actions::ModuleForm>(form));
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::CustomizePlanet(int planet, int appearance, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, planet);
        if (!found) return NotFound("planet", planet);
        actions::PlannedOrder plan = actions::PlanCustomizePlanet(here.Player, here.System, found, appearance);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::CustomizeStar(int appearance, bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanCustomizeStar(here.Player, here.System, appearance);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RushQuantumStarReveal(int hours, bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanRushQuantumStarReveal(here.Player, here.System, hours);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RefreshQuantumStarShip(int ship, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanRefreshQuantumStarShip(here.Player, here.System, found);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::ActivateShipmentRelay(int q, int r, int level, bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanActivateShipmentRelay(here.Player, here.System, q, r, level);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::ActivateStarHarvester(bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanActivateStarHarvester(here.Player, here.System);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SetProjectileWaypoint(int ship, int to, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *destination = ObjectOf(here, to);
        if (!destination) return NotFound("object", to);
        actions::PlannedOrder plan = actions::PlanSetProjectileWaypoint(here.Player, here.System, ship, destination);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SetArtifactPermission(int64_t contact, ArtifactPermission permission, bool allow, bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanSetArtifactPermission(
            here.Player, here.System, contact, static_cast<actions::ArtifactPermission>(permission), allow);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::BuildShip(const std::string &type, int design, bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanBuildShip(here.Player, here.System, type, design);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SwapModules(int ship, int slot, int other, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanSwapModules(here.Player, here.System, found, slot, other);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::ActivateModule(int ship, int slot, int target, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        game::Refs modules = objects::SlotModules(found);
        if (slot < 0 || size_t(slot) >= modules.size() || !modules[slot].Get()) return NotFound("module in slot", slot);
        Object *picked = nullptr;
        if (target >= 0) {
            picked = ObjectOf(here, target);
            if (!picked) picked = ShipOf(here, target);
            if (!picked) return NotFound("target", target);
        }
        actions::PlannedActivation plan = actions::PlanActivateModule(here.Player, found, modules[slot].Get(), picked);
        return Conclude(plan, send, Costing(plan.HydrogenFP3),
                        [&] { return client::SendCommand(here.App, plan.Command.Get()); });
    });
}

Outcome Client::Jump(int ship, bool follow, bool all, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::JumpOptions options;
        options.Follow = follow;
        options.All = all;
        actions::PlannedJump plan = actions::PlanJump(here.Player, found, options);
        Outcome outcome = Costing(plan.HydrogenFP3);
        outcome.Ships = plan.Ships;
        outcome.VisitsTarget = plan.VisitsTarget;
        outcome.TargetStar = plan.Target;
        return Conclude(plan, send, outcome, [&] { return client::SendCommand(here.App, plan.Command.Get()); });
    });
}

namespace {

const game::ClassName HexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::MethodName GetSector{HexGridMap, "GetSector", 2};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};

Object *SectorOf(const Here &here, int q, int r) {
    return game::Run<Object *>(GetSector, HexGrid.Read<Object *>(here.System), q, r);
}

Outcome NoSector(int q, int r) {
    return Finish(Result::NotFound, "no sector " + std::to_string(q) + "," + std::to_string(r) + " in the star");
}

Outcome ScanOrder(const Here &here, const actions::PlannedScanOrder &plan, bool send) {
    Outcome outcome;
    outcome.Credits = plan.Credits;
    outcome.Crystals = plan.Crystals;
    outcome.Seconds = plan.Seconds;
    outcome.Scanner = plan.Scanner;
    return Conclude(plan, send, outcome, [&] { return client::SendCommand(here.App, plan.Command.Get()); });
}

}  // namespace

Outcome Client::ScanSector(int q, int r, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *sector = SectorOf(here, q, r);
        if (!sector) return NoSector(q, r);
        return ScanOrder(here, actions::PlanScanSector(here.Player, here.System, sector), send);
    });
}

Outcome Client::ScanSectorWith(int scanner, int q, int r, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, scanner);
        if (!found) return NotFound("scanner", scanner);
        Object *sector = SectorOf(here, q, r);
        if (!sector) return NoSector(q, r);
        return ScanOrder(here, actions::PlanScanSector(here.Player, here.System, sector, found), send);
    });
}

Outcome Client::FinishScanNow(int scanner, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, scanner);
        if (!found) return NotFound("scanner", scanner);
        return ScanOrder(here, actions::PlanFinishScanNow(here.Player, here.System, found), send);
    });
}

Outcome Client::ClaimResearch(int station, int slot, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanClaimResearch(here.Player, here.System, found, slot);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SetMinerProgram(int miner, const std::vector<std::pair<int, int>> &sectors, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, miner);
        if (!found) return NotFound("ship", miner);
        actions::PlannedOrder plan = actions::PlanSetMinerProgram(here.Player, here.System, found, sectors);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::LinkWarpLanes(int hub, int other, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *from = ObjectOf(here, hub);
        if (!from) return NotFound("hub", hub);
        Object *to = ObjectOf(here, other);
        if (!to) return NotFound("hub", other);
        actions::PlannedOrder plan = actions::PlanLinkWarpLanes(here.Player, here.System, from, to);
        return Conclude(plan, send, Costing(plan.HydrogenFP3),
                        [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

std::vector<int> Client::DesignsForShip(int ship) {
    std::vector<int> designs;
    Act(*impl_, [&](const Here &here) {
        if (Object *found = ShipOf(here, ship)) designs = actions::DesignsForShip(here.Player, found);
        return Outcome{};
    });
    return designs;
}

int Client::QuantumStarJumpCost(int ship, int redStarLevel) {
    int cost = -1;
    Act(*impl_, [&](const Here &here) {
        if (Object *found = ShipOf(here, ship)) {
            cost = actions::QuantumStarJumpCost(objects::DataIndex(objects::ShipData(found)), redStarLevel);
        }
        return Outcome{};
    });
    return cost;
}

Outcome Client::UnlinkWarpLane(int hub, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, hub);
        if (!found) return NotFound("hub", hub);
        actions::PlannedOrder plan = actions::PlanUnlinkWarpLane(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RelinkAllWarpLanes(bool send) {
    return Act(*impl_, [&](const Here &here) {
        actions::PlannedOrder plan = actions::PlanRelinkAllWarpLanes(here.Player, here.System);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::UpgradeBuilding(int building, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, building);
        if (!found) return NotFound("building", building);
        actions::PlannedOrder plan = actions::PlanUpgradeBuilding(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::FinishConstructionNow(int building, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, building);
        if (!found) return NotFound("building", building);
        actions::PlannedOrder plan = actions::PlanFinishConstructionNow(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::CancelConstruction(int building, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, building);
        if (!found) return NotFound("building", building);
        actions::PlannedOrder plan = actions::PlanCancelConstruction(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RepairShipNow(int ship, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanRepairShipNow(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::FinishResearchNow(int station, int slot, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanFinishResearchNow(here.Player, here.System, found, slot);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::FinishAllResearchNow(int station, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanFinishAllResearchNow(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SalvageResearch(int station, int slot, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanSalvageResearch(here.Player, here.System, found, slot);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SalvageShipArtifacts(int station, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanSalvageShipArtifacts(here.Player, here.System, found);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::SwapResearch(int station, int a, int b, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ObjectOf(here, station);
        if (!found) return NotFound("station", station);
        actions::PlannedOrder plan = actions::PlanSwapResearch(here.Player, here.System, found, a, b);
        return Conclude(plan, send, Costs(plan), [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::RefitFromDesign(int ship, int design, bool send) {
    return Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound("ship", ship);
        actions::PlannedOrder plan = actions::PlanRefitFromDesign(here.Player, here.System, found, design);
        return Conclude(plan, send, [&] { return actions::SendPlannedOrder(here.App, plan); });
    });
}

Outcome Client::LoadShipment(int transport, int shipment, bool send) {
    return ShipmentOrder(*impl_, transport, send, [&](Object *player, Object *ship) {
        return actions::PlanLoadShipment(player, ship, shipment);
    });
}

Outcome Client::UnloadShipment(int transport, int shipment, bool send) {
    return ShipmentOrder(*impl_, transport, send, [&](Object *player, Object *ship) {
        return actions::PlanUnloadShipment(player, ship, shipment);
    });
}

Outcome Client::LoadAllShipments(int transport, ShipmentSort sort, bool send) {
    return ShipmentOrder(*impl_, transport, send, [&](Object *player, Object *ship) {
        return actions::PlanLoadAllShipments(player, ship, SortOf(sort));
    });
}

Outcome Client::LoadSimilarShipments(int transport, ShipmentSort sort, bool send) {
    return ShipmentOrder(*impl_, transport, send, [&](Object *player, Object *ship) {
        return actions::PlanLoadSimilarShipments(player, ship, SortOf(sort));
    });
}

Outcome Client::UnloadAllShipments(int transport, bool send) {
    return ShipmentOrder(*impl_, transport, send, actions::PlanUnloadAllShipments);
}

Outcome Client::LoadArtifact(int storage, int artifact, int transport, bool send) {
    return ArtifactTransfer(*impl_, storage, transport, send, [&](Object *player, Object *at, Object *ship) {
        return actions::PlanLoadArtifact(player, at, artifact, ship);
    });
}

Outcome Client::UnloadArtifact(int storage, int artifact, int transport, bool send) {
    return ArtifactTransfer(*impl_, storage, transport, send, [&](Object *player, Object *at, Object *ship) {
        return actions::PlanUnloadArtifact(player, at, artifact, ship);
    });
}

Outcome Client::DepositTransferHydrogen(int station, bool send) {
    return StorageOrder(*impl_, station, send, actions::PlanDepositTransferHydrogen);
}

Outcome Client::SetQuantumTransfer(int station, bool enabled, bool send) {
    return StorageOrder(*impl_, station, send, [&](Object *player, Object *building) {
        return actions::PlanSetQuantumTransfer(player, building, enabled);
    });
}

Outcome Client::SwapStoredArtifacts(int storage, int artifact, int other, bool send) {
    return StorageOrder(*impl_, storage, send, [&](Object *player, Object *building) {
        return actions::PlanSwapStoredArtifacts(player, building, artifact, other);
    });
}

Outcome Client::LockStoredArtifact(int storage, int artifact, bool locked, bool send) {
    return StorageOrder(*impl_, storage, send, [&](Object *player, Object *building) {
        return actions::PlanLockStoredArtifact(player, building, artifact, locked);
    });
}

std::optional<views::StarView> Client::ReadStar() const {
    std::optional<views::StarView> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::ReadStar(here.System, here.Player);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<int> Client::Counter() const {
    std::optional<int> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = GenerationCounter.Read<int>(here.System);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<std::vector<int>> Client::MovePath(int ship, int destination) const {
    std::optional<std::vector<int>> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        Object *to = ObjectOf(here, destination);
        if (!found || !to) return Finish(Result::Ok);
        actions::PlannedMove plan = actions::PlanMove(found, to);
        if (!plan) return Finish(Result::Ok);
        read.emplace();
        if (plan.Path) {
            for (Object *hub : *plan.Path) read->push_back(objects::ObjectId(hub));
        }
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<views::LegView> Client::Leg(int from, int to) const {
    std::optional<views::LegView> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        Object *a = ObjectOf(here, from);
        Object *b = ObjectOf(here, to);
        if (!a || !b) return Finish(Result::Ok);
        views::LegView leg;
        objects::Vector2 docks[2] = {objects::DockPosition(a), objects::DockPosition(b)};
        leg.Straight = objects::Distance(docks[0], docks[1]);
        leg.CrossesUnexplored = objects::PassesThroughEmptySector(here.System, docks[0], docks[1]);
        leg.Distance = leg.Straight;
        std::optional<game::Refs> lanes = a == b ? std::nullopt : actions::LanePath(here.System, a, b);
        if (lanes && !lanes->empty()) {
            leg.Distance = objects::Distance(docks[0], objects::DockPosition((*lanes)[0]));
            for (size_t i = 0; i < lanes->size(); i++) {
                leg.Hubs.push_back(objects::ObjectId((*lanes)[i]));
                if (i > 0 && !actions::JumpsLane((*lanes)[i - 1], (*lanes)[i])) {
                    leg.Distance +=
                        objects::Distance(objects::DockPosition((*lanes)[i - 1]), objects::DockPosition((*lanes)[i]));
                }
            }
        }
        read = std::move(leg);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<std::pair<int, int>> Client::SectorAt(views::Point position) const {
    std::optional<std::pair<int, int>> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::details::SectorAt(here.System, position);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<std::vector<std::pair<int, int>>> Client::DroneSectors(int q, int r) const {
    std::optional<std::vector<std::pair<int, int>>> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::details::DroneSectors(here.System, q, r);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<int> Client::DesignHold(int ship, int design) const {
    std::optional<int> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        std::vector<Object *> designs = actions::Designs(here.Player);
        if (!found || design < 0 || design >= (int)designs.size() || !designs[design]) return Finish(Result::Ok);
        read = views::details::DesignHold(here.Player, found, designs[design]);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::string Client::TablesChecksum() const {
    static const game::FieldName csvHashes{names::ClientApplication, "m_csvHashes"};
    static const game::ClassName hashesClass{"Logic", "Logic", "CsvHashes"};
    static const game::MethodName overallMd5{hashesClass, "get_OverallMD5", 0};
    Object *app = impl_->App.Get();
    Object *hashes = app ? csvHashes.Read<Object *>(app) : nullptr;
    if (!hashes) return "";
    std::vector<uint8_t> md5 = game::Bytes(game::Run<game::ByteArray *>(overallMd5, hashes));
    std::string text;
    for (uint8_t byte : md5) {
        char two[3];
        std::snprintf(two, sizeof two, "%02x", byte);
        text += two;
    }
    return text;
}

std::optional<int> CrystalsForSeconds(int seconds) {
    try {
        if (!objects::Tables() || !objects::Globals()) return std::nullopt;
        return game::Run<int>(CrystalsForTime, objects::Globals(), seconds);
    } catch (const std::exception &) {
        return std::nullopt;
    }
}

int Client::CrystalsForSeconds(int seconds) const {
    int crystals = 0;
    Outcome outcome = Act(*impl_, [&](const Here &) {
        crystals = game::Run<int>(CrystalsForTime, objects::Globals(), seconds);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return crystals;
}

std::optional<views::PlayerView> Client::ReadPlayer() const {
    std::optional<views::PlayerView> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::ReadPlayer(here.Player);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

views::TablesView Client::ReadTables() const {
    try {
        return views::ReadTables();
    } catch (const std::exception &error) {
        throw std::runtime_error(error.what());
    }
}

std::optional<views::BuildingQuoteView> Client::QuoteBuilding(const std::string &type) const {
    std::optional<views::BuildingQuoteView> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::QuoteBuilding(here.System, names::PlayerId(here.Player), type);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::vector<views::ChatLineView> Client::ReadChat(ChatPage page) const {
    unstable::chat::PageLines kept = unstable::chat::Read(static_cast<unstable::chat::Page>(page));
    if (page != ChatPage::StarSystem) return kept.Lines;
    // The star system page's lines are those of the star the client is in, read on the game's thread.
    int64_t star = 0;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        star = names::SolarSystemId.Read<int64_t>(here.System);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    if (outcome.Status != Result::Ok || star != kept.Star) return {};
    return kept.Lines;
}

Outcome Client::SendChat(ChatPage page, const std::string &text, bool send) {
    if (impl_->Copy) return Finish(Result::Refused, "a forecast sends no chat");
    return Act(*impl_, [&](const Here &here) {
        unstable::chat::PlannedLine plan =
            unstable::chat::PlanLine(static_cast<unstable::chat::Page>(page), here.System, here.Player, text);
        if (!plan.Message.Get()) return Finish(Result::Refused, plan.Refusal);
        if (!send) return Finish(Result::Planned);
        unstable::client::Send(here.App, plan.Message.Get());
        return Finish(Result::Sent);
    });
}

std::optional<std::vector<views::InfoRowView>> Client::ReadInfo(int object) const {
    std::optional<std::vector<views::InfoRowView>> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::ReadInfo(here.System, here.Player, object);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

std::optional<std::vector<views::DesignView>> Client::ReadDesigns() const {
    std::optional<std::vector<views::DesignView>> read;
    Outcome outcome = Act(*impl_, [&](const Here &here) {
        read = views::ReadDesigns(here.Player);
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return read;
}

// sim.hpp's forecasts: a client on copies of the star and the player, and the changes only a forecast takes.
struct SimAccess {
    static const Client::Impl &Of(const Client &client) { return *client.impl_; }
    static std::unique_ptr<Client> Make(std::unique_ptr<Client::Impl> impl) {
        return std::unique_ptr<Client>(new Client(std::move(impl)));
    }
};

namespace sim {

namespace {

const char *const NotAForecast = "only a forecast is simulated";

// Runs `body` with the forecast's star and player, or refuses a client that is not a forecast.
template <typename Body>
Outcome OnForecast(const Client &forecast, Body body) {
    const Client::Impl &impl = SimAccess::Of(forecast);
    if (!impl.Copy) return Finish(Result::Refused, NotAForecast);
    return Act(impl, body);
}

// Runs `body` with the shipment list of `holder`, or NotFound.
template <typename Body>
Outcome WithShipments(Client &forecast, int holder, Body body) {
    return OnForecast(forecast, [&](const Here &here) {
        game::List<Object *> *list = unstable::forecast::Shipments(here.System, holder);
        if (!list) return NotFound("holder of shipments", holder);
        return body(here, list);
    });
}

// Runs `body` with shipment `shipment` in `holder`, or NotFound.
template <typename Body>
Outcome WithShipment(Client &forecast, int holder, int shipment, Body body) {
    return WithShipments(forecast, holder, [&](const Here &here, game::List<Object *> *list) {
        Object *found = unstable::forecast::FindShipment(list, shipment);
        if (!found) return NotFound("shipment", shipment);
        return body(here, list, found);
    });
}

}  // namespace

std::unique_ptr<Client> Forecast(const Client &client) {
    std::unique_ptr<Client> forecast;
    Outcome outcome = Act(SimAccess::Of(client), [&](const Here &here) {
        auto impl = std::make_unique<Client::Impl>();
        impl->App = game::Ref(here.App);
        impl->Copy = game::Handle(unstable::forecast::Copy(here.System));
        impl->PlayerCopy = game::Handle(unstable::forecast::CopyPlayer(here.Player));
        forecast = SimAccess::Make(std::move(impl));
        return Finish(Result::Ok);
    });
    if (outcome.Status == Result::Failed) throw std::runtime_error(outcome.Reason);
    return forecast;
}

bool IsForecast(const Client &client) { return static_cast<bool>(SimAccess::Of(client).Copy); }

Outcome Tick(Client &forecast, int ticks, const std::function<bool(int)> &step) {
    return OnForecast(forecast, [&](const Here &here) {
        for (int tick = 1; tick <= ticks; tick++) {
            unstable::forecast::Tick(here.System);
            if (step && !step(tick)) break;
        }
        return Finish(Result::Ok);
    });
}

Outcome PlayTimeAway(Client &forecast, int seconds) {
    return OnForecast(forecast, [&](const Here &here) {
        unstable::forecast::PlayTimeAway(here.System, seconds);
        return Finish(Result::Ok);
    });
}

Outcome RollCounter(Client &forecast, int rolls) {
    return OnForecast(forecast, [&](const Here &here) {
        unstable::forecast::RollCounter(here.System, rolls);
        return Finish(Result::Ok);
    });
}

Outcome RevealSector(Client &forecast, int scanner, int q, int r) {
    return OnForecast(forecast, [&](const Here &here) {
        if (!unstable::forecast::RevealSector(here.System, scanner, q, r)) return NotFound("scanner", scanner);
        return Finish(Result::Ok);
    });
}

Outcome SetCredits(Client &forecast, int credits) {
    return OnForecast(forecast, [&](const Here &here) {
        unstable::forecast::SetCredits(here.Player, credits);
        return Finish(Result::Ok);
    });
}

Outcome PlaceBuilding(Client &forecast, const std::string &type, views::Point at, int *building) {
    return OnForecast(forecast, [&](const Here &here) {
        Object *placed = unstable::forecast::PlaceBuilding(here.System, names::PlayerId(here.Player), type, at.X, at.Y);
        if (!placed) return Finish(Result::NotFound, "no building type " + type);
        if (building) *building = objects::ObjectId(placed);
        return Finish(Result::Ok);
    });
}

Outcome AddCredits(Client &forecast, int credits) {
    return OnForecast(forecast, [&](const Here &here) {
        unstable::forecast::AddCredits(here.Player, credits);
        return Finish(Result::Ok);
    });
}

Outcome SetHydrogen(Client &forecast, int hydrogen) {
    return OnForecast(forecast, [&](const Here &here) {
        unstable::forecast::SetHydrogen(here.Player, hydrogen);
        return Finish(Result::Ok);
    });
}

Outcome RemoveDesign(Client &forecast, int design) {
    return OnForecast(forecast, [&](const Here &here) {
        if (!unstable::forecast::RemoveDesign(here.Player, design)) return NotFound("saved design", design);
        return Finish(Result::Ok);
    });
}

Outcome AddShipment(Client &forecast, int holder, const NewShipment &shipment) {
    return WithShipments(forecast, holder, [&](const Here &, game::List<Object *> *list) {
        if (unstable::forecast::FindShipment(list, shipment.Id)) {
            return Finish(Result::Refused, "the holder has a shipment with that id already");
        }
        game::Handle made(unstable::forecast::NewShipment(shipment.Id, shipment.Destination, shipment.Reward));
        unstable::forecast::AddShipment(list, made.Get());
        return Finish(Result::Ok);
    });
}

Outcome RemoveShipment(Client &forecast, int holder, int shipment) {
    return WithShipment(forecast, holder, shipment, [&](const Here &, game::List<Object *> *list, Object *found) {
        unstable::forecast::RemoveShipment(list, found);
        return Finish(Result::Ok);
    });
}

Outcome MoveShipment(Client &forecast, int from, int to, int shipment) {
    return WithShipment(forecast, from, shipment, [&](const Here &here, game::List<Object *> *list, Object *found) {
        game::List<Object *> *into = unstable::forecast::Shipments(here.System, to);
        if (!into) return NotFound("holder of shipments", to);
        game::Handle held(found);
        unstable::forecast::RemoveShipment(list, found);
        unstable::forecast::AddShipment(into, held.Get());
        return Finish(Result::Ok);
    });
}

Outcome SetShipmentAside(Client &forecast, int holder, int shipment) {
    const Client::Impl &impl = SimAccess::Of(forecast);
    if (impl.Aside.count(shipment)) return Finish(Result::Refused, "a shipment with that id is set aside already");
    return WithShipment(forecast, holder, shipment, [&](const Here &, game::List<Object *> *list, Object *found) {
        impl.Aside.emplace(shipment, game::Handle(found));
        unstable::forecast::RemoveShipment(list, found);
        return Finish(Result::Ok);
    });
}

Outcome LandShipment(Client &forecast, int shipment, int holder) {
    const Client::Impl &impl = SimAccess::Of(forecast);
    return WithShipments(forecast, holder, [&](const Here &, game::List<Object *> *list) {
        auto kept = impl.Aside.find(shipment);
        if (kept == impl.Aside.end()) return NotFound("shipment set aside", shipment);
        if (unstable::forecast::FindShipment(list, shipment)) {
            return Finish(Result::Refused, "the holder has a shipment with that id already");
        }
        unstable::forecast::AddShipment(list, kept->second.Get());
        impl.Aside.erase(kept);
        return Finish(Result::Ok);
    });
}

Outcome SetShipmentDestination(Client &forecast, int holder, int shipment, int destination) {
    return WithShipment(forecast, holder, shipment, [&](const Here &, game::List<Object *> *, Object *found) {
        unstable::forecast::SetDestination(found, destination);
        return Finish(Result::Ok);
    });
}

Outcome SetArtifact(Client &forecast, int holder, int shipment, int level, int slots) {
    return WithShipment(forecast, holder, shipment, [&](const Here &, game::List<Object *> *, Object *found) {
        if (!unstable::forecast::SetArtifact(found, level, slots)) {
            return Finish(Result::Refused, "the shipment carries no artifact");
        }
        return Finish(Result::Ok);
    });
}

Outcome RemoveWaitingArtifact(Client &forecast, int station) {
    return OnForecast(forecast, [&](const Here &here) {
        Object *building = objects::StaticObject(here.System, station);
        if (!building) return NotFound("research station", station);
        if (!unstable::forecast::RemoveWaitingArtifact(here.System, station)) {
            return Finish(Result::Refused, "no artifact waits at the research station");
        }
        return Finish(Result::Ok);
    });
}

}  // namespace sim

Outcome Client::Replay(const std::vector<uint8_t> &bytes) {
    if (unstable::events::Dispatching()) return Finish(Result::Refused, InListener);
    if (impl_->Copy) return Finish(Result::Refused, "a forecast takes no messages");
    if (impl_->Connected) return Finish(Result::Refused, "the client is connected");
    try {
        Object *app = impl_->App.Get();
        if (!app) return Finish(Result::NoStar, "no client");
        game::Handle message(unstable::rebuilt::Unpack(bytes));
        if (!message) return Finish(Result::NotFound, "the bytes are no message of the game's");
        impl_->Replayed = true;
        game::Invoke([&] { ReceiveMessage.As<void>()[app](message.Get()); });
        return Finish(Result::Ok);
    } catch (const std::exception &failure) {
        return Finish(Result::Failed, failure.what());
    }
}

}  // namespace hslabs
