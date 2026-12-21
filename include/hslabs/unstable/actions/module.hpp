// Activating a ship's module as a player does in the game's UI, by picking the ship, pressing the module's button and,
// for a module that needs one, picking a target (ModuleButton2.OnModuleButtonClicked): a Miner's rocket at a static
// object, the shipment drone at a hex's object, a repair at a ship, and so on. The game checks the module
// (LogicModule.CanBeActivated) and builds the order (LogicCommandActivateModule). The UI's confirmations (a White
// Star's cooldown, the hydrogen spent) send nothing and are the UI's alone: calling the action is the player's
// go-ahead.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The order the UI would send, or why it would send none.
struct PlannedActivation {
    game::Handle Command;                 ///< LogicCommandActivateModule; empty when refused
    int HydrogenFP3 = 0;                  ///< what the activation costs
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// The target the module's button asks the player to pick after it is pressed.
enum class ModuleTarget { None, StaticObject, Ship, StaticObjectOrShip };

/// What the module's button allows before a target is picked: whether the player can activate it now, and if not why,
/// as the game's own check gives it (LogicModule.CanBeActivated: cooldown, active, hydrogen, the star).
struct ModuleReadiness {
    bool Ready = false;                        ///< the button can be pressed now
    ModuleTarget Target = ModuleTarget::None;  ///< when ready: what is still to be picked
    std::string Refusal;                       ///< why not, in the game's words when it has them
    std::optional<std::string> ReasonId;       ///< the game's text id for why not (TID_...), when it gives one
};

/// Checks the module as its button does before a target is picked, sending nothing.
ModuleReadiness CheckModule(game::Object *player, game::Object *ship, game::Object *module);

/// Plans the activation of the ship's module at `target` (null for a module that takes none) on the client's thread,
/// sending nothing. A light trade burst at home takes as its target the object whose shipments it clones. Refused for
/// now, as the UI sends other orders for them: a weapon link (PlanLinkWeapon, PlanUnlinkWeapon) and a corporation
/// flagship's module.
PlannedActivation PlanActivateModule(game::Object *player, game::Object *ship, game::Object *module,
                                     game::Object *target);

/// An activation planned and, when the game's checks took it, sent.
struct ActivationResult {
    PlannedActivation Plan;  ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Plans the activation and sends it through the client's own checks, as the UI sends it.
ActivationResult ActivateModule(game::Object *app, game::Object *player, game::Object *ship, game::Object *module,
                                game::Object *target);

}  // namespace hslabs::unstable::actions
