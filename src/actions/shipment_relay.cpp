#include <hslabs/unstable/actions/shipment_relay.hpp>

#include "order_checks.hpp"

#include <string>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::ClassName DataTablesClass{"Logic", "Logic", "LogicDataTables"};
const game::MethodName ShipmentRelayData{DataTablesClass, "GetShipmentRelay", 0};
const game::MethodName OwnerPlayerBuilding{names::LogicSolarSystem, "GetOwnerPlayerBuilding", 2};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};
const game::ClassName HexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::MethodName GetSector{HexGridMap, "GetSector", 2};
const game::ClassName SectorClass{"Logic", "Logic", "LogicSector"};
const game::FieldName TeleportRemaining{SectorClass, "ShipmentTeleportShipmentsRemaining"};
const game::MethodName ValidShipments{SectorClass, "GetNumShipmentTeleportValidShipments", 1};
const game::MethodName UpgradeLevel{objects::LogicSpaceBuilding, "get_UpgradeLevel", 0};
const game::ClassName ActivateTeleport{"Logic", "Logic", "LogicCommandActivateShipmentTeleport"};
const game::MethodName NewActivateTeleport{ActivateTeleport, ".ctor", 5};
const game::MethodName ActivationFuelCost{ActivateTeleport, "GetActivationFuelCost", 3};
constexpr int FuelFPUnit = 1000;  // LogicEconomyManager.FuelFPUnit

}  // namespace

PlannedOrder PlanActivateShipmentRelay(Object *player, Object *system, int q, int r, int level) {
    if (!player || !system) return Refuse("no star");
    // The pick goes on to the relay dialog only with a relay of the player's in the star.
    Object *relay = game::Run<Object *>(OwnerPlayerBuilding, system,
                                        game::Run<Object *>(ShipmentRelayData, objects::Tables()), false);
    if (!relay) return Refuse("no Shipment Relay of the player's in this star");
    Object *sector = game::Run<Object *>(GetSector, HexGrid.Read<Object *>(system), q, r);
    if (!sector) return Refuse("no such sector");
    // OnActivateRelayButtonClicked's pick: a sector not teleporting already, with shipments to teleport.
    if (TeleportRemaining.Read<int>(sector) > 0) return Refuse("the sector's shipments are being teleported");
    int base = 0;
    int shipments = game::Run<int>(ValidShipments, sector, &base);
    if (shipments == 0) return Refuse("", "TID_ERR_SECTOR_NO_SHIPMENTS");
    // ConfirmActivateRelayDialog offers the levels from 0 to the relay's own.
    int own = game::Run<int>(UpgradeLevel, relay);
    if (level == -1) level = own;
    if (level < 0 || level > own) return Refuse("the relay dialog offers levels 0 to " + std::to_string(own));
    PlannedOrder plan;
    plan.HydrogenFP3 = game::RunStatic<int>(ActivationFuelCost, relay, shipments, level) * FuelFPUnit;
    // HUD.ConfirmFuelSpend: the UI offers hydrogen for sale instead of sending.
    if (objects::StoredHydrogenFP3(player) < plan.HydrogenFP3) {
        PlannedOrder refused = Refuse("not enough hydrogen");
        refused.HydrogenFP3 = plan.HydrogenFP3;
        return refused;
    }
    plan.Command = game::Handle(ActivateTeleport.Get().CreateNewInstance());
    game::Run<void>(NewActivateTeleport, plan.Command.Get(), relay, sector, player, shipments, level);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
