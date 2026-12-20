#include <hslabs/unstable/views/star_views.hpp>

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/actions/module.hpp>
#include <hslabs/unstable/client/move_record.hpp>

namespace hslabs::views {

using namespace hslabs::unstable;

namespace {

using game::Object;
using namespace objects;

const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::MethodName GetStarType{names::LogicSolarSystem, "GetStarType", 0};
const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
const game::FieldName ShipUpgradeLevel{LogicCapitalShip, "ShipUpgradeLevel"};
const game::MethodName CurrentHP{LogicCapitalShip, "get_CurrentHP", 0};
const game::MethodName MaxHP{LogicCapitalShip, "get_MaxHP", 0};
const game::ClassName LogicModule{"Logic", "Logic", "LogicModule"};
const game::FieldName CooldownTimer{LogicModule, "ActivateCooldownTimer"};
const game::FieldName ActiveTimer{LogicModule, "ActiveEffectTimer"};
const game::ClassName ArtifactStorage{"Logic", "Logic", "LogicArtifactStorageComponent"};
const game::FieldName StoredArtifacts{ArtifactStorage, "m_lstStoredArtifacts"};
const game::ClassName StoredArtifact{ArtifactStorage, "StoredArtifact"};
const game::FieldName StoredItem{StoredArtifact, "TransportItem"};
const game::FieldName PickupDisabled{StoredArtifact, "DisablePickup"};

Point PointOf(Vector2 position) { return {position.x, position.y}; }

ShipmentView ReadShipment(Object *item) {
    ShipmentView shipment;
    shipment.Id = ShipmentUid(item);
    shipment.Destination = Destination(item);
    shipment.Reward = Reward(item);
    shipment.Slots = SlotsUsed(item);
    shipment.Relic = IsRelic(item);
    if (Artifact(item) && !shipment.Relic) shipment.ArtifactLevel = ArtifactLevel(item);
    shipment.PickupRestrictedTo = RestrictPickup(item);
    return shipment;
}

std::vector<ShipmentView> ReadShipments(game::List<Object *> *items) {
    std::vector<ShipmentView> shipments;
    for (int i = 0; items && i < items->size; i++) {
        if (Object *item = items->items->m_Items[i]) shipments.push_back(ReadShipment(item));
    }
    return shipments;
}

ShipView ReadShipObject(Object *ship, Object *player) {
    ShipView view;
    view.Id = ObjectId(ship);
    view.Owner = Owner(ship);
    view.Type = NameOfData(ShipData(ship)).value_or("");
    view.Level = ShipUpgradeLevel.Read<int>(ship);
    view.Drone = IsDrone(ship);
    view.Position = PointOf(Position(ship));
    view.HP = game::Run<int>(CurrentHP, ship);
    view.MaxHP = game::Run<int>(MaxHP, ship);
    view.DockedAt = DockedObjectId(ship);
    if (Object *travel = TravelComponent(ship)) {
        view.Travelling = IsTravelling(travel);
        view.PreparingToDepart = move_record::IsPreparingToDepart(ship);
        for (const move_record::PredictedWaypoint &waypoint : move_record::Predicted(ship)) {
            view.Route.push_back({waypoint.ObjectId, PointOf(waypoint.Position)});
        }
    }
    view.Cargo = ReadShipments(CarriedJobs(ship));
    bool own = player && view.Owner == names::PlayerId(player);
    int slot = 0;
    for (const game::Ref &ref : SlotModules(ship)) {
        Object *module = ref.Get();
        if (module) {
            ModuleView seen;
            seen.Type = NameOfData(ModuleData(module)).value_or("");
            seen.Slot = slot;
            seen.Level = ModuleLevel(module);
            seen.CooldownTicks = CooldownTimer.Read<int>(module);
            seen.ActiveTicks = ActiveTimer.Read<int>(module);
            if (own) {
                actions::ModuleReadiness readiness = actions::CheckModule(player, ship, module);
                seen.Ready = readiness.Ready;
                seen.NotReady = std::move(readiness.Refusal);
                seen.NotReadyId = std::move(readiness.ReasonId);
            }
            view.Modules.push_back(std::move(seen));
        }
        slot++;
    }
    return view;
}

ObjectView ReadObject(Object *item) {
    ObjectView view;
    view.Id = ObjectId(item);
    view.Owner = Owner(item);
    view.Class = TypeName(item);
    view.Type = DataName(item);
    view.Position = PointOf(Position(item));
    view.Shipments = ReadShipments(TradeJobs(item));
    if (Object *storage = Component(item, ArtifactStorage)) {
        std::vector<StoredArtifactView> stored;
        auto *list = StoredArtifacts.Read<game::List<Object *> *>(storage);
        for (int i = 0; list && i < list->size; i++) {
            Object *entry = list->items->m_Items[i];
            Object *artifact = entry ? StoredItem.Read<Object *>(entry) : nullptr;
            if (artifact) stored.push_back({i, ReadShipment(artifact), PickupDisabled.Read<bool>(entry)});
        }
        view.Storage = std::move(stored);
    }
    return view;
}

}  // namespace

StarView ReadStar(Object *system, Object *player) {
    StarView star;
    star.Id = names::SolarSystemId.Read<int64_t>(system);
    star.Type = static_cast<StarType>(game::Run<int>(GetStarType, system));
    star.Owner = StarOwner.Read<int64_t>(system);
    star.Subtick = names::CurrentSubtick(system);
    for (const game::Ref &ship : SortedValues(SortedShips.Read<Object *>(system))) {
        star.Ships.push_back(ReadShipObject(ship.Get(), player));
    }
    for (const game::Ref &item : StaticObjects(system)) star.Objects.push_back(ReadObject(item.Get()));
    return star;
}

std::optional<ShipView> ReadShip(Object *system, Object *player, int shipId) {
    Object *ship = Ship(system, shipId);
    if (!ship) return std::nullopt;
    return ReadShipObject(ship, player);
}

PlayerView ReadPlayer(Object *player) {
    PlayerView view;
    view.Id = names::PlayerId(player);
    view.HomeStar = names::HomeSolarSystemId(player);
    view.Credits = StoredCredits(player);
    view.HydrogenFP3 = StoredHydrogenFP3(player);
    return view;
}

}  // namespace hslabs::views
