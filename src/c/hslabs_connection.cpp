// The C API's client over the stable one (hslabs.hpp): starting the runtime, opening a client on a state folder,
// connecting, the frame step, the connection's state, visiting a star, leaving and linking a device.
#include "capi_client.hpp"
#include "capi_outcome.hpp"

#include "../api/client_impl.hpp"

#include <hslabs/common/log.hpp>

#include <atomic>
#include <exception>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace hslabs::capi {

hslabs_client *WrapClient(unstable::game::Object *app, unstable::Callbacks *callbacks) {
    return new hslabs_client{Client::Impl::Wrap(app, callbacks)};
}

void ReleaseClient(hslabs_client *client) { delete client; }

void UseStartedRuntime() { detail::UseStartedRuntime(); }

}  // namespace hslabs::capi

namespace {

// The C program's log sink and its context (hslabs_set_log).
std::atomic<void (*)(const char *, int, void *)> logSink{nullptr};
std::atomic<void *> logContext{nullptr};

void ToLogSink(const char *line, bool fromClient) {
    if (auto sink = logSink.load()) sink(line, fromClient ? 1 : 0, logContext.load());
}

}  // namespace

using hslabs::capi::CopyText;
using hslabs::capi::Fill;

extern "C" {

void hslabs_set_log(void (*sink)(const char *line, int from_client, void *context), void *context) {
    logContext = context;
    logSink = sink;
    hslabs::log::SetSink(sink ? ToLogSink : nullptr);
}

void hslabs_set_send_gate(int (*gate)(const hslabs_message *message, void *context), void *context) {
    if (!gate) {
        hslabs::SetSendGate(nullptr);
        return;
    }
    hslabs::SetSendGate([gate, context](const hslabs::OutgoingMessage &message) {
        hslabs_message plain{message.Type, message.Name.c_str(), message.Command.c_str(), message.Target};
        return gate(&plain, context) != 0;
    });
}

void hslabs_set_message_listener(void (*listener)(const hslabs_connection_message *message, void *context),
                                 void *context) {
    if (!listener) {
        hslabs::SetMessageListener(nullptr);
        return;
    }
    hslabs::SetMessageListener([listener, context](const hslabs::ConnectionMessage &message) {
        hslabs_connection_message plain{
            message.FromServer ? 1 : 0, message.Type,      message.Name.c_str(),    message.Bytes.data(),
            int(message.Bytes.size()),  message.WireBytes, message.Withheld ? 1 : 0};
        listener(&plain, context);
    });
}

int hslabs_start(const char *library, char *error, int error_size) {
    try {
        if (!library) throw std::runtime_error("no library");
        hslabs::Client::Start(library);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

hslabs_result hslabs_open_client(const char *state, int report_android, hslabs_client **out, hslabs_outcome *outcome) {
    if (out) *out = nullptr;
    hslabs::Outcome result;
    try {
        if (!state) throw std::runtime_error("no state folder");
        auto *handle = new hslabs_client{hslabs::Client::Open(state, report_android != 0)};
        if (out) {
            *out = handle;
        } else {
            delete handle;
        }
        result.Status = hslabs::Result::Ok;
    } catch (const std::exception &failure) {
        result.Status = hslabs::Result::Failed;
        result.Reason = failure.what();
    }
    return Fill(outcome, result);
}

void hslabs_close_client(hslabs_client *handle) { delete handle; }

int hslabs_has_account(hslabs_client *handle) { return handle && handle->Self->HasAccount() ? 1 : 0; }

hslabs_result hslabs_connect(hslabs_client *handle, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client"));
    return Fill(outcome, handle->Self->Connect());
}

void hslabs_step(hslabs_client *handle) {
    if (handle) handle->Self->Step();
}

int hslabs_connection_state(hslabs_client *handle, hslabs_connection *connection) {
    if (!handle || !connection) return -1;
    try {
        hslabs::Connection state = handle->Self->State();
        *connection = hslabs_connection{};
        connection->connected = state.Connected ? 1 : 0;
        connection->logged_in = state.LoggedIn ? 1 : 0;
        connection->stars_loaded = state.StarsLoaded;
        connection->in_transition = state.InTransition ? 1 : 0;
        connection->star = state.Star;
        connection->quantum_star = state.QuantumStar;
        connection->lost = state.Lost ? 1 : 0;
        connection->lost_reason = state.LostReason;
        connection->lost_final = state.LostFinal ? 1 : 0;
        connection->maintenance = state.Maintenance ? 1 : 0;
        connection->reload_requested = state.ReloadRequested ? 1 : 0;
        CopyText(connection->lost_text, state.LostText);
        connection->status_received = state.StatusReceived ? 1 : 0;
        connection->white_star_count = (int)state.WhiteStars.size();
        for (size_t i = 0; i < state.WhiteStars.size() && i < 8; i++) connection->white_stars[i] = state.WhiteStars[i];
        connection->visit_refused = state.VisitRefused ? 1 : 0;
        return 0;
    } catch (const std::exception &) {
        return -1;
    }
}

hslabs_result hslabs_stop_visit(hslabs_client *handle, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->StopVisit());
}

hslabs_result hslabs_ask_star_status(hslabs_client *handle, int send, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->AskForStarStatus(send != 0));
}

hslabs_result hslabs_ask_held_orders(hslabs_client *handle, int64_t star, int send, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->AskForHeldOrders(star, send != 0));
}

