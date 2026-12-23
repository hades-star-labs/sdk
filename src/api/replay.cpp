// Client::RecordReplay and ReadReplay: a hook on the star's tick samples each recording client's star with the
// unstable replay recorder, as the game's own code ticks it.
#include "client_impl.hpp"

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/replay_recorder.hpp>

#include <algorithm>
#include <memory>
#include <mutex>
#include <vector>

namespace hslabs {

namespace names = unstable::names;
namespace game = unstable::game;
using game::Object;

namespace detail {

// One client's recording: the replay of its star, started again when the client's star changes.
struct ReplayRecording {
    game::Ref App;
    double KeepSeconds = 0;
    std::mutex Lock;
    game::Handle System;
    std::unique_ptr<unstable::replay::Recorder> Recorder;
};

}  // namespace detail

namespace {

const game::MethodName Tick{names::LogicSolarSystem, "Tick", 0};
const game::MethodName CurrentSubtick{names::LogicSolarSystem, "get_CurrentSubtick", 0};
const game::FieldName PlayerName{names::LogicPlayer, "Name"};

std::mutex recordingsLock;
std::vector<std::weak_ptr<detail::ReplayRecording>> recordings;

using TickCode = void (*)(Object *);
TickCode originalTick;

// Samples the star for each recording whose client it is the star of. Nothing thrown here may reach the game: a
// recording that fails stops sampling until its client's star changes.
void Sample(detail::ReplayRecording &recording, Object *ticked) {
    Object *app = recording.App.Get();
    if (!app || ticked != names::CurrentSolarSystem.Read<Object *>(app)) return;
    Object *player = names::LocalPlayer.Read<Object *>(app);
    if (!player) return;
    game::LockGuard guard(recording.Lock);
    if (ticked != recording.System.Get()) {
        recording.System = game::Handle(ticked);
        recording.Recorder.reset();
        auto *name = PlayerName.Read<game::String *>(player);
        recording.Recorder = std::make_unique<unstable::replay::Recorder>(
            ticked, game::Run<int>(CurrentSubtick, ticked), names::PlayerId(player),
            name ? std::optional(game::Text(name)) : std::nullopt);
    }
    if (recording.Recorder) recording.Recorder->Sample();
}

void TickHook(Object *ticked) {
    originalTick(ticked);
    std::vector<std::shared_ptr<detail::ReplayRecording>> live;
    {
        game::LockGuard guard(recordingsLock);
        std::erase_if(recordings, [](const auto &recording) { return recording.expired(); });
        for (const auto &recording : recordings) {
            if (auto held = recording.lock()) live.push_back(std::move(held));
        }
    }
    for (const auto &recording : live) {
        try {
            Sample(*recording, ticked);
        } catch (const std::exception &) {
            game::LockGuard guard(recording->Lock);
            recording->Recorder.reset();
        }
    }
}

void Install() {
    static std::once_flag once;
    std::call_once(once, [] { game::Hook(Tick, TickHook, originalTick); });
}

}  // namespace

void Client::RecordReplay(bool on, double keepSeconds) {
    game::LockGuard guard(recordingsLock);
    if (!on) {
        impl_->Replay.reset();
        return;
    }
    if (!impl_->Replay) {
        impl_->Replay = std::make_shared<detail::ReplayRecording>();
        impl_->Replay->App = impl_->App;
        recordings.push_back(impl_->Replay);
    }
    impl_->Replay->KeepSeconds = std::max(0.0, keepSeconds);
    Install();
}

std::optional<hslabs::Replay> Client::ReadReplay() {
    std::shared_ptr<detail::ReplayRecording> recording = impl_->Replay;
    if (!recording) return std::nullopt;
    game::LockGuard guard(recording->Lock);
    if (!recording->Recorder || !recording->System.Get()) return std::nullopt;
    unstable::replay::Recorder &recorder = *recording->Recorder;
    if (recording->KeepSeconds > 0) recorder.KeepFramesFrom(recorder.Now() - recording->KeepSeconds);
    hslabs::Replay replay;
    replay.Star = names::SolarSystemId.Read<int64_t>(recording->System.Get());
    replay.Clock = recorder.Now();
    replay.Json = recorder.ToJson(replay.Star).dump();
    return replay;
}

}  // namespace hslabs
