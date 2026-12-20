#include <hslabs.h>

#include <hslabs/actions/artifact_storage.hpp>
#include "capi_client.hpp"
#include <hslabs/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/actions/jump.hpp>
#include <hslabs/actions/module.hpp>
#include <hslabs/actions/move.hpp>
#include <hslabs/actions/shipments.hpp>
#include <hslabs/views/star_views.hpp>

#include <algorithm>
#include <cstring>
#include <exception>
#include <string>
#include <utility>

struct hslabs_star_view {
    hslabs::views::StarView Star;
};

namespace hslabs::capi {

hslabs_client *WrapClient(game::Object *app, Callbacks *callbacks) {
    auto *client = new hslabs_client;
    client->App = game::Ref(app);
    client->Callbacks = callbacks;
    return client;
}
void ReleaseClient(hslabs_client *client) { delete client; }

}  // namespace hslabs::capi

namespace {

using hslabs::game::Object;
namespace game = hslabs::game;
namespace names = hslabs::names;
namespace objects = hslabs::objects;
namespace actions = hslabs::actions;
namespace views = hslabs::views;
namespace client = hslabs::client;

template <size_t N>
void Copy(char (&to)[N], const std::string &from) {
    size_t length = std::min(from.size(), N - 1);
    std::memcpy(to, from.data(), length);
    to[length] = '\0';
}

// What every call starts from: the client's star and player now.
struct Here {
    Object *App = nullptr, *System = nullptr, *Player = nullptr;
};

hslabs_result Finish(hslabs_outcome *outcome, hslabs_result result, const std::string &reason = "",
                     const std::optional<std::string> &reasonId = std::nullopt) {
    if (outcome) {
        outcome->result = result;
        Copy(outcome->reason, reason);
        Copy(outcome->reason_id, reasonId.value_or(""));
    }
    return result;
}

void Clear(hslabs_outcome *outcome) {
    if (outcome) *outcome = hslabs_outcome{};
}

// Runs an action's body with the client's star and player, turning anything thrown into HSLABS_FAILED.
template <typename Body>
hslabs_result Act(hslabs_client *handle, hslabs_outcome *outcome, Body body) {
    Clear(outcome);
    try {
        Here here;
        here.App = handle ? handle->App.Get() : nullptr;
        if (here.App) {
            here.System = names::CurrentSolarSystem.Read<Object *>(here.App);
            here.Player = names::LocalPlayer.Read<Object *>(here.App);
        }
        if (!here.System || !here.Player) return Finish(outcome, HSLABS_NO_STAR, "the client is in no star");
        return body(here);
    } catch (const std::exception &error) {
        return Finish(outcome, HSLABS_FAILED, error.what());
    } catch (...) {
        return Finish(outcome, HSLABS_FAILED, "an unknown error");
    }
}

// The plan's result: refused with the game's reason, planned, or sent by `sendIt` (which returns whether it was).
template <typename Plan, typename SendIt>
hslabs_result Conclude(const Plan &plan, int send, hslabs_outcome *outcome, SendIt sendIt) {
    if (!plan) return Finish(outcome, HSLABS_REFUSED, plan.Refusal, plan.ReasonId);
    if (!send) return Finish(outcome, HSLABS_PLANNED);
    if (!sendIt()) return Finish(outcome, HSLABS_NOT_SENT, "the game's client did not send the order");
    return Finish(outcome, HSLABS_SENT);
}

void SetHydrogen(hslabs_outcome *outcome, int hydrogenFP3) {
    if (outcome) outcome->hydrogen_fp3 = hydrogenFP3;
}

Object *ShipOf(const Here &here, int id) { return objects::Ship(here.System, id); }
Object *ObjectOf(const Here &here, int id) { return objects::StaticObject(here.System, id); }

hslabs_result NotFound(hslabs_outcome *outcome, const std::string &what, int id) {
    return Finish(outcome, HSLABS_NOT_FOUND, "no " + what + " " + std::to_string(id) + " in the star");
}

template <typename PlanIt>
hslabs_result RouteOrder(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome, PlanIt planIt) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound(outcome, "ship", ship);
        actions::PlannedRouteOrder plan = planIt(here.Player, found);
        return Conclude(plan, send, outcome, [&] { return actions::SendRouteOrder(here.App, std::move(plan)).Sent; });
    });
}

actions::ShipmentSort SortOf(hslabs_shipment_sort sort) { return static_cast<actions::ShipmentSort>(sort); }

template <typename PlanIt>
hslabs_result ShipmentOrder(hslabs_client *handle, int transport, int send, hslabs_outcome *outcome, PlanIt planIt) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ShipOf(here, transport);
        if (!found) return NotFound(outcome, "ship", transport);
        actions::PlannedShipmentOrder plan = planIt(here.Player, found);
        return Conclude(plan, send, outcome,
                        [&] { return actions::SendShipmentOrder(here.App, std::move(plan)).Sent; });
    });
}

