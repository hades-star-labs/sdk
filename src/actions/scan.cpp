#include <hslabs/unstable/actions/scan.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/client/outcomes.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::ClassName Sector{"Logic", "Logic", "LogicSector"};
const game::FieldName SectorQ{Sector, "q"};
const game::FieldName SectorR{Sector, "r"};
const game::MethodName IsVisibleByPlayer{Sector, "IsVisibleByPlayer", 1};
const game::ClassName ScannerComponent{"Logic", "Logic", "LogicSectorScannerComponent"};
const game::FieldName ScanningQ{ScannerComponent, "m_sectorQ"};
const game::FieldName ScanningR{ScannerComponent, "m_sectorR"};
const game::FieldName TicksForScout{ScannerComponent, "m_ticksRemainingForScout"};
const game::ClassName UnlockSector{"Logic", "Logic", "LogicUnlockYellowStarSectorCommand"};
const game::MethodName NewUnlockSector{UnlockSector, ".ctor", 2};
const game::MethodName UnlockCost{UnlockSector, "GetCost", 2};
const game::MethodName UnlockTime{UnlockSector, "GetUnlockTime", 2};
const game::MethodName AvailableScanner{UnlockSector, "GetAvailableScannerToRevealSector", 3};
const game::ClassName SpeedUpUnlock{"Logic", "Logic", "LogicCommandSpeedUpSectorUnlock"};
const game::MethodName NewSpeedUpUnlock{SpeedUpUnlock, ".ctor", 1};
const game::MethodName SpeedUpCost{SpeedUpUnlock, "GetPremiumCurrencyCost", 1};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};

PlannedScanOrder Refuse(std::string why, std::optional<std::string> tid = std::nullopt) {
    PlannedScanOrder refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    refused.ReasonId = std::move(tid);
    return refused;
}

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

// The game's own checks of the order, as the client makes them before it sends one, with the reason they give.
PlannedScanOrder Checked(PlannedScanOrder plan, Object *player, Object *system) {
    Object *command = plan.Command.Get();
    if (IsValidForPlayer(command, player) && IsValidForSolarSystem(command, system, names::PlayerId(player))) {
        return plan;
    }
    std::string tid = TextOf(ErrorTID.Read<game::String *>(command));
    PlannedScanOrder refused = Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid);
    std::string param = TextOf(ErrorParam.Read<game::String *>(command));
    if (!param.empty()) refused.Refusal += " [" + param + "]";
    return refused;
}

// HUDButtonManager.StartSectorExplore: the order, its cost and its time.
PlannedScanOrder Unlock(Object *player, Object *system, Object *sector, Object *scanner) {
    PlannedScanOrder plan;
    plan.Command = game::Handle(UnlockSector.Get().CreateNewInstance());
    game::Run<void>(NewUnlockSector, plan.Command.Get(), sector, scanner);
    plan.Scanner = ObjectId(scanner);
    plan.Credits = game::RunStatic<int>(UnlockCost, sector, system);
    plan.Seconds = game::RunStatic<int>(UnlockTime, sector, system);
    // HUD.ConfirmBCSpend: the UI offers credits for sale instead of sending.
    if (StoredCredits(player) < plan.Credits) {
        PlannedScanOrder refused = Refuse("not enough credits");
        refused.Scanner = plan.Scanner;
        refused.Credits = plan.Credits;
        refused.Seconds = plan.Seconds;
        return refused;
    }
    return Checked(std::move(plan), player, system);
}

Object *ScannerFor(Object *player, Object *system, Object *sector) {
    return game::RunStatic<Object *>(AvailableScanner, system, names::PlayerId(player), sector);
}

// HUDButtonManager.GetScannerForSector: the player's scanner that is scanning the sector.
Object *ScanningScanner(Object *player, Object *system, Object *sector) {
    int q = SectorQ.Read<int>(sector), r = SectorR.Read<int>(sector);
    for (Object *item : StaticObjects(system)) {
        if (Owner(item) != names::PlayerId(player)) continue;
        Object *scanning = Component(item, ScannerComponent);
        if (!scanning || TicksForScout.Read<int>(scanning) <= 0) continue;
        if (ScanningQ.Read<int>(scanning) == q && ScanningR.Read<int>(scanning) == r) return item;
    }
    return nullptr;
}

}  // namespace

PlannedScanOrder PlanScanSector(Object *player, Object *system, Object *sector, Object *scanner) {
    if (!player || !system || !sector || !scanner) return Refuse("no such sector or scanner");
    Object *scanning = Component(scanner, ScannerComponent);
    if (!scanning) return Refuse("not a scanner");
    if (TicksForScout.Read<int>(scanning) > 0) return Refuse("", "TID_SCANNER_BUSY");
    if (game::Run<bool>(IsVisibleByPlayer, sector, names::PlayerId(player))) {
        return Refuse("", "TID_SECTOR_ALREADY_EXPLORED");
    }
    if (ScannerFor(player, system, sector) != scanner) return Refuse("", "TID_SECTOR_NOT_ADJACENT");
    return Unlock(player, system, sector, scanner);
}

PlannedScanOrder PlanScanSector(Object *player, Object *system, Object *sector) {
    if (!player || !system || !sector) return Refuse("no such sector");
    Object *scanner = ScannerFor(player, system, sector);
    if (!scanner) return Refuse("", "TID_SCANNER_REQUIRED");
    return Unlock(player, system, sector, scanner);
}

PlannedScanOrder PlanFinishScanNow(Object *player, Object *system, Object *scanner) {
    if (!player || !system || !scanner) return Refuse("no such scanner");
    PlannedScanOrder plan;
    plan.Scanner = ObjectId(scanner);
    plan.Crystals = game::RunStatic<int>(SpeedUpCost, scanner);
    // HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
    if (game::Run<int>(GetPremiumCurrency, player) < plan.Crystals) {
        PlannedScanOrder refused = Refuse("not enough crystals");
        refused.Scanner = plan.Scanner;
        refused.Crystals = plan.Crystals;
        return refused;
    }
    plan.Command = game::Handle(SpeedUpUnlock.Get().CreateNewInstance());
    game::Run<void>(NewSpeedUpUnlock, plan.Command.Get(), scanner);
    return Checked(std::move(plan), player, system);
}

PlannedScanOrder PlanFinishSectorScanNow(Object *player, Object *system, Object *sector) {
    if (!player || !system || !sector) return Refuse("no such sector");
    Object *scanner = ScanningScanner(player, system, sector);
    if (!scanner) return Refuse("no scanner of the player's is scanning the sector");
    return PlanFinishScanNow(player, system, scanner);
}

ScanResult SendScanOrder(Object *app, PlannedScanOrder plan) {
    ScanResult result;
    result.Plan = std::move(plan);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the order";
    return result;
}

}  // namespace hslabs::unstable::actions