hslabs_result hslabs_ask_members(hslabs_client *handle, int64_t corporation, int send, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->AskForMembers(corporation, send != 0));
}

hslabs_result hslabs_read_held_orders(hslabs_client *handle, hslabs_held_order *orders, int capacity, int *count,
                                      int *answers) {
    if (count) *count = 0;
    if (answers) *answers = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        int answered = 0;
        std::vector<hslabs::HeldOrder> held = handle->Self->HeldOrders(&answered);
        for (size_t i = 0; orders && i < held.size() && (int)i < capacity; i++) {
            orders[i] = hslabs_held_order{};
            orders[i].subtick = held[i].Subtick;
            orders[i].player = held[i].Player;
            CopyText(orders[i].command, held[i].Command);
            orders[i].target = held[i].Target;
        }
        if (count) *count = (int)held.size();
        if (answers) *answers = answered;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_member_levels(hslabs_client *handle, int64_t *players, int *levels, int capacity, int *count,
                                        int *answers) {
    if (count) *count = 0;
    if (answers) *answers = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        int answered = 0;
        std::map<int64_t, int> found = handle->Self->MemberLevels(&answered);
        int i = 0;
        for (const auto &[player, level] : found) {
            if (i < capacity) {
                if (players) players[i] = player;
                if (levels) levels[i] = level;
            }
            i++;
        }
        if (count) *count = i;
        if (answers) *answers = answered;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_record_fights(hslabs_client *handle, int on) {
    if (!handle) return;
    try {
        handle->Self->RecordFights(on != 0);
        if (!on) {
            handle->FightEvents.clear();
            handle->FightTallies.clear();
            handle->Departures.clear();
        }
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

hslabs_result hslabs_take_fight_events(hslabs_client *handle, hslabs_fight_event *events, int capacity, int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        for (hslabs::FightEvent &event : handle->Self->TakeFightEvents()) handle->FightEvents.push_back(event);
        int written = 0;
        while (events && written < capacity && !handle->FightEvents.empty()) {
            const hslabs::FightEvent &event = handle->FightEvents.front();
            hslabs_fight_event &out = events[written++];
            out = hslabs_fight_event{};
            out.kind = static_cast<int>(event.Kind);
            CopyText(out.ship, event.Ship);
            out.level = event.Level;
            out.owner = event.Owner;
            out.by = event.By;
            out.cost = event.Cost;
            handle->FightEvents.pop_front();
        }
        if (count) *count = written;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_take_fight_tallies(hslabs_client *handle, hslabs_fight_tally *tallies, int capacity, int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        for (hslabs::FightTally &tally : handle->Self->TakeFightTallies()) handle->FightTallies.push_back(tally);
        int written = 0;
        while (tallies && written < capacity && !handle->FightTallies.empty()) {
            const hslabs::FightTally &tally = handle->FightTallies.front();
            tallies[written++] = {tally.Player,        tally.ToCerberus,       tally.ToBases,          tally.Received,
                                  tally.HydrogenMined, tally.HydrogenUploaded, tally.HydrogenDelivered};
            handle->FightTallies.pop_front();
        }
        if (count) *count = written;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_take_departures(hslabs_client *handle, hslabs_departure *departures, int capacity, int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        for (hslabs::ShipDeparture &left : handle->Self->TakeDepartures()) handle->Departures.push_back(left);
        int written = 0;
        while (departures && written < capacity && !handle->Departures.empty()) {
            const hslabs::ShipDeparture &left = handle->Departures.front();
            hslabs_departure &out = departures[written++];
            out = hslabs_departure{};
            out.ship = left.Ship;
            out.owner = left.Owner;
            CopyText(out.type, left.Type);
            out.level = left.Level;
            out.drone = left.Drone ? 1 : 0;
            out.last_damager = left.LastDamager;
            out.how = static_cast<int>(left.How);
            handle->Departures.pop_front();
        }
        if (count) *count = written;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_player_corporation(hslabs_client *handle, int64_t player, int64_t *corporation) {
    if (corporation) *corporation = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<int64_t> found = handle->Self->PlayerCorporation(player);
        if (!found) return HSLABS_NOT_FOUND;
        if (corporation) *corporation = *found;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_ship_states(hslabs_client *handle, hslabs_rebuilt_ship *ships, int capacity, int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::vector<hslabs::RebuiltStar::Ship> states = handle->Self->ReadShipStates();
        for (size_t i = 0; ships && i < states.size() && (int)i < capacity; i++) {
            const hslabs::RebuiltStar::Ship &ship = states[i];
            hslabs_rebuilt_ship &out = ships[i];
            out = hslabs_rebuilt_ship{};
            out.id = ship.Id;
            out.owner = ship.Owner;
            CopyText(out.type, ship.Type);
            out.level = ship.Level;
            out.hp = ship.HP;
            out.max_hp = ship.MaxHP;
            out.last_damaged_by = ship.LastDamagedBy;
            out.jumping = ship.Jumping ? 1 : 0;
            out.destroyed_pending_jump = ship.DestroyedPendingJump ? 1 : 0;
            out.drone = ship.Drone ? 1 : 0;
            out.drone_lifetime_ticks = ship.DroneLifetimeTicks;
        }
        if (count) *count = (int)states.size();
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_visit_star(hslabs_client *handle, int64_t star, int send, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->VisitStar(star, send != 0));
}

int hslabs_link_device(const char *state, const char *code, int (*stop)(void *context), void *context, char *error,
                       int error_size) {
    try {
        if (!state || !code) throw std::runtime_error("the state folder and the code are both needed");
        std::function<bool()> asked;
        if (stop) asked = [stop, context] { return stop(context) != 0; };
        hslabs::Client::LinkDevice(state, code, asked);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_create_account(const char *state, int (*stop)(void *context), void *context, char *error, int error_size) {
    try {
        if (!state) throw std::runtime_error("the state folder is needed");
        std::function<bool()> asked;
        if (stop) asked = [stop, context] { return stop(context) != 0; };
        hslabs::Client::CreateAccount(state, asked);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_sign_in_with_steam_ticket(const char *state, const void *ticket, size_t ticket_size,
                                     int (*stop)(void *context), void *context, char *error, int error_size) {
    try {
        if (!state || !ticket) throw std::runtime_error("the state folder and the ticket are both needed");
        std::function<bool()> asked;
        if (stop) asked = [stop, context] { return stop(context) != 0; };
        const auto *bytes = static_cast<const uint8_t *>(ticket);
        hslabs::Client::SignInWithSteamTicket(state, std::vector<uint8_t>(bytes, bytes + ticket_size), asked);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_export_account(const char *state, char *login, int login_size, char *error, int error_size) {
    try {
        if (!state) throw std::runtime_error("the state folder is needed");
        std::string text = hslabs::account::Format(hslabs::Client::ExportAccount(state));
        if (!login || login_size <= 0 || text.size() >= size_t(login_size)) {
            throw std::runtime_error("the buffer cannot hold the login whole");
        }
        CopyText(login, login_size, text);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_startup_key_fingerprint(char *out, int out_size, char *error, int error_size) {
    try {
        std::string fingerprint = hslabs::Client::StartupKeyFingerprint();
        if (!out || out_size <= 0 || fingerprint.size() >= size_t(out_size)) {
            throw std::runtime_error("the buffer cannot hold the fingerprint whole");
        }
        CopyText(out, out_size, fingerprint);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_holds_startup_key(const void *data, size_t size, char *error, int error_size) {
    try {
        if (!data && size) throw std::runtime_error("no data");
        return hslabs::Client::HoldsStartupKey(data, size) ? 1 : 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

}  // extern "C"