template <typename PlanIt>
hslabs_result StorageOrder(hslabs_client *handle, int storage, int send, hslabs_outcome *outcome, PlanIt planIt) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ObjectOf(here, storage);
        if (!found) return NotFound(outcome, "object", storage);
        actions::PlannedStorageOrder plan = planIt(here, found);
        SetHydrogen(outcome, plan.HydrogenFP3);
        return Conclude(plan, send, outcome, [&] { return actions::SendStorageOrder(here.App, std::move(plan)).Sent; });
    });
}

// A load or unload at the storage with the transport picked: -1 (any negative) for the dialog's first.
template <typename PlanIt>
hslabs_result ArtifactTransfer(hslabs_client *handle, int storage, int transport, int send, hslabs_outcome *outcome,
                               PlanIt planIt) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ObjectOf(here, storage);
        if (!found) return NotFound(outcome, "object", storage);
        Object *picked = transport < 0 ? nullptr : ShipOf(here, transport);
        if (transport >= 0 && !picked) return NotFound(outcome, "ship", transport);
        actions::PlannedStorageOrder plan = planIt(here.Player, found, picked);
        return Conclude(plan, send, outcome, [&] { return actions::SendStorageOrder(here.App, std::move(plan)).Sent; });
    });
}

void FillShipment(hslabs_shipment *to, const views::ShipmentView &from) {
    *to = hslabs_shipment{};
    to->id = from.Id;
    to->destination = from.Destination;
    to->reward = from.Reward;
    to->slots = from.Slots;
    to->relic = from.Relic ? 1 : 0;
    to->artifact_level = from.ArtifactLevel.value_or(-1);
    to->pickup_restricted_to = from.PickupRestrictedTo;
}

template <typename T>
bool InRange(const std::vector<T> &items, int index) {
    return index >= 0 && size_t(index) < items.size();
}

}  // namespace

extern "C" {

hslabs_result hslabs_move_ship(hslabs_client *handle, int ship, int destination, int depart_later, int send,
                               hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound(outcome, "ship", ship);
        Object *to = ObjectOf(here, destination);
        if (!to) return NotFound(outcome, "object", destination);
        actions::MoveOptions options;
        options.DepartLater = depart_later != 0;
        actions::PlannedMove plan = actions::PlanMove(found, to, options);
        SetHydrogen(outcome, plan.HydrogenFP3);
        return Conclude(plan, send, outcome, [&] {
            if (!client::SendCommand(here.App, plan.Command.Get())) return false;
            actions::RecordMove(plan);
            return true;
        });
    });
}

hslabs_result hslabs_remove_last_waypoint(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return RouteOrder(handle, ship, send, outcome, actions::PlanRemoveLastWaypoint);
}

hslabs_result hslabs_depart_now(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return RouteOrder(handle, ship, send, outcome, actions::PlanDepartNow);
}

hslabs_result hslabs_cancel_departure(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return RouteOrder(handle, ship, send, outcome, actions::PlanCancelDeparture);
}

hslabs_result hslabs_activate_module(hslabs_client *handle, int ship, int slot, int target, int send,
                                     hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound(outcome, "ship", ship);
        game::Refs modules = objects::SlotModules(found);
        if (slot < 0 || size_t(slot) >= modules.size() || !modules[slot].Get()) {
            return NotFound(outcome, "module in slot", slot);
        }
        Object *picked = nullptr;
        if (target >= 0) {
            picked = ObjectOf(here, target);
            if (!picked) picked = ShipOf(here, target);
            if (!picked) return NotFound(outcome, "target", target);
        }
        actions::PlannedActivation plan = actions::PlanActivateModule(here.Player, found, modules[slot].Get(), picked);
        SetHydrogen(outcome, plan.HydrogenFP3);
        return Conclude(plan, send, outcome, [&] { return client::SendCommand(here.App, plan.Command.Get()); });
    });
}

hslabs_result hslabs_jump(hslabs_client *handle, int ship, int follow, int all, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](const Here &here) {
        Object *found = ShipOf(here, ship);
        if (!found) return NotFound(outcome, "ship", ship);
        actions::JumpOptions options;
        options.Follow = follow != 0;
        options.All = all != 0;
        actions::PlannedJump plan = actions::PlanJump(here.Player, found, options);
        if (outcome) {
            outcome->hydrogen_fp3 = plan.HydrogenFP3;
            outcome->ships = plan.Ships;
            outcome->visits_target = plan.VisitsTarget ? 1 : 0;
            outcome->target_star = plan.Target;
        }
        return Conclude(plan, send, outcome, [&] { return client::SendCommand(here.App, plan.Command.Get()); });
    });
}

