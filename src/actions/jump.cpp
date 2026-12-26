#include <hslabs/unstable/actions/jump.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/client/outcomes.hpp>

#include <vector>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::ClassName DataTablesClass{"Logic", "Logic", "LogicDataTables"};
const game::MethodName GetCorpGate{DataTablesClass, "GetCorpGate", 0};
const game::MethodName GetWhiteStarScanner{DataTablesClass, "GetWhiteStarScanner", 0};
const game::MethodName GetWhiteStarBase{DataTablesClass, "GetWhiteStarBase", 0};
const game::MethodName GetDiplomacyCenter{DataTablesClass, "GetDiplomacyCenter", 0};
const game::ClassName SpaceBuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName StarScannerType{SpaceBuildingData, "StarScannerType"};
const game::FieldName StargateSystemTarget{LogicSpaceBuilding, "StargateSystemTarget"};
const game::FieldName LinkedQuantumStar{names::LogicHumanPlayer, "m_currentlyLinkedQuantumStar"};
const game::FieldName PlayerAlliance{names::LogicHumanPlayer, "AllianceId"};
const game::ClassName LinkedQuantumStarInfo{"Logic", "Logic", "LogicPlayerLinkedQuantumStarInfo"};
const game::FieldName LinkedStarId{LinkedQuantumStarInfo, "StarID"};
const game::FieldName LinkedAlliance{LinkedQuantumStarInfo, "AllianceID"};
const game::FieldName ShipHome{LogicCapitalShip, "HomeSystemID"};
const game::MethodName IsCorporationFlagship{LogicCapitalShip, "IsCorporationFlagship", 0};
const game::ClassName StargateCommand{"Logic", "Logic", "LogicCommandActivateStargate"};
// (ships, follow, target star, going to a Red Star, returning from one, the gate, the target must be home, player).
const game::MethodName NewStargate{StargateCommand, ".ctor", 8};
const game::MethodName IsHeadingToRedStar{StargateCommand, "IsHeadingToRedStar", 1};
const game::FieldName Follow{StargateCommand, "m_follow"};
const game::FieldName ShipTypeGoingToCorpStar{StargateCommand, "notVerified_m_dataIndexGoingToCorpStar"};
const game::ClassName HydrogenCostCommand{"Logic", "Logic", "LogicHydrogenFPCostCommand"};
const game::FieldName HydrogenCostFP3{HydrogenCostCommand, "m_hydrogenCostFP3"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};
const game::ClassName GenericList{"mscorlib", "System.Collections.Generic", "List`1"};
const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
const game::MethodName IsCorpStar{names::LogicSolarSystem, "IsCorpStar", 0};
const game::MethodName IsDisabled{LogicCapitalShip, "IsDisabled", 0};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::FieldName FollowJumpShipImmediately{GlobalsClass, "FollowJumpShipImmediately"};
const game::FieldName WSMaxBSPerPlayer{GlobalsClass, "WSMaxBSPerPlayer"};
const game::FieldName WSMaxOtherPerPlayer{GlobalsClass, "WSMaxOtherPerPlayer"};
const game::FieldName WhiteStarInfoOf{names::LogicHumanPlayer, "m_whiteStarInfo"};
const game::ClassName WhiteStarInfo{"Logic", "Logic", "LogicPlayerWhiteStarInfo"};
const game::FieldName WhiteStarId{WhiteStarInfo, "StarID"};
const game::FieldName ShipInventoryOf{names::LogicHumanPlayer, "m_shipInventory"};
const game::ClassName ShipInventory{"Logic", "Logic", "LogicPlayerShipInventory"};
const game::MethodName BattleshipsInWS{ShipInventory, "GetCurrentNumBattleshipsInWS", 0};
const game::MethodName OthersInWS{ShipInventory, "GetCurrentOthershipsInWS", 0};
const game::MethodName GetBattleship{DataTablesClass, "GetBattleship", 0};

PlannedJump Refuse(std::string why, std::optional<std::string> tid = std::nullopt) {
    PlannedJump refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    refused.ReasonId = std::move(tid);
    return refused;
}

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

