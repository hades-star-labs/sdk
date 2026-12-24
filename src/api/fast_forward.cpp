// Client::RecordFastForwards and TakeFastForward: hooks on the star's fast-forward (FastForwardSystem) and on each of
// its steps (ProcessDelayedAddedAndRemovedObjects, which the fast-forward calls as each step ends) read the star with
// the views, for each recording client whose player owns the star, and for a rebuilt star loaded to record its own
// (RebuiltStar::LoadRecordingFastForward).
#include "client_impl.hpp"

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/views/star_views.hpp>

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace hslabs {

namespace names = unstable::names;
namespace game = unstable::game;
using game::Object;

namespace detail {

// One client's fast-forwards, recorded and not yet taken.
struct FastForwardRecording {
    game::Ref App;
    std::mutex Lock;
    std::deque<FastForward> Done;
};

}  // namespace detail

namespace {

constexpr int SampleEverySeconds = 5 * 60;

const game::MethodName FastForwardSystem{names::LogicSolarSystem, "FastForwardSystem", 1};
const game::MethodName ProcessDelayed{names::LogicSolarSystem, "ProcessDelayedAddedAndRemovedObjects", 0};
const game::MethodName IsInFastForward{names::LogicSolarSystem, "IsInFastForward", 0};
const game::FieldName SecondsIn{names::LogicSolarSystem, "m_secondsInFastForward"};
const game::FieldName OwnerPlayerId{names::LogicSolarSystem, "OwnerPlayerId"};

std::mutex recordingsLock;
std::vector<std::weak_ptr<detail::FastForwardRecording>> recordings;

// The fast-forward under way on this thread, if a client records it, or a rebuilt star's (To null).
struct UnderWay {
    std::shared_ptr<detail::FastForwardRecording> To;
    game::Handle System;
    game::Ref Player;
    FastForward Kept;
    int LastKept = 0;
};
thread_local std::unique_ptr<UnderWay> underWay;
// The rebuilt star whose fast-forward this thread records (RecordFastForward), and the record once it ends.
thread_local Object *rebuilding = nullptr;
thread_local std::optional<FastForward> rebuilt;

using FastForwardCode = void (*)(Object *, int);
using ProcessCode = void (*)(Object *);
FastForwardCode originalFastForward;
ProcessCode originalProcess;

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

// A client's states are read for its player, who owns the star; a rebuilt star's for the star's owner, by id.
void Keep(UnderWay &now, int secondsIn) {
    Object *system = now.System.Get();
    now.Kept.States.push_back(
        {secondsIn, now.Player.Get() ? views::ReadStar(system, now.Player.Get())
                                     : views::ReadStarForPlayerId(system, OwnerPlayerId.Read<int64_t>(system))});
    now.LastKept = secondsIn;
}

// The recording client whose player owns the star, if any.
void Begin(Object *system, int seconds) {
    underWay.reset();
    if (seconds <= 0) return;
    if (rebuilding == system) {
        auto made = std::make_unique<UnderWay>();
        made->System = game::Handle(system);
        made->Kept.Star = names::SolarSystemId.Read<int64_t>(system);
        made->Kept.Seconds = seconds;
        Keep(*made, 0);
        underWay = std::move(made);
        return;
    }
    int64_t owner = OwnerPlayerId.Read<int64_t>(system);
    std::vector<std::shared_ptr<detail::FastForwardRecording>> live;
    {
        game::LockGuard guard(recordingsLock);
        std::erase_if(recordings, [](const auto &recording) { return recording.expired(); });
        for (const auto &recording : recordings) {
            if (auto held = recording.lock()) live.push_back(std::move(held));
        }
    }
    for (const auto &recording : live) {
        Object *app = recording->App.Get();
        Object *player = app ? names::LocalPlayer.Read<Object *>(app) : nullptr;
        if (!player || names::PlayerId(player) != owner) continue;
        auto made = std::make_unique<UnderWay>();
        made->To = recording;
        made->System = game::Handle(system);
        made->Player = game::Ref(player);
        made->Kept.Star = names::SolarSystemId.Read<int64_t>(system);
        made->Kept.ArrivedMs = NowMs();
        made->Kept.Seconds = seconds;
        Keep(*made, 0);
        underWay = std::move(made);
        return;
    }
}

void Step(Object *system) {
    if (!underWay || underWay->System.Get() != system || !game::Run<bool>(IsInFastForward, system)) return;
    underWay->Kept.Steps++;
    int secondsIn = SecondsIn.Read<int>(system);
    if (secondsIn - underWay->LastKept >= SampleEverySeconds && secondsIn < underWay->Kept.Seconds)
        Keep(*underWay, secondsIn);
}

void End(Object *system) {
    if (!underWay || underWay->System.Get() != system) return;
    std::unique_ptr<UnderWay> done = std::move(underWay);
    Keep(*done, done->Kept.Seconds);
    if (!done->To) {
        rebuilt = std::move(done->Kept);
        return;
    }
    game::LockGuard guard(done->To->Lock);
    done->To->Done.push_back(std::move(done->Kept));
}

// The game's own code calls these. A failure stops that fast-forward's recording; nothing thrown may reach the game.
void FastForwardHook(Object *system, int seconds) {
    try {
        Begin(system, seconds);
    } catch (const std::exception &) {
        underWay.reset();
    }
    originalFastForward(system, seconds);
    try {
        End(system);
    } catch (const std::exception &) {
        underWay.reset();
    }
}

void ProcessHook(Object *system) {
    originalProcess(system);
    try {
        Step(system);
    } catch (const std::exception &) {
        underWay.reset();
    }
}

void Install() {
    static std::once_flag once;
    std::call_once(once, [] {
        game::Hook(FastForwardSystem, FastForwardHook, originalFastForward);
        game::Hook(ProcessDelayed, ProcessHook, originalProcess);
    });
}

}  // namespace

std::optional<FastForward> detail::RecordFastForward(Object *system, const std::function<void()> &run) {
    Install();
    rebuilding = system;
    rebuilt.reset();
    try {
        run();
    } catch (...) {
        rebuilding = nullptr;
        underWay.reset();
        throw;
    }
    rebuilding = nullptr;
    std::optional<FastForward> kept = std::move(rebuilt);
    rebuilt.reset();
    return kept;
}

void Client::RecordFastForwards(bool on) {
    game::LockGuard guard(recordingsLock);
    if (!on) {
        impl_->FastForwards.reset();
        return;
    }
    if (!impl_->FastForwards) {
        impl_->FastForwards = std::make_shared<detail::FastForwardRecording>();
        impl_->FastForwards->App = impl_->App;
        recordings.push_back(impl_->FastForwards);
    }
    Install();
}

std::optional<FastForward> Client::TakeFastForward() {
    std::shared_ptr<detail::FastForwardRecording> recording = impl_->FastForwards;
    if (!recording) return std::nullopt;
    game::LockGuard guard(recording->Lock);
    if (recording->Done.empty()) return std::nullopt;
    FastForward taken = std::move(recording->Done.front());
    recording->Done.pop_front();
    return taken;
}

}  // namespace hslabs