hslabs_result hslabs_load_shipment(hslabs_client *handle, int transport, int shipment, int send,
                                   hslabs_outcome *outcome) {
    return ShipmentOrder(handle, transport, send, outcome, [&](Object *player, Object *ship) {
        return actions::PlanLoadShipment(player, ship, shipment);
    });
}

hslabs_result hslabs_unload_shipment(hslabs_client *handle, int transport, int shipment, int send,
                                     hslabs_outcome *outcome) {
    return ShipmentOrder(handle, transport, send, outcome, [&](Object *player, Object *ship) {
        return actions::PlanUnloadShipment(player, ship, shipment);
    });
}

hslabs_result hslabs_load_all_shipments(hslabs_client *handle, int transport, hslabs_shipment_sort sort, int send,
                                        hslabs_outcome *outcome) {
    return ShipmentOrder(handle, transport, send, outcome, [&](Object *player, Object *ship) {
        return actions::PlanLoadAllShipments(player, ship, SortOf(sort));
    });
}

hslabs_result hslabs_load_similar_shipments(hslabs_client *handle, int transport, hslabs_shipment_sort sort, int send,
                                            hslabs_outcome *outcome) {
    return ShipmentOrder(handle, transport, send, outcome, [&](Object *player, Object *ship) {
        return actions::PlanLoadSimilarShipments(player, ship, SortOf(sort));
    });
}

hslabs_result hslabs_unload_all_shipments(hslabs_client *handle, int transport, int send, hslabs_outcome *outcome) {
    return ShipmentOrder(handle, transport, send, outcome, actions::PlanUnloadAllShipments);
}

hslabs_result hslabs_load_artifact(hslabs_client *handle, int storage, int artifact, int transport, int send,
                                   hslabs_outcome *outcome) {
    return ArtifactTransfer(handle, storage, transport, send, outcome, [&](Object *player, Object *at, Object *ship) {
        return actions::PlanLoadArtifact(player, at, artifact, ship);
    });
}

hslabs_result hslabs_unload_artifact(hslabs_client *handle, int storage, int artifact, int transport, int send,
                                     hslabs_outcome *outcome) {
    return ArtifactTransfer(handle, storage, transport, send, outcome, [&](Object *player, Object *at, Object *ship) {
        return actions::PlanUnloadArtifact(player, at, artifact, ship);
    });
}

hslabs_result hslabs_deposit_transfer_hydrogen(hslabs_client *handle, int station, int send, hslabs_outcome *outcome) {
    return StorageOrder(handle, station, send, outcome, [&](const Here &here, Object *building) {
        return actions::PlanDepositTransferHydrogen(here.Player, building);
    });
}

hslabs_result hslabs_set_quantum_transfer(hslabs_client *handle, int station, int enabled, int send,
                                          hslabs_outcome *outcome) {
    return StorageOrder(handle, station, send, outcome, [&](const Here &here, Object *building) {
        return actions::PlanSetQuantumTransfer(here.Player, building, enabled != 0);
    });
}

hslabs_result hslabs_swap_stored_artifacts(hslabs_client *handle, int storage, int artifact, int other, int send,
                                           hslabs_outcome *outcome) {
    return StorageOrder(handle, storage, send, outcome, [&](const Here &here, Object *building) {
        return actions::PlanSwapStoredArtifacts(here.Player, building, artifact, other);
    });
}

hslabs_result hslabs_lock_stored_artifact(hslabs_client *handle, int storage, int artifact, int locked, int send,
                                          hslabs_outcome *outcome) {
    return StorageOrder(handle, storage, send, outcome, [&](const Here &here, Object *building) {
        return actions::PlanLockStoredArtifact(here.Player, building, artifact, locked != 0);
    });
}

hslabs_result hslabs_read_star(hslabs_client *handle, hslabs_star_view **view) {
    if (view) *view = nullptr;
    hslabs_outcome ignored{};
    return Act(handle, &ignored, [&](const Here &here) {
        auto *read = new hslabs_star_view{views::ReadStar(here.System, here.Player)};
        if (view) {
            *view = read;
        } else {
            delete read;
        }
        return HSLABS_OK;
    });
}

void hslabs_free_star(hslabs_star_view *view) { delete view; }

void hslabs_star_info(const hslabs_star_view *view, hslabs_star *star) {
    if (!view || !star) return;
    *star = hslabs_star{};
    star->id = view->Star.Id;
    star->type = static_cast<int>(view->Star.Type);
    star->owner = view->Star.Owner;
    star->subtick = view->Star.Subtick;
    star->ship_count = int(view->Star.Ships.size());
    star->object_count = int(view->Star.Objects.size());
}

