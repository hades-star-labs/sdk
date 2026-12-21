// Jumping a ship through the gate it is docked at, as a player does in the game's UI: through the corporation gate to
// the corporation's Quantum Star (JumpToQuantumStarDialog), or through any other gate to where it leads
// (JumpDialog), home from a Red Star among them. The UI's confirmations (shipments lost, a Miner's hydrogen, the
// hydrogen spent) send nothing and are the UI's alone: calling the action is the player's go-ahead.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The jump dialog's choices.
struct JumpOptions {
    /// The UI's "follow" toggle, written into the order: the player goes with the ship to the star it jumps to.
    bool Follow = false;
    /// The jump dialog's "jump all" toggle: every one of the player's ships docked at the gate jumps, drones aside (in
    /// a Yellow Star, disabled ones too). The dialog hides it in a White Star and a corporation star.
    bool All = false;
};

/// The order the UI would send, or why it would send none.
struct PlannedJump {
    game::Handle Command;  ///< LogicCommandActivateStargate; empty when refused
    int64_t Target = 0;    ///< the star it jumps to
    int HydrogenFP3 = 0;   ///< what the jump costs
    int Ships = 0;         ///< how many ships jump
    /// With follow, the UI then goes to the star jumped to (HUD.StartTransitionToSolarSystem, a visit), when the game
    /// has it follow at once (LogicGlobals.FollowJumpShipImmediately). The program makes the visit, as the UI would.
    bool VisitsTarget = false;
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Plans the jump of the player's ship on the client's thread, sending nothing. Jumps the UI makes through other
/// dialogs or orders are refused for now: from a Red, Blue or White Star scanner, a White Star base or a diplomacy
/// centre, and a corporation flagship's jump away from a star.
PlannedJump PlanJump(game::Object *player, game::Object *ship, const JumpOptions &options = {});

/// What a jump to the corporation's Quantum Star costs a ship, in whole hydrogen, for a player of the given Red Star
/// level (LogicPlayerInfo.RSLevel: 1 + their highest Red Star), as LogicCommandActivateStargate
/// .GetCorpStarJumpCostForShip reckons it: the level kept within 1 and the table's levels less 1, then the Red Star
/// table's QSJumpCosts_T, _M or _B by the ship's data index (0, 1, other) at that index.
int QuantumStarJumpCost(int shipDataIndex, int redStarLevel);

/// A jump planned and, when the game's checks took it, sent.
struct JumpResult {
    PlannedJump Plan;   ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Plans the jump and sends it through the client's own checks.
JumpResult Jump(game::Object *app, game::Object *player, game::Object *ship, const JumpOptions &options = {});

}  // namespace hslabs::unstable::actions