Object *Table(const game::MethodName &get) { return game::Run<Object *>(get, objects::Tables()); }

// The UI's check of an order before it offers it (HUD.CheckCommandValidity): the game's own checks for the player and
// the star, with the reason they give.
std::optional<PlannedJump> CheckValidity(Object *command, Object *player, Object *system) {
    if (IsValidForPlayer(command, player) && IsValidForSolarSystem(command, system, names::PlayerId(player))) {
        return std::nullopt;
    }
    std::string tid = TextOf(ErrorTID.Read<game::String *>(command));
    if (tid.empty()) return Refuse("", "TID_CMD_FAILED_GENERIC");
    PlannedJump refused = Refuse("", tid);
    std::string param = TextOf(ErrorParam.Read<game::String *>(command));
    if (!param.empty()) refused.Refusal += " [" + param + "]";
    return std::optional<PlannedJump>(std::move(refused));
}

// The ships the jump dialog jumps (JumpDialog.GetAllJumpingShips): the ship, or with "jump all" every one of the
// player's ships docked where it is, in the star's order, drones aside and, in a Yellow Star, disabled ones.
std::vector<Object *> JumpingShips(Object *player, Object *ship, bool all) {
    if (!all) return {ship};
    Object *system = ShipSystem(ship);
    std::vector<Object *> ships;
    for (Object *other : SortedValues(SortedShips.Read<Object *>(system))) {
        if (IsYellowStar(system) && game::Run<bool>(IsDisabled, other)) continue;
        if (DockedObjectId(other) == -1 || DockedObjectId(other) != DockedObjectId(ship)) continue;
        if (Owner(other) != names::PlayerId(player) || IsDrone(other)) continue;
        ships.push_back(other);
    }
    return ships;
}

}  // namespace

