// Scanning a sector of a Yellow Star with a scanner, and finishing a scan at once for crystals, as a player does in the
// game's UI (HUDButtonManager): a scanner's "explore" button and the sector then picked (PickSectorToExplore), or a
// sector's own button, which takes the scanner the game finds for it (OnExploreSector); and "finish now" on the
// scanner or on the sector it scans (OnFinishSectorExploreNow). The UI's confirmations of the credits, time and
// crystals send nothing and are the UI's alone: calling the action is the player's go-ahead. Where the UI would offer
// to buy missing credits or crystals (BuyMissingResourcesDialog, NotEnoughCrystalsDialog), the action refuses.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The order the UI would send, or why it would send none.
struct PlannedScanOrder {
    game::Handle
        Command;          ///< LogicUnlockYellowStarSectorCommand or LogicCommandSpeedUpSectorUnlock; empty when refused
    int Scanner = 0;      ///< the scanner's object id
    int Credits = 0;      ///< what a scan costs (LogicUnlockYellowStarSectorCommand.GetCost)
    int Seconds = 0;      ///< how long a scan takes (GetUnlockTime)
    int Crystals = 0;     ///< what finishing a scan at once costs (GetPremiumCurrencyCost)
    std::string Refusal;  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.
    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Plans a scan of `sector` (a LogicSector of `system`) by the player's `scanner`, as the scanner's explore button
/// and the sector picked: refused when the scanner is busy, the sector already explored, or the scanner not the one
/// the game would reveal it with. Sends nothing.
PlannedScanOrder PlanScanSector(game::Object *player, game::Object *system, game::Object *sector,
                                game::Object *scanner);
/// Plans a scan of `sector` as the sector's own button does: by the scanner the game finds for it
/// (GetAvailableScannerToRevealSector), refused when there is none. Sends nothing.
PlannedScanOrder PlanScanSector(game::Object *player, game::Object *system, game::Object *sector);

/// Plans finishing the scan the player's `scanner` is making at once, for crystals. Sends nothing.
PlannedScanOrder PlanFinishScanNow(game::Object *player, game::Object *system, game::Object *scanner);
/// Plans finishing at once the scan of `sector`, by the player's scanner scanning it. Sends nothing.
PlannedScanOrder PlanFinishSectorScanNow(game::Object *player, game::Object *system, game::Object *sector);

/// A scan order planned and, when the game's checks took it, sent.
struct ScanResult {
    PlannedScanOrder Plan;  ///< the order as planned, or why there is none
    bool Sent = false;      ///< the client took the order (ClientApplication.SendClientCommand) and sent it
};

/// Sends a planned scan order through the client's own checks.
ScanResult SendScanOrder(game::Object *app, PlannedScanOrder plan);

}  // namespace hslabs::unstable::actions