int hslabs_star_ship(const hslabs_star_view *view, int ship, hslabs_ship *out) {
    if (!view || !out || !InRange(view->Star.Ships, ship)) return -1;
    const views::ShipView &from = view->Star.Ships[ship];
    *out = hslabs_ship{};
    out->id = from.Id;
    out->owner = from.Owner;
    Copy(out->type, from.Type);
    out->level = from.Level;
    out->drone = from.Drone ? 1 : 0;
    out->x = from.Position.X;
    out->y = from.Position.Y;
    out->hp = from.HP;
    out->max_hp = from.MaxHP;
    out->docked_at = from.DockedAt;
    out->travelling = from.Travelling ? 1 : 0;
    out->preparing_to_depart = from.PreparingToDepart ? 1 : 0;
    out->waypoint_count = int(from.Route.size());
    out->cargo_count = int(from.Cargo.size());
    out->module_count = int(from.Modules.size());
    return 0;
}

int hslabs_star_ship_waypoint(const hslabs_star_view *view, int ship, int index, hslabs_waypoint *out) {
    if (!view || !out || !InRange(view->Star.Ships, ship) || !InRange(view->Star.Ships[ship].Route, index)) return -1;
    const views::WaypointView &from = view->Star.Ships[ship].Route[index];
    *out = hslabs_waypoint{from.ObjectId, from.Position.X, from.Position.Y};
    return 0;
}

int hslabs_star_ship_cargo(const hslabs_star_view *view, int ship, int index, hslabs_shipment *out) {
    if (!view || !out || !InRange(view->Star.Ships, ship) || !InRange(view->Star.Ships[ship].Cargo, index)) return -1;
    FillShipment(out, view->Star.Ships[ship].Cargo[index]);
    return 0;
}

int hslabs_star_ship_module(const hslabs_star_view *view, int ship, int index, hslabs_module *out) {
    if (!view || !out || !InRange(view->Star.Ships, ship) || !InRange(view->Star.Ships[ship].Modules, index)) {
        return -1;
    }
    const views::ModuleView &from = view->Star.Ships[ship].Modules[index];
    *out = hslabs_module{};
    Copy(out->type, from.Type);
    out->slot = from.Slot;
    out->level = from.Level;
    out->cooldown_ticks = from.CooldownTicks;
    out->active_ticks = from.ActiveTicks;
    out->ready = from.Ready ? 1 : 0;
    Copy(out->not_ready, from.NotReady);
    Copy(out->not_ready_id, from.NotReadyId.value_or(""));
    return 0;
}

int hslabs_star_object(const hslabs_star_view *view, int object, hslabs_object *out) {
    if (!view || !out || !InRange(view->Star.Objects, object)) return -1;
    const views::ObjectView &from = view->Star.Objects[object];
    *out = hslabs_object{};
    out->id = from.Id;
    out->owner = from.Owner;
    Copy(out->object_class, from.Class);
    Copy(out->type, from.Type.value_or(""));
    out->x = from.Position.X;
    out->y = from.Position.Y;
    out->shipment_count = int(from.Shipments.size());
    out->stores_artifacts = from.Storage ? 1 : 0;
    out->stored_count = from.Storage ? int(from.Storage->size()) : 0;
    return 0;
}

int hslabs_star_object_shipment(const hslabs_star_view *view, int object, int index, hslabs_shipment *out) {
    if (!view || !out || !InRange(view->Star.Objects, object) ||
        !InRange(view->Star.Objects[object].Shipments, index)) {
        return -1;
    }
    FillShipment(out, view->Star.Objects[object].Shipments[index]);
    return 0;
}

int hslabs_star_object_stored(const hslabs_star_view *view, int object, int index, hslabs_stored_artifact *out) {
    if (!view || !out || !InRange(view->Star.Objects, object)) return -1;
    const auto &storage = view->Star.Objects[object].Storage;
    if (!storage || !InRange(*storage, index)) return -1;
    const views::StoredArtifactView &from = (*storage)[index];
    *out = hslabs_stored_artifact{};
    out->position = from.Position;
    out->locked = from.Locked ? 1 : 0;
    FillShipment(&out->artifact, from.Artifact);
    return 0;
}

hslabs_result hslabs_read_player(hslabs_client *handle, hslabs_player *player) {
    hslabs_outcome ignored{};
    return Act(handle, &ignored, [&](const Here &here) {
        views::PlayerView read = views::ReadPlayer(here.Player);
        if (player) *player = hslabs_player{read.Id, read.HomeStar, read.Credits, read.HydrogenFP3};
        return HSLABS_OK;
    });
}

}  // extern "C"