PlannedJump PlanJump(Object *player, Object *ship, const JumpOptions &options) {
    Object *system = ShipSystem(ship);
    Object *gate = StaticObject(system, DockedObjectId(ship));
    if (!gate || !game::IsA(gate, LogicSpaceBuilding)) return Refuse("the ship is not docked at a gate");
    Object *gateData = Data(gate);
    Object *linked = LinkedQuantumStar.Read<Object *>(player);
    int shipType = -1;
    bool corpGate = gateData == Table(GetCorpGate);
    bool redStar = IsRedStar(system);

    int64_t target;
    if (corpGate) {
        if (options.All) return Refuse("the Quantum Star's jump dialog jumps one ship");
        if (!linked || LinkedStarId.Read<int64_t>(linked) == 0) {
            return Refuse("the corporation has no Quantum Star linked to jump to");
        }
        target = LinkedStarId.Read<int64_t>(linked);
    } else if (gateData == Table(GetWhiteStarScanner)) {
        // The jump dialog at the White Star scanner (JumpDialog.CheckValidity): one ship, to the corporation's White
        // Star (ClientSpaceBuilding.GetJumpSystemId), within the player's limits of Battleships and other ships there.
        if (options.All) return Refuse("the jump dialog has no jump all at the White Star scanner");
        Object *info = WhiteStarInfoOf.Read<Object *>(player);
        target = info ? WhiteStarId.Read<int64_t>(info) : 0;
        if (target == 0) return Refuse("the corporation is in no White Star now");
        Object *inventory = ShipInventoryOf.Read<Object *>(player);
        bool battleship = ShipData(ship) == Table(GetBattleship);
        int there = game::Run<int>(battleship ? BattleshipsInWS : OthersInWS, inventory);
        int most = (battleship ? WSMaxBSPerPlayer : WSMaxOtherPerPlayer).Read<int>(Globals());
        if (there >= most) return Refuse("", "TID_WS_CANNOT_JUMP_MORE");
    } else {
        if (StarScannerType.Read<int>(gateData) != -1 || gateData == Table(GetWhiteStarBase) ||
            gateData == Table(GetDiplomacyCenter)) {
            return Refuse(
                "a jump from this kind of gate goes through another of the UI's dialogs, which this action "
                "does not make yet");
        }
        if (options.All && (IsWhiteStar(system) || game::Run<bool>(IsCorpStar, system))) {
            return Refuse("the jump dialog has no jump all in a White Star or a corporation star");
        }
        target = redStar ? names::HomeSolarSystemId(player) : StargateSystemTarget.Read<int64_t>(gate);
        if (target == 0) return Refuse("the gate leads nowhere now");
        if (target == -1) target = ShipHome.Read<int64_t>(ship);
    }

    std::vector<Object *> jumping = corpGate ? std::vector<Object *>{ship} : JumpingShips(player, ship, options.All);
    if (jumping.empty()) return Refuse("none of the player's ships at the gate may jump");
    if (jumping.size() == 1 && game::Run<bool>(IsCorporationFlagship, jumping[0])) {
        return Refuse("a corporation flagship's jump is another order, which this action does not make");
    }
    shipType = DataIndex(ShipData(jumping[0]));
    game::List<Object *> *ships = game::NewList(LogicCapitalShip);
    auto add = GenericList.Get().GetGeneric({LogicCapitalShip.Get()}).GetMethod("Add", 1).cast<void>();
    game::Invoke([&] {
        for (Object *each : jumping) add[(Object *)ships](each);
    });
    PlannedJump jump;
    jump.Command = game::Handle(StargateCommand.Get().CreateNewInstance());
    Object *command = jump.Command.Get();
    if (corpGate) {
        game::Run<void>(NewStargate, command, (Object *)ships, options.Follow, target, false, false, gate, false,
                        player);
        ShipTypeGoingToCorpStar.Write<int>(command, shipType);
    } else {
        bool heading = game::RunStatic<bool>(IsHeadingToRedStar, gate);
        game::Run<void>(NewStargate, command, (Object *)ships, options.Follow, target, heading, redStar, gate, redStar,
                        player);
        bool toLinked = linked && target == LinkedStarId.Read<int64_t>(linked);
        ShipTypeGoingToCorpStar.Write<int>(command, toLinked ? shipType : -1);
    }
    if (auto invalid = CheckValidity(command, player, system)) return std::move(*invalid);

    if (corpGate && LinkedAlliance.Read<int64_t>(linked) != PlayerAlliance.Read<int64_t>(player)) {
        return Refuse("", "TID_QS_JMP_WRONG_CORP");
    }
    jump.HydrogenFP3 = HydrogenCostFP3.Read<int>(command);
    Follow.Write<bool>(command, options.Follow);
    jump.Target = target;
    jump.Ships = static_cast<int>(jumping.size());
    jump.VisitsTarget = options.Follow && FollowJumpShipImmediately.Read<bool>(Globals());
    return jump;
}

JumpResult Jump(Object *app, Object *player, Object *ship, const JumpOptions &options) {
    JumpResult result;
    result.Plan = PlanJump(player, ship, options);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the jump";
    return result;
}

int QuantumStarJumpCost(int shipDataIndex, int redStarLevel) {
    static const game::ClassName DataTables{"Logic", "Logic", "LogicDataTables"};
    static const game::MethodName RegularRedStarGenData{DataTables, "GetRegularRedStarGenData", 0};
    static const game::ClassName GenData{"Logic", "Logic", "LogicSolarSystemGenData"};
    // Declared on LogicData, which the gen data extends.
    static const game::ClassName LogicData{"Logic", "Logic", "LogicData"};
    static const game::MethodName NumLevels{LogicData, "get_NumLevels", 0};
    static const game::FieldName CostsT{GenData, "QSJumpCosts_T"};
    static const game::FieldName CostsM{GenData, "QSJumpCosts_M"};
    static const game::FieldName CostsB{GenData, "QSJumpCosts_B"};
    Object *gen = game::Run<Object *>(RegularRedStarGenData, Tables());
    int levels = game::Run<int>(NumLevels, gen);
    int level = redStarLevel < 1 ? 1 : redStarLevel > levels ? levels - 1 : redStarLevel;
    const game::FieldName &costs = shipDataIndex == 0 ? CostsT : shipDataIndex == 1 ? CostsM : CostsB;
    return ListAt(costs.Read<game::List<int> *>(gen), level, "Quantum Star jump costs");
}

}  // namespace hslabs::unstable::actions
