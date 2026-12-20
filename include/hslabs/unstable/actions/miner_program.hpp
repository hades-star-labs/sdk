// Programming a Miner, as a player does in the game's UI: the Miner's program button (HUDButtonManager
// .OnProgramMinerClicked), the sectors then picked in order (PlacementPrompt.OnSectorClicked), and "program", shown
// once as many are picked as the Miner can clear (PlacementPrompt.OnProgramMinerClicked). The UI ignores a pick of the
// star's own sector, a sector with Cerberus or one the player cannot see; picking a sector picked already takes back
// the picks from it on.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

#include <utility>
#include <vector>

namespace hslabs::unstable::actions {

/// The sectors a Miner of the player's can be given at once (LogicMiningComponent.GetMaxMiningSectorsToClear), or 0
/// for a ship that is not a Miner.
int MinerProgramLength(game::Object *miner);

/// Plans the program of the player's `miner`: the sectors (the game's hex coordinates q, r) in the order it clears
/// them, exactly as many as MinerProgramLength, each one the UI takes and none twice. Sends nothing.
PlannedOrder PlanSetMinerProgram(game::Object *player, game::Object *system, game::Object *miner,
                                 const std::vector<std::pair<int, int>> &sectors);

}  // namespace hslabs::unstable::actions
