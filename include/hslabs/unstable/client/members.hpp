// The corporation's members as its screen gets them: LogicMessageAllianceInfo, the answer to
// LogicMessageAskForAllianceInfo. Their player infos carry the Red Star level a star's own player list leaves 0 for all
// but the logged-in player. The client hands the corporation only to its screen, so a hook on the message's handler
// loads the message's AllianceData itself, as the game does (LogicAllianceSaveData.GetRootAsLogicAllianceSaveData, then
// LogicAlliance.LoadFromFB), and keeps each member's level for the process.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <map>

namespace hslabs::unstable::members {

/// Hooks the answer's handler, once per process, before the first ask.
void Install();
/// Reads one answer and returns the levels it gave, by player id; keeps them.
std::map<int64_t, int> Read(game::Object *message);
/// Each member's Red Star level (LogicPlayerInfo.RSLevel: 1 plus their highest Red Star) the answers have given, by
/// player id.
std::map<int64_t, int> Levels();
/// How many answers have come.
int Answers();
/// Forgets the levels and answers, as a new process starts: for a program's tests that read an answer.
void Forget();

}  // namespace hslabs::unstable::members
