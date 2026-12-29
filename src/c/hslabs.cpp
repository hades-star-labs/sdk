// The C API's actions and views over the stable API (hslabs.hpp): each function calls the client's own, and copies
// the outcome or the view into the C structs.
#include "capi_client.hpp"
#include "capi_outcome.hpp"

#include <hslabs/sim.hpp>
#include <hslabs_sim.h>

#include <hslabs/unstable/rebuilt_star.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct hslabs_designs_view {
    std::vector<hslabs::views::DesignView> Designs;
};

struct hslabs_info_view {
    std::vector<hslabs::views::InfoRowView> Rows;
};

struct hslabs_chat_view {
    std::vector<hslabs::views::ChatLineView> Lines;
};

struct hslabs_tables_view {
    hslabs::views::TablesView Tables;
};

struct hslabs_star_view {
    hslabs::views::StarView Star;
};

struct hslabs_rebuilt_star {
    std::unique_ptr<hslabs::RebuiltStar> Self;
    std::vector<hslabs::RebuiltStar::Order> Due;
    std::vector<hslabs::RebuiltStar::Ship> Ships;
    // Departures taken from the star that the caller had no room for yet.
    std::deque<hslabs::ShipDeparture> Departures;
};

namespace {

namespace views = hslabs::views;
using hslabs::capi::Failure;
using hslabs::capi::Fill;

template <size_t N>
void Copy(char (&to)[N], const std::string &from) {
    hslabs::capi::CopyText(to, from);
}

// Calls the client's action, or fails for no client.
template <typename Call>
hslabs_result Act(hslabs_client *handle, hslabs_outcome *outcome, Call call) {
    if (!handle) return Fill(outcome, Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, call(*handle->Self));
}

hslabs::ShipmentSort SortOf(hslabs_shipment_sort sort) { return static_cast<hslabs::ShipmentSort>(sort); }

void FillShipment(hslabs_shipment *to, const views::ShipmentView &from) {
    *to = hslabs_shipment{};
    to->id = from.Id;
    to->destination = from.Destination;
    to->reward = from.Reward;
    to->slots = from.Slots;
    to->relic = from.Relic ? 1 : 0;
    to->artifact_level = from.ArtifactLevel.value_or(-1);
    to->pickup_restricted_to = from.PickupRestrictedTo;
    to->resource_type = from.ResourceType;
    to->paid_crystal = from.PaidCrystal ? 1 : 0;
    to->ever_boosted = from.EverBoosted ? 1 : 0;
    to->artifact_slot_type = from.ArtifactSlotType;
    Copy(to->artifact_slot_type_name, from.ArtifactSlotTypeName);
    to->artifact_credit_reward = from.ArtifactCreditReward;
    to->artifact_research_seconds = from.ArtifactResearchSeconds;
    to->artifact_yield = from.ArtifactYield;
    to->quantum_artifact = from.QuantumArtifact ? 1 : 0;
    to->quantum_boosted = from.QuantumBoosted ? 1 : 0;
    to->quantum_credits = from.QuantumCredits;
    to->origin = from.Origin;
}

template <typename T>
bool InRange(const std::vector<T> &items, int index) {
    return index >= 0 && size_t(index) < items.size();
}

int SectorId(const hslabs_star_view *view, int sector, int index, int *id, std::vector<int> views::SectorView::*list) {
    if (!view || !id || !InRange(view->Star.Sectors, sector)) return -1;
    const std::vector<int> &ids = view->Star.Sectors[sector].*list;
    if (!InRange(ids, index)) return -1;
    *id = ids[index];
    return 0;
}

}  // namespace

extern "C" {

hslabs_result hslabs_move_ship(hslabs_client *handle, int ship, int destination, int depart_later, int send,
                               hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.MoveShip(ship, destination, depart_later, send); });
}

hslabs_result hslabs_remove_last_waypoint(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RemoveLastWaypoint(ship, send); });
}

hslabs_result hslabs_depart_now(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.DepartNow(ship, send); });
}

hslabs_result hslabs_cancel_departure(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.CancelDeparture(ship, send); });
}

hslabs_result hslabs_activate_module(hslabs_client *handle, int ship, int slot, int target, int send,
                                     hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ActivateModule(ship, slot, target, send); });
}

hslabs_result hslabs_jump(hslabs_client *handle, int ship, int follow, int all, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.Jump(ship, follow, all, send); });
}

hslabs_result hslabs_scan_sector(hslabs_client *handle, int q, int r, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ScanSector(q, r, send); });
}

hslabs_result hslabs_scan_sector_with(hslabs_client *handle, int scanner, int q, int r, int send,
                                      hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ScanSectorWith(scanner, q, r, send); });
}

hslabs_result hslabs_finish_scan_now(hslabs_client *handle, int scanner, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.FinishScanNow(scanner, send); });
}

hslabs_result hslabs_claim_research(hslabs_client *handle, int station, int slot, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ClaimResearch(station, slot, send); });
}

hslabs_result hslabs_set_miner_program(hslabs_client *handle, int miner, const int *sectors, int count, int send,
                                       hslabs_outcome *outcome) {
    std::vector<std::pair<int, int>> program;
    for (int i = 0; sectors && i < count; i++) program.emplace_back(sectors[2 * i], sectors[2 * i + 1]);
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SetMinerProgram(miner, program, send); });
}

hslabs_result hslabs_link_warp_lanes(hslabs_client *handle, int hub, int other, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.LinkWarpLanes(hub, other, send); });
}

int hslabs_designs_for_ship(hslabs_client *handle, int ship, int *designs, int capacity) {
    if (!handle) return -1;
    std::vector<int> found = handle->Self->DesignsForShip(ship);
    for (int i = 0; designs && i < capacity && i < (int)found.size(); i++) designs[i] = found[i];
    return (int)found.size();
}

hslabs_result hslabs_refit_from_design(hslabs_client *handle, int ship, int design, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RefitFromDesign(ship, design, send); });
}

hslabs_result hslabs_unlink_warp_lane(hslabs_client *handle, int hub, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UnlinkWarpLane(hub, send); });
}

hslabs_result hslabs_relink_all_warp_lanes(hslabs_client *handle, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RelinkAllWarpLanes(send); });
}

hslabs_result hslabs_upgrade_building(hslabs_client *handle, int building, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UpgradeBuilding(building, send); });
}

hslabs_result hslabs_finish_construction_now(hslabs_client *handle, int building, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.FinishConstructionNow(building, send); });
}

hslabs_result hslabs_cancel_construction(hslabs_client *handle, int building, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.CancelConstruction(building, send); });
}

hslabs_result hslabs_repair_ship_now(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RepairShipNow(ship, send); });
}

hslabs_result hslabs_finish_research_now(hslabs_client *handle, int station, int slot, int send,
                                         hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.FinishResearchNow(station, slot, send); });
}

hslabs_result hslabs_finish_all_research_now(hslabs_client *handle, int station, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.FinishAllResearchNow(station, send); });
}

hslabs_result hslabs_salvage_research(hslabs_client *handle, int station, int slot, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SalvageResearch(station, slot, send); });
}

hslabs_result hslabs_salvage_ship_artifacts(hslabs_client *handle, int station, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SalvageShipArtifacts(station, send); });
}

hslabs_result hslabs_swap_research(hslabs_client *handle, int station, int a, int b, int send,
                                   hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SwapResearch(station, a, b, send); });
}

hslabs_result hslabs_link_weapon(hslabs_client *handle, int ship, int slot, int target, int send,
                                 hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.LinkWeapon(ship, slot, target, send); });
}

hslabs_result hslabs_unlink_weapon(hslabs_client *handle, int ship, int slot, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UnlinkWeapon(ship, slot, send); });
}

hslabs_result hslabs_buy_building(hslabs_client *handle, const char *type, int x, int y, int pair, int second_x,
                                  int second_y, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        std::optional<hslabs::views::Point> second;
        if (pair) second = hslabs::views::Point{second_x, second_y};
        return c.BuyBuilding(type ? type : "", hslabs::views::Point{x, y}, second, send);
    });
}

hslabs_result hslabs_move_building(hslabs_client *handle, int building, int x, int y, int send,
                                   hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.MoveBuilding(building, hslabs::views::Point{x, y}, send); });
}

hslabs_result hslabs_colonize_planet(hslabs_client *handle, int planet, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ColonizePlanet(planet, send); });
}

hslabs_result hslabs_upgrade_planet(hslabs_client *handle, int planet, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UpgradePlanet(planet, send); });
}

hslabs_result hslabs_finish_planet_upgrade_now(hslabs_client *handle, int planet, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.FinishPlanetUpgradeNow(planet, send); });
}

hslabs_result hslabs_rename_ship(hslabs_client *handle, int ship, const char *name, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RenameShip(ship, name ? name : "", send); });
}

hslabs_result hslabs_rename_object(hslabs_client *handle, int object, const char *name, int send,
                                   hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RenameObject(object, name ? name : "", send); });
}

hslabs_result hslabs_disband_ship(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.DisbandShip(ship, send); });
}

hslabs_result hslabs_set_module_auto_activate(hslabs_client *handle, int ship, int slot, int on, int send,
                                              hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SetModuleAutoActivate(ship, slot, on != 0, send); });
}

hslabs_result hslabs_install_module(hslabs_client *handle, int ship, int slot, const char *type,
                                    hslabs_module_form form, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        return c.InstallModule(ship, slot, type ? type : "", static_cast<hslabs::ModuleForm>(form), send);
    });
}

hslabs_result hslabs_swap_modules(hslabs_client *handle, int ship, int slot, int other, int send,
                                  hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SwapModules(ship, slot, other, send); });
}

hslabs_result hslabs_build_ship(hslabs_client *handle, const char *type, int design, int send,
                                hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.BuildShip(type ? type : "", design, send); });
}

hslabs_result hslabs_customize_planet(hslabs_client *handle, int planet, int appearance, int send,
                                      hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.CustomizePlanet(planet, appearance, send); });
}

hslabs_result hslabs_customize_star(hslabs_client *handle, int appearance, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.CustomizeStar(appearance, send); });
}

hslabs_result hslabs_rush_quantum_star_reveal(hslabs_client *handle, int hours, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RushQuantumStarReveal(hours, send); });
}

hslabs_result hslabs_refresh_quantum_star_ship(hslabs_client *handle, int ship, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.RefreshQuantumStarShip(ship, send); });
}

hslabs_result hslabs_activate_shipment_relay(hslabs_client *handle, int q, int r, int level, int send,
                                             hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ActivateShipmentRelay(q, r, level, send); });
}

hslabs_result hslabs_activate_star_harvester(hslabs_client *handle, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.ActivateStarHarvester(send); });
}

hslabs_result hslabs_set_projectile_waypoint(hslabs_client *handle, int ship, int to, int send,
                                             hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SetProjectileWaypoint(ship, to, send); });
}

hslabs_result hslabs_set_artifact_permission(hslabs_client *handle, int64_t contact,
                                             hslabs_artifact_permission permission, int allow, int send,
                                             hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        return c.SetArtifactPermission(contact, static_cast<hslabs::ArtifactPermission>(permission), allow, send);
    });
}

hslabs_result hslabs_check_building_place(hslabs_client *handle, const char *type, int x, int y,
                                          hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.CheckBuildingPlace(type ? type : "", hslabs::views::Point{x, y}); });
}

hslabs_result hslabs_load_shipment(hslabs_client *handle, int transport, int shipment, int send,
                                   hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.LoadShipment(transport, shipment, send); });
}

hslabs_result hslabs_unload_shipment(hslabs_client *handle, int transport, int shipment, int send,
                                     hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UnloadShipment(transport, shipment, send); });
}

hslabs_result hslabs_load_all_shipments(hslabs_client *handle, int transport, hslabs_shipment_sort sort, int send,
                                        hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.LoadAllShipments(transport, SortOf(sort), send); });
}

hslabs_result hslabs_load_similar_shipments(hslabs_client *handle, int transport, hslabs_shipment_sort sort, int send,
                                            hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.LoadSimilarShipments(transport, SortOf(sort), send); });
}

hslabs_result hslabs_unload_all_shipments(hslabs_client *handle, int transport, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.UnloadAllShipments(transport, send); });
}

hslabs_result hslabs_load_artifact(hslabs_client *handle, int storage, int artifact, int transport, int send,
                                   hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.LoadArtifact(storage, artifact, transport, send); });
}

hslabs_result hslabs_unload_artifact(hslabs_client *handle, int storage, int artifact, int transport, int send,
                                     hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.UnloadArtifact(storage, artifact, transport, send); });
}

hslabs_result hslabs_deposit_transfer_hydrogen(hslabs_client *handle, int station, int send, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.DepositTransferHydrogen(station, send); });
}

hslabs_result hslabs_set_quantum_transfer(hslabs_client *handle, int station, int enabled, int send,
                                          hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.SetQuantumTransfer(station, enabled, send); });
}

hslabs_result hslabs_swap_stored_artifacts(hslabs_client *handle, int storage, int artifact, int other, int send,
                                           hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.SwapStoredArtifacts(storage, artifact, other, send); });
}

hslabs_result hslabs_lock_stored_artifact(hslabs_client *handle, int storage, int artifact, int locked, int send,
                                          hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return c.LockStoredArtifact(storage, artifact, locked, send); });
}

hslabs_result hslabs_read_star(hslabs_client *handle, hslabs_star_view **view) {
    if (view) *view = nullptr;
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::optional<views::StarView> read = handle->Self->ReadStar();
        if (!read) return HSLABS_NO_STAR;
        if (view) *view = new hslabs_star_view{std::move(*read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_counter(hslabs_client *handle, int *counter) {
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::optional<int> read = handle->Self->Counter();
        if (!read) return HSLABS_NO_STAR;
        if (counter) *counter = *read;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_leg(hslabs_client *handle, int from, int to, hslabs_leg *leg, int *hubs, int capacity) {
    if (leg) *leg = hslabs_leg{};
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<views::LegView> read = handle->Self->Leg(from, to);
        if (!read) return HSLABS_NOT_FOUND;
        for (int i = 0; hubs && i < capacity && i < (int)read->Hubs.size(); i++) hubs[i] = read->Hubs[i];
        if (leg)
            *leg = hslabs_leg{read->Distance, read->Straight, read->CrossesUnexplored ? 1 : 0, (int)read->Hubs.size()};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_tables_checksum(hslabs_client *handle, char checksum[33]) {
    if (checksum) checksum[0] = 0;
    if (!handle) return HSLABS_NOT_FOUND;
    try {
        std::string read = handle->Self->TablesChecksum();
        if (read.size() != 32) return HSLABS_NOT_FOUND;
        if (checksum) std::snprintf(checksum, 33, "%s", read.c_str());
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_crystals_for_seconds_in_tables(int seconds, int *crystals) {
    if (crystals) *crystals = 0;
    std::optional<int> read = hslabs::CrystalsForSeconds(seconds);
    if (!read) return HSLABS_NOT_FOUND;
    if (crystals) *crystals = *read;
    return HSLABS_OK;
}

hslabs_result hslabs_crystals_for_seconds(hslabs_client *handle, int seconds, int *crystals) {
    if (crystals) *crystals = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        int read = handle->Self->CrystalsForSeconds(seconds);
        if (crystals) *crystals = read;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_move_path(hslabs_client *handle, int ship, int destination, int *hubs, int capacity,
                                    int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<std::vector<int>> path = handle->Self->MovePath(ship, destination);
        if (!path) return HSLABS_REFUSED;
        for (int i = 0; hubs && i < capacity && i < (int)path->size(); i++) hubs[i] = (*path)[i];
        if (count) *count = (int)path->size();
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_sector_at(hslabs_client *handle, int x, int y, int *q, int *r) {
    if (q) *q = 0;
    if (r) *r = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<std::pair<int, int>> sector = handle->Self->SectorAt(views::Point{x, y});
        if (!sector) return HSLABS_REFUSED;
        if (q) *q = sector->first;
        if (r) *r = sector->second;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_drone_sectors(hslabs_client *handle, int q, int r, int *qs, int *rs, int capacity,
                                        int *count) {
    if (count) *count = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<std::vector<std::pair<int, int>>> sectors = handle->Self->DroneSectors(q, r);
        if (!sectors) return HSLABS_NOT_FOUND;
        for (int i = 0; i < capacity && i < (int)sectors->size(); i++) {
            if (qs) qs[i] = (*sectors)[i].first;
            if (rs) rs[i] = (*sectors)[i].second;
        }
        if (count) *count = (int)sectors->size();
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_design_hold(hslabs_client *handle, int ship, int design, int *hold) {
    if (hold) *hold = 0;
    if (!handle) return HSLABS_NO_STAR;
    try {
        if (!handle->Self->Counter()) return HSLABS_NO_STAR;
        std::optional<int> read = handle->Self->DesignHold(ship, design);
        if (!read) return HSLABS_NOT_FOUND;
        if (hold) *hold = *read;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_star(hslabs_star_view *view) { delete view; }

struct hslabs_fast_forward {
    hslabs::FastForward Kept;
};

void hslabs_record_fast_forwards(hslabs_client *handle, int on) {
    if (!handle) return;
    try {
        handle->Self->RecordFastForwards(on != 0);
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

hslabs_result hslabs_take_fast_forward(hslabs_client *handle, hslabs_fast_forward **fast_forward) {
    if (fast_forward) *fast_forward = nullptr;
    if (!handle || !fast_forward) return HSLABS_NOT_FOUND;
    try {
        std::optional<hslabs::FastForward> taken = handle->Self->TakeFastForward();
        if (!taken) return HSLABS_NOT_FOUND;
        *fast_forward = new hslabs_fast_forward{std::move(*taken)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_fast_forward(hslabs_fast_forward *fast_forward) { delete fast_forward; }

void hslabs_fast_forward_info(const hslabs_fast_forward *fast_forward, int64_t *star, int64_t *arrived_ms, int *seconds,
                              int *steps, int *states) {
    const hslabs::FastForward empty;
    const hslabs::FastForward &kept = fast_forward ? fast_forward->Kept : empty;
    if (star) *star = kept.Star;
    if (arrived_ms) *arrived_ms = kept.ArrivedMs;
    if (seconds) *seconds = kept.Seconds;
    if (steps) *steps = kept.Steps;
    if (states) *states = int(kept.States.size());
}

hslabs_result hslabs_fast_forward_state(const hslabs_fast_forward *fast_forward, int index, int *seconds_in,
                                        hslabs_star_view **view) {
    if (seconds_in) *seconds_in = 0;
    if (view) *view = nullptr;
    if (!fast_forward || index < 0 || index >= int(fast_forward->Kept.States.size())) return HSLABS_NOT_FOUND;
    try {
        const hslabs::FastForward::State &state = fast_forward->Kept.States[index];
        if (seconds_in) *seconds_in = state.SecondsIn;
        if (view) *view = new hslabs_star_view{state.Star};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_star_info(const hslabs_star_view *view, hslabs_star *star) {
    if (!view || !star) return;
    *star = hslabs_star{};
    star->id = view->Star.Id;
    star->type = static_cast<int>(view->Star.Type);
    star->owner = view->Star.Owner;
    star->subtick = view->Star.Subtick;
    star->ship_count = int(view->Star.Ships.size());
    star->object_count = int(view->Star.Objects.size());
    star->sector_count = int(view->Star.Sectors.size());
    star->counter = view->Star.Counter;
    if (view->Star.Anomaly) {
        star->has_anomaly = 1;
        star->anomaly_id = view->Star.Anomaly->Id;
        star->anomaly_x = view->Star.Anomaly->Position.X;
        star->anomaly_y = view->Star.Anomaly->Position.Y;
        if (view->Star.Anomaly->Sector) {
            star->anomaly_in_sector = 1;
            star->anomaly_q = view->Star.Anomaly->Sector->first;
            star->anomaly_r = view->Star.Anomaly->Sector->second;
        }
    }
    star->access_count = int(view->Star.PlayersWithAccess.size());
    star->player_count = int(view->Star.Players.size());
    star->log_count = int(view->Star.Log.size());
    if (const auto &q = view->Star.Quantum) {
        star->quantum = 1;
        star->quantum_level = q->Level;
        star->quantum_alliance = q->Alliance;
        star->quantum_ticks_to_reveal = q->TicksToReveal;
        star->quantum_ticks_to_conceal = q->TicksToConceal;
        star->quantum_days_per_reveal = q->DaysPerReveal;
        star->quantum_hours_rushed = q->HoursRushed;
        star->quantum_supernova = q->Supernova;
        star->quantum_last_total_hydrogen = q->LastTotalHydrogen;
        star->quantum_last_collected_hydrogen = q->LastCollectedHydrogen;
        star->quantum_shipment_multiplier_fp = q->ShipmentMultiplierFP;
        star->quantum_shipments_collected = q->ShipmentsCollected;
        star->quantum_bases_destroyed = q->BasesDestroyed;
        star->quantum_show_ice_planet = q->ShowIcePlanet ? 1 : 0;
        star->gate_count = int(q->Gates.size());
    }
    star->red_star_scanner_level = view->Star.RedStarScannerLevel;
    Copy(star->name, view->Star.Name);
}

namespace {

int CopyInfo(const std::optional<views::PlayerInfoView> &from, hslabs_player_info *to) {
    *to = hslabs_player_info{};
    if (!from) return 0;
    to->id = from->Id;
    Copy(to->name, from->Name);
    to->red_star_level = from->RedStarLevel;
    return 1;
}

}  // namespace

int hslabs_star_player(const hslabs_star_view *view, int index, hslabs_player_info *player) {
    if (!view || !player || !InRange(view->Star.Players, index)) return -1;
    CopyInfo(view->Star.Players[index], player);
    return 0;
}

int hslabs_star_quantum_gate(const hslabs_star_view *view, int index, hslabs_quantum_gate *gate) {
    if (!view || !gate || !view->Star.Quantum || !InRange(view->Star.Quantum->Gates, index)) return -1;
    const views::QuantumGateView &from = view->Star.Quantum->Gates[index];
    *gate = hslabs_quantum_gate{};
    gate->object = from.Object;
    gate->has_member = CopyInfo(from.Member, &gate->member);
    gate->boosts = from.Boosts ? 1 : 0;
    return 0;
}

int hslabs_star_log_entry(const hslabs_star_view *view, int index, hslabs_log_entry *entry) {
    if (!view || !entry || !InRange(view->Star.Log, index)) return -1;
    const views::LogEntryView &from = view->Star.Log[index];
    *entry = hslabs_log_entry{};
    Copy(entry->type, from.Type);
    entry->time = from.Time;
    entry->has_player = CopyInfo(from.Player, &entry->player);
    entry->player_id = from.PlayerId;
    entry->has_player2 = CopyInfo(from.Player2, &entry->player2);
    entry->object = from.Object;
    entry->data = from.Data;
    entry->x = from.Position.X;
    entry->y = from.Position.Y;
    entry->channel = from.Channel;
    return 0;
}

int hslabs_star_player_with_access(const hslabs_star_view *view, int index, int64_t *player) {
    if (!view || !player || !InRange(view->Star.PlayersWithAccess, index)) return -1;
    *player = view->Star.PlayersWithAccess[index];
    return 0;
}

int hslabs_star_sector(const hslabs_star_view *view, int sector, hslabs_sector *out) {
    if (!view || !out || !InRange(view->Star.Sectors, sector)) return -1;
    const views::SectorView &from = view->Star.Sectors[sector];
    *out = hslabs_sector{};
    out->q = from.Q;
    out->r = from.R;
    out->x = int(from.Center.X);
    out->y = int(from.Center.Y);
    out->explored = from.Explored ? 1 : 0;
    out->cerberus = from.Cerberus ? 1 : 0;
    out->scanned_by = from.ScannedBy;
    out->scan_seconds_left = from.ScanSecondsLeft;
    if (from.Data) {
        out->has_data = 1;
        out->data_index = from.Data->Index;
        Copy(out->data_name, from.Data->Name);
        out->planet_type_count = int(from.Data->PlanetTypes.size());
        out->bases = from.Data->Bases;
        out->blue_star_anomaly = from.Data->BlueStarAnomaly ? 1 : 0;
    }
    out->body_count = int(from.PlanetsAndMoons.size());
    out->field_count = int(from.AsteroidFields.size());
    out->building_count = int(from.Buildings.size());
    out->scannable = from.Scannable ? 1 : 0;
    out->next_field_ticks = from.NextFieldTicks;
    return 0;
}

int hslabs_star_sector_planet_type(const hslabs_star_view *view, int sector, int index, char *out, int size) {
    if (!view || !out || size <= 0 || !InRange(view->Star.Sectors, sector)) return -1;
    const auto &data = view->Star.Sectors[sector].Data;
    if (!data || !InRange(data->PlanetTypes, index)) return -1;
    const std::string &type = data->PlanetTypes[index];
    size_t length = std::min(type.size(), size_t(size - 1));
    std::memcpy(out, type.data(), length);
    out[length] = 0;
    return 0;
}

int hslabs_star_sector_body(const hslabs_star_view *view, int sector, int index, int *id) {
    return SectorId(view, sector, index, id, &views::SectorView::PlanetsAndMoons);
}

int hslabs_star_sector_field(const hslabs_star_view *view, int sector, int index, int *id) {
    return SectorId(view, sector, index, id, &views::SectorView::AsteroidFields);
}

int hslabs_star_sector_building(const hslabs_star_view *view, int sector, int index, int *id) {
    return SectorId(view, sector, index, id, &views::SectorView::Buildings);
}

int hslabs_star_ship_miner(const hslabs_star_view *view, int ship, hslabs_miner *out) {
    if (!view || !out || !InRange(view->Star.Ships, ship) || !view->Star.Ships[ship].Miner) return -1;
    const views::MinerView &from = *view->Star.Ships[ship].Miner;
    *out = hslabs_miner{};
    out->mining = from.Mining ? 1 : 0;
    if (from.MiningSector) {
        out->has_mining_sector = 1;
        out->mining_q = from.MiningSector->first;
        out->mining_r = from.MiningSector->second;
    }
    out->target_field = from.TargetField;
    out->hydrogen_fp3 = from.HydrogenFP3;
    out->capacity_fp3 = from.CapacityFP3;
    out->program_count = int(from.Program.size());
    out->program_length = from.ProgramLength;
    out->waiting_for_storage = from.WaitingForStorage ? 1 : 0;
    return 0;
}

int hslabs_star_ship_program(const hslabs_star_view *view, int ship, int index, int *q, int *r) {
    if (!view || !q || !r || !InRange(view->Star.Ships, ship) || !view->Star.Ships[ship].Miner ||
        !InRange(view->Star.Ships[ship].Miner->Program, index)) {
        return -1;
    }
    *q = view->Star.Ships[ship].Miner->Program[index].first;
    *r = view->Star.Ships[ship].Miner->Program[index].second;
    return 0;
}

int hslabs_quantum_star_jump_cost(hslabs_client *handle, int ship, int red_star_level) {
    return handle ? handle->Self->QuantumStarJumpCost(ship, red_star_level) : -1;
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
    out->miner = from.Miner ? 1 : 0;
    out->wears_count = int(from.Wears.size());
    out->hold_used = from.HoldUsed;
    out->hold_size = from.HoldSize;
    if (from.ShipmentDrone) {
        out->shipment_drone = 1;
        out->drone_hydrogen = from.ShipmentDrone->first;
        out->drone_seconds_left = from.ShipmentDrone->second;
    }
    out->white_star_only = from.WhiteStarOnly ? 1 : 0;
    out->refittable = from.Refittable ? 1 : 0;
    out->hydrogen_per_5000 = from.HydrogenPer5000;
    out->rush_discount = from.RushDiscount;
    if (from.DroneBay) {
        out->has_drone_bay = 1;
        out->drone_bay_slot = from.DroneBay->Slot;
        out->drone_bay_hold = from.DroneBay->Hold;
        out->drone_bay_launch_hydrogen = from.DroneBay->LaunchHydrogen;
        if (from.DroneBay->PayoutPercent) {
            out->has_drone_payout = 1;
            out->drone_payout_percent = *from.DroneBay->PayoutPercent;
        }
    }
    if (from.DroneRoot) {
        out->has_drone_root = 1;
        out->drone_root_x = from.DroneRoot->X;
        out->drone_root_y = from.DroneRoot->Y;
    }
    out->slot_count = int(from.SlotTypes.size());
    return 0;
}

int hslabs_star_ship_wears(const hslabs_star_view *view, int ship, int index, int *design) {
    if (!view || !design || !InRange(view->Star.Ships, ship) || !InRange(view->Star.Ships[ship].Wears, index)) {
        return -1;
    }
    *design = view->Star.Ships[ship].Wears[index];
    return 0;
}

int hslabs_star_ship_slot(const hslabs_star_view *view, int ship, int index, int *slot_type) {
    if (!view || !slot_type || !InRange(view->Star.Ships, ship) || !InRange(view->Star.Ships[ship].SlotTypes, index)) {
        return -1;
    }
    *slot_type = view->Star.Ships[ship].SlotTypes[index];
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
    out->speeds_mining = from.SpeedsMining ? 1 : 0;
    out->unlocked = from.Unlocked ? 1 : 0;
    out->launches_drone = from.LaunchesDrone ? 1 : 0;
    out->needs_target = from.NeedsTarget ? 1 : 0;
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
    out->under_construction = from.UnderConstruction ? 1 : 0;
    out->warp_lane = from.Lane ? 1 : 0;
    out->lane_linked_to = from.Lane ? from.Lane->LinkedTo : -1;
    out->lane_last_linked_to = from.Lane ? from.Lane->LastLinkedTo : -1;
    out->lane_activation_ticks = from.Lane ? from.Lane->ActivationTicksLeft : -1;
    out->research_station = from.Research ? 1 : 0;
    out->research_count = from.Research ? int(from.Research->size()) : 0;
    if (from.Sector) {
        out->in_sector = 1;
        out->sector_q = from.Sector->first;
        out->sector_r = from.Sector->second;
    }
    out->lane_activation_seconds = from.Lane ? from.Lane->ActivationSeconds : 0;
    out->has_level = from.Level ? 1 : 0;
    out->level = from.Level.value_or(0);
    if (from.Construction) {
        out->construction_seconds_left = from.Construction->SecondsLeft;
        out->construction_seconds_in_all = from.Construction->SecondsInAll;
    }
    if (from.Scanner) {
        out->scanner = 1;
        out->scan_ticks_left = from.Scanner->TicksLeft;
        out->scan_seconds_left = from.Scanner->SecondsLeft;
        out->scan_seconds = from.Scanner->ScanSeconds;
        if (from.Scanner->Target) {
            out->scanning = 1;
            out->scan_q = from.Scanner->Target->first;
            out->scan_r = from.Scanner->Target->second;
        }
    }
    if (from.Moon) {
        out->moon = 1;
        out->moon_size = from.Moon->Size;
        out->moon_planet = from.Moon->Planet;
        out->orbit_x = from.Moon->Center.X;
        out->orbit_y = from.Moon->Center.Y;
        out->orbit_radius = from.Moon->Radius;
        out->orbit_angle = from.Moon->Angle;
        out->orbit_period_seconds = from.Moon->PeriodSeconds;
    }
    out->has_hydrogen_left = from.HydrogenLeft ? 1 : 0;
    out->hydrogen_left = from.HydrogenLeft.value_or(0);
    out->hydrogen_left_fp3 = from.HydrogenLeftFP3.value_or(0);
    out->makes_shipments = from.MakesShipments ? 1 : 0;
    out->max_shipments = from.MaxShipments;
    out->can_make_shipments_now = from.CanMakeShipmentsNow ? 1 : 0;
    out->storage_max = from.StorageMax;
    out->holds_shipments = from.HoldsShipments ? 1 : 0;
    out->free_room = from.FreeRoom;
    out->dock_x = from.Dock.X;
    out->dock_y = from.Dock.Y;
    if (from.ShipmentTimer) {
        out->has_shipment_timer = 1;
        out->shipment_ticks_to_next = from.ShipmentTimer->TicksToNext;
        out->shipment_period_seconds = from.ShipmentTimer->PeriodSeconds;
        out->shipment_generating = from.ShipmentTimer->Generating ? 1 : 0;
    }
    if (from.Transfer) {
        out->transfer = 1;
        out->transfer_hydrogen_deposit = from.Transfer->HydrogenDeposit;
        out->transfer_auto = from.Transfer->Auto ? 1 : 0;
    }
    if (from.ArtifactBoost) {
        out->artifact_boost = 1;
        out->boost_max = from.ArtifactBoost->first;
        out->boost_count = from.ArtifactBoost->second;
    }
    if (from.CerberusBase) {
        out->cerberus_base = 1;
        out->base_hp = from.CerberusBase->HP;
        out->base_shield = from.CerberusBase->Shield;
        out->base_vulnerable = CopyInfo(from.CerberusBase->VulnerableTo, &out->base_vulnerable_to);
    }
    out->upgrading = from.Upgrading ? 1 : 0;
    return 0;
}

int hslabs_star_object_research(const hslabs_star_view *view, int object, int index, hslabs_research_slot *out) {
    if (!view || !out || !InRange(view->Star.Objects, object)) return -1;
    const auto &research = view->Star.Objects[object].Research;
    if (!research || !InRange(*research, index)) return -1;
    const views::ResearchSlotView &from = (*research)[index];
    *out = hslabs_research_slot{};
    out->slot = from.Slot;
    out->has_artifact = from.Artifact ? 1 : 0;
    if (from.Artifact) FillShipment(&out->artifact, *from.Artifact);
    out->ticks_left = from.TicksLeft;
    out->under_research = from.UnderResearch ? 1 : 0;
    out->ready_to_collect = from.ReadyToCollect ? 1 : 0;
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
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::optional<views::PlayerView> read = handle->Self->ReadPlayer();
        if (!read) return HSLABS_NO_STAR;
        if (player) {
            *player = hslabs_player{};
            player->id = read->Id;
            player->home_star = read->HomeStar;
            player->credits = read->Credits;
            player->hydrogen_fp3 = read->HydrogenFP3;
            Copy(player->name, read->Name);
            player->level = read->Level;
            player->xp = read->XP;
            player->level_xp = read->LevelXP;
            player->next_level_xp = read->NextLevelXP;
            player->credit_cap = read->CreditCap;
            player->hydrogen = read->Hydrogen;
            player->hydrogen_cap = read->HydrogenCap;
            player->credits_per_hour = read->CreditsPerHour;
            player->hydrogen_per_hour = read->HydrogenPerHour;
            player->next_income_seconds = read->NextIncomeSeconds;
            player->crystals = read->Crystals;
            player->ships = read->Ships;
            player->ship_slots = read->ShipSlots;
            player->corporation = read->Corporation;
        }
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_designs(hslabs_client *handle, hslabs_designs_view **designs) {
    if (designs) *designs = nullptr;
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::optional<std::vector<views::DesignView>> read = handle->Self->ReadDesigns();
        if (!read) return HSLABS_NO_STAR;
        if (designs) *designs = new hslabs_designs_view{std::move(*read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_info(hslabs_client *handle, int object, hslabs_info_view **info) {
    if (info) *info = nullptr;
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::optional<std::vector<views::InfoRowView>> read = handle->Self->ReadInfo(object);
        if (!read) return handle->Self->Counter() ? HSLABS_NOT_FOUND : HSLABS_NO_STAR;
        if (info) *info = new hslabs_info_view{std::move(*read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_info(hslabs_info_view *info) { delete info; }

int hslabs_info_count(const hslabs_info_view *info) { return info ? int(info->Rows.size()) : 0; }

int hslabs_info_row_at(const hslabs_info_view *info, int index, hslabs_info_row *out) {
    if (!info || !out || !InRange(info->Rows, index)) return -1;
    const views::InfoRowView &from = info->Rows[index];
    *out = hslabs_info_row{};
    Copy(out->label, from.Label);
    Copy(out->description, from.Description);
    Copy(out->unit, from.Unit);
    out->kind = int(from.Value);
    out->now = from.Now;
    out->has_next = from.Next.has_value();
    out->next = from.Next.value_or(0);
    out->of = from.Of;
    out->resource = from.Resource;
    out->boosted = from.Boosted;
    out->upgrade_only = from.UpgradeOnly;
    return 0;
}

hslabs_result hslabs_read_chat(hslabs_client *handle, hslabs_chat_page page, hslabs_chat_view **chat) {
    if (chat) *chat = nullptr;
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::vector<views::ChatLineView> read = handle->Self->ReadChat(static_cast<hslabs::ChatPage>(page));
        if (chat) *chat = new hslabs_chat_view{std::move(read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_chat(hslabs_chat_view *chat) { delete chat; }

int hslabs_chat_count(const hslabs_chat_view *chat) { return chat ? int(chat->Lines.size()) : 0; }

int hslabs_chat_line_at(const hslabs_chat_view *chat, int index, hslabs_chat_line *out) {
    if (!chat || !out || !InRange(chat->Lines, index)) return -1;
    const views::ChatLineView &from = chat->Lines[index];
    *out = hslabs_chat_line{};
    out->id = from.Id;
    Copy(out->type, from.Type);
    out->has_sender = CopyInfo(from.Sender, &out->sender);
    out->sent_milliseconds = from.SentMilliseconds;
    Copy(out->text, from.Text);
    out->channel = from.Channel;
    out->int_param = from.IntParam;
    out->long_param = from.LongParam;
    Copy(out->string_param, from.StringParam);
    return 0;
}

hslabs_result hslabs_send_chat(hslabs_client *handle, hslabs_chat_page page, const char *text, int send,
                               hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        return c.SendChat(static_cast<hslabs::ChatPage>(page), text ? text : "", send);
    });
}

void hslabs_free_designs(hslabs_designs_view *designs) { delete designs; }

int hslabs_designs_count(const hslabs_designs_view *designs) { return designs ? int(designs->Designs.size()) : 0; }

int hslabs_designs_design(const hslabs_designs_view *designs, int design, hslabs_design *out) {
    if (!designs || !out || !InRange(designs->Designs, design)) return -1;
    const views::DesignView &from = designs->Designs[design];
    *out = hslabs_design{};
    out->index = from.Index;
    Copy(out->name, from.Name);
    Copy(out->ship_type, from.ShipType);
    out->module_count = int(from.Modules.size());
    return 0;
}

int hslabs_designs_module(const hslabs_designs_view *designs, int design, int index, hslabs_design_module *out) {
    if (!designs || !out || !InRange(designs->Designs, design) || !InRange(designs->Designs[design].Modules, index)) {
        return -1;
    }
    const views::DesignModuleView &from = designs->Designs[design].Modules[index];
    *out = hslabs_design_module{};
    out->slot = from.Slot;
    Copy(out->type, from.Type);
    out->quantum_type = from.QuantumType;
    return 0;
}

}  // extern "C"

hslabs_result hslabs_read_tables(hslabs_client *handle, hslabs_tables_view **tables) {
    if (tables) *tables = nullptr;
    if (!handle) return HSLABS_FAILED;
    try {
        views::TablesView read = handle->Self->ReadTables();
        if (tables) *tables = new hslabs_tables_view{std::move(read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_tables(hslabs_tables_view *tables) { delete tables; }

void hslabs_tables_info(const hslabs_tables_view *tables, hslabs_tables *out) {
    if (!out) return;
    *out = hslabs_tables{};
    if (!tables) return;
    out->sector_row_count = int(tables->Tables.YellowStarSectors.size());
    out->planet_type_count = int(tables->Tables.PlanetTypes.size());
    out->building_type_count = int(tables->Tables.BuildingTypes.size());
    out->planet_upgrade_count = int(tables->Tables.PlanetUpgrades.size());
    Copy(out->red_star_scanner, tables->Tables.RedStarScanner);
    out->hydrogen_unit = tables->Tables.HydrogenUnit;
}

int hslabs_tables_sector_row(const hslabs_tables_view *tables, int row, hslabs_sector_row *out) {
    if (!tables || !out || !InRange(tables->Tables.YellowStarSectors, row)) return -1;
    const views::YellowStarSectorRowView &from = tables->Tables.YellowStarSectors[row];
    *out = hslabs_sector_row{};
    out->index = from.Index;
    Copy(out->name, from.Name);
    out->weight = from.Weight;
    out->min_scanner_level = from.MinScannerLevel;
    out->blue_star_anomaly = from.BlueStarAnomaly ? 1 : 0;
    out->planet_type_count = int(from.PlanetTypes.size());
    out->moons = from.Moons;
    out->asteroids_max = from.AsteroidsMax;
    out->hydrogen_per_day = from.HydrogenPerDay;
    out->bases = from.Bases;
    if (from.BaseModel) {
        out->has_base_model = 1;
        Copy(out->base_model, *from.BaseModel);
    }
    return 0;
}

int hslabs_tables_sector_row_planet_type(const hslabs_tables_view *tables, int row, int index, char *type,
                                         int capacity) {
    if (!tables || !type || capacity <= 0 || !InRange(tables->Tables.YellowStarSectors, row)) return -1;
    const auto &types = tables->Tables.YellowStarSectors[row].PlanetTypes;
    if (!InRange(types, index)) return -1;
    hslabs::capi::CopyText(type, capacity, types[index]);
    return 0;
}

int hslabs_tables_planet_type(const hslabs_tables_view *tables, int type, hslabs_planet_type *out) {
    if (!tables || !out || !InRange(tables->Tables.PlanetTypes, type)) return -1;
    const views::PlanetTypeView &from = tables->Tables.PlanetTypes[type];
    *out = hslabs_planet_type{};
    Copy(out->name, from.Name);
    out->colonize_cost = from.ColonizeCost;
    out->model_count = int(from.Models.size());
    out->storage_count = int(from.CreditStorage.size());
    return 0;
}

int hslabs_tables_planet_type_model(const hslabs_tables_view *tables, int type, int index, char *model, int capacity) {
    if (!tables || !model || capacity <= 0 || !InRange(tables->Tables.PlanetTypes, type)) return -1;
    const auto &models = tables->Tables.PlanetTypes[type].Models;
    if (!InRange(models, index)) return -1;
    hslabs::capi::CopyText(model, capacity, models[index]);
    return 0;
}

int hslabs_tables_planet_type_storage(const hslabs_tables_view *tables, int type, int level, int *storage) {
    if (!tables || !storage || !InRange(tables->Tables.PlanetTypes, type)) return -1;
    const auto &levels = tables->Tables.PlanetTypes[type].CreditStorage;
    if (!InRange(levels, level)) return -1;
    *storage = levels[level];
    return 0;
}

namespace {

size_t LevelCount(const views::BuildingTypeView &type) {
    return std::max({type.Costs.size(), type.BuildSeconds.size(), type.RedStarLevels.size(), type.ScanCosts.size(),
                     type.ScanSeconds.size()});
}

int At(const std::vector<int> &values, int index) { return index < int(values.size()) ? values[index] : -1; }

}  // namespace

int hslabs_tables_building_type(const hslabs_tables_view *tables, int type, hslabs_building_type *out) {
    if (!tables || !out || !InRange(tables->Tables.BuildingTypes, type)) return -1;
    const views::BuildingTypeView &from = tables->Tables.BuildingTypes[type];
    *out = hslabs_building_type{};
    Copy(out->name, from.Name);
    out->levels = from.Levels;
    out->separate_per_level = from.SeparatePerLevel ? 1 : 0;
    out->level_count = int(LevelCount(from));
    return 0;
}

int hslabs_tables_building_level(const hslabs_tables_view *tables, int type, int level, hslabs_building_level *out) {
    if (!tables || !out || !InRange(tables->Tables.BuildingTypes, type)) return -1;
    const views::BuildingTypeView &from = tables->Tables.BuildingTypes[type];
    if (level < 0 || size_t(level) >= LevelCount(from)) return -1;
    *out = hslabs_building_level{At(from.Costs, level), At(from.BuildSeconds, level), At(from.RedStarLevels, level),
                                 At(from.ScanCosts, level), At(from.ScanSeconds, level)};
    return 0;
}

int hslabs_tables_planet_upgrade(const hslabs_tables_view *tables, int level, hslabs_planet_upgrade *out) {
    if (!tables || !out || !InRange(tables->Tables.PlanetUpgrades, level)) return -1;
    const views::PlanetUpgradeView &from = tables->Tables.PlanetUpgrades[level];
    *out = hslabs_planet_upgrade{from.Cost, from.Seconds, from.RedStarLevel};
    return 0;
}

hslabs_result hslabs_quote_building(hslabs_client *handle, const char *type, hslabs_building_quote *quote) {
    if (quote) *quote = hslabs_building_quote{};
    if (!handle) return HSLABS_NO_STAR;
    if (!type || !quote) return HSLABS_FAILED;
    try {
        if (!handle->Self->ReadPlayer()) return HSLABS_NO_STAR;
        std::optional<views::BuildingQuoteView> read = handle->Self->QuoteBuilding(type);
        if (!read) return HSLABS_REFUSED;
        *quote = hslabs_building_quote{read->Similar, read->Cost, read->Seconds};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

// ---- Local simulation (hslabs_sim.h) ----

hslabs_result hslabs_sim_open_forecast(hslabs_client *handle, hslabs_client **forecast) {
    if (forecast) *forecast = nullptr;
    if (!handle) return HSLABS_NO_STAR;
    try {
        std::unique_ptr<hslabs::Client> made = hslabs::sim::Forecast(*handle->Self);
        if (!made) return HSLABS_NO_STAR;
        if (forecast) *forecast = new hslabs_client{std::move(made)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

int hslabs_sim_is_forecast(hslabs_client *handle) { return handle && hslabs::sim::IsForecast(*handle->Self) ? 1 : 0; }

hslabs_result hslabs_sim_tick(hslabs_client *handle, int ticks, int (*step)(void *context, int ticks), void *context,
                              hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        if (!step) return hslabs::sim::Tick(c, ticks);
        return hslabs::sim::Tick(c, ticks, [&](int played) { return step(context, played) != 0; });
    });
}

hslabs_result hslabs_sim_play_time_away(hslabs_client *handle, int seconds, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::PlayTimeAway(c, seconds); });
}

hslabs_result hslabs_sim_roll_counter(hslabs_client *handle, int rolls, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::RollCounter(c, rolls); });
}

hslabs_result hslabs_sim_reveal_sector(hslabs_client *handle, int scanner, int q, int r, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::RevealSector(c, scanner, q, r); });
}

hslabs_result hslabs_sim_set_credits(hslabs_client *handle, int credits, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::SetCredits(c, credits); });
}

hslabs_result hslabs_sim_add_credits(hslabs_client *handle, int credits, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::AddCredits(c, credits); });
}

hslabs_result hslabs_sim_place_building(hslabs_client *handle, const char *type, int x, int y, int *building,
                                        hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        return hslabs::sim::PlaceBuilding(c, type ? type : "", hslabs::views::Point{x, y}, building);
    });
}

hslabs_result hslabs_sim_remove_design(hslabs_client *handle, int design, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::RemoveDesign(c, design); });
}

hslabs_result hslabs_sim_set_shipment_aside(hslabs_client *handle, int holder, int shipment, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::SetShipmentAside(c, holder, shipment); });
}

hslabs_result hslabs_sim_land_shipment(hslabs_client *handle, int shipment, int holder, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::LandShipment(c, shipment, holder); });
}

hslabs_result hslabs_sim_set_hydrogen(hslabs_client *handle, int hydrogen, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::SetHydrogen(c, hydrogen); });
}

hslabs_result hslabs_sim_add_shipment(hslabs_client *handle, int holder, int shipment, int destination, int reward,
                                      hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return hslabs::sim::AddShipment(c, holder, {shipment, destination, reward}); });
}

hslabs_result hslabs_sim_remove_shipment(hslabs_client *handle, int holder, int shipment, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::RemoveShipment(c, holder, shipment); });
}

hslabs_result hslabs_sim_move_shipment(hslabs_client *handle, int from, int to, int shipment, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::MoveShipment(c, from, to, shipment); });
}

hslabs_result hslabs_sim_set_shipment_destination(hslabs_client *handle, int holder, int shipment, int destination,
                                                  hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) {
        return hslabs::sim::SetShipmentDestination(c, holder, shipment, destination);
    });
}

hslabs_result hslabs_sim_set_artifact(hslabs_client *handle, int holder, int shipment, int level, int slots,
                                      hslabs_outcome *outcome) {
    return Act(handle, outcome,
               [&](hslabs::Client &c) { return hslabs::sim::SetArtifact(c, holder, shipment, level, slots); });
}

hslabs_result hslabs_sim_remove_waiting_artifact(hslabs_client *handle, int station, hslabs_outcome *outcome) {
    return Act(handle, outcome, [&](hslabs::Client &c) { return hslabs::sim::RemoveWaitingArtifact(c, station); });
}

// ---- Replaying a recording ----

hslabs_result hslabs_replay_message(hslabs_client *handle, const uint8_t *bytes, int size, hslabs_outcome *outcome) {
    std::vector<uint8_t> message(bytes, bytes + (bytes && size > 0 ? size : 0));
    return Act(handle, outcome, [&](hslabs::Client &c) { return c.Replay(message); });
}

// ---- Rebuilt stars ----

hslabs_result hslabs_read_recorded_message(const uint8_t *bytes, int size, hslabs_recorded_message *out) {
    if (!out) return HSLABS_FAILED;
    *out = hslabs_recorded_message{};
    try {
        hslabs::RecordedMessage read =
            hslabs::ReadRecordedMessage(std::vector<uint8_t>(bytes, bytes + (bytes && size > 0 ? size : 0)));
        out->kind = static_cast<int>(read.Kind);
        out->type = read.Type;
        Copy(out->name, read.Name);
        out->star = read.Star;
        out->player = read.Player;
        out->subtick = read.Subtick;
        out->checksum = read.Checksum;
        out->orders = read.Orders;
        out->fast_forward_seconds = read.FastForwardSeconds;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

namespace {

hslabs_result LoadRebuiltStar(const uint8_t *bytes, int size, hslabs_rebuilt_star **star, bool recordFastForward) {
    if (star) *star = nullptr;
    try {
        std::vector<uint8_t> data(bytes, bytes + (bytes && size > 0 ? size : 0));
        auto loaded =
            recordFastForward ? hslabs::RebuiltStar::LoadRecordingFastForward(data) : hslabs::RebuiltStar::Load(data);
        if (star) *star = new hslabs_rebuilt_star{std::move(loaded), {}, {}, {}};
        return HSLABS_OK;
    } catch (const std::invalid_argument &) {
        return HSLABS_REFUSED;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

}  // namespace

hslabs_result hslabs_load_rebuilt_star(const uint8_t *bytes, int size, hslabs_rebuilt_star **star) {
    return LoadRebuiltStar(bytes, size, star, false);
}

hslabs_result hslabs_load_rebuilt_star_recording_fast_forward(const uint8_t *bytes, int size,
                                                              hslabs_rebuilt_star **star) {
    return LoadRebuiltStar(bytes, size, star, true);
}

hslabs_result hslabs_rebuilt_star_fast_forward(const hslabs_rebuilt_star *star, hslabs_fast_forward **fast_forward) {
    if (fast_forward) *fast_forward = nullptr;
    if (!star || !fast_forward) return HSLABS_NOT_FOUND;
    try {
        std::optional<hslabs::FastForward> kept = star->Self->FastForwardOnLoad();
        if (!kept) return HSLABS_NOT_FOUND;
        *fast_forward = new hslabs_fast_forward{std::move(*kept)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_rebuilt_star_record_replay(hslabs_rebuilt_star *star, int64_t local_player, int has_our_corporation,
                                       int64_t our_corporation) {
    if (!star) return;
    try {
        star->Self->RecordReplay(local_player,
                                 has_our_corporation ? std::optional<int64_t>(our_corporation) : std::nullopt);
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

void hslabs_rebuilt_star_sample_replay(hslabs_rebuilt_star *star) {
    if (!star) return;
    try {
        star->Self->SampleReplay();
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

void hslabs_rebuilt_star_note_replay_order(hslabs_rebuilt_star *star, const char *class_name, int64_t player, int ship,
                                           const char *module, int ran) {
    if (!star || !class_name) return;
    try {
        star->Self->NoteReplayOrder(class_name, player, ship >= 0 ? std::optional<int>(ship) : std::nullopt,
                                    module && *module ? std::optional<std::string>(module) : std::nullopt, ran != 0);
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

void hslabs_rebuilt_star_note_replay_loss(hslabs_rebuilt_star *star, int ship, int64_t last_damaged_by,
                                          const char *how) {
    if (!star || !how) return;
    try {
        star->Self->NoteReplayLoss(ship, last_damaged_by, how);
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

hslabs_result hslabs_rebuilt_star_end_replay(hslabs_rebuilt_star *star, hslabs_replay **replay) {
    if (replay) *replay = nullptr;
    if (!star || !replay) return HSLABS_NOT_FOUND;
    try {
        std::optional<hslabs::Replay> ended = star->Self->EndReplay();
        if (!ended) return HSLABS_NOT_FOUND;
        *replay = new hslabs_replay{std::move(*ended)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

struct hslabs_recorded_export {
    hslabs::RecordedExport Self;
};

hslabs_result hslabs_export_recorded_message(const uint8_t *bytes, int size, hslabs_recorded_export **exported) {
    if (exported) *exported = nullptr;
    if (!bytes || size <= 0 || !exported) return HSLABS_NOT_FOUND;
    try {
        std::optional<hslabs::RecordedExport> made = hslabs::ExportRecordedMessage({bytes, bytes + size});
        if (!made) return HSLABS_NOT_FOUND;
        *exported = new hslabs_recorded_export{std::move(*made)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_recorded_export(hslabs_recorded_export *exported) { delete exported; }

void hslabs_recorded_export_info(const hslabs_recorded_export *exported, int *star, int *save_data_size) {
    if (star) *star = exported && exported->Self.Star ? 1 : 0;
    if (save_data_size) *save_data_size = exported ? (int)exported->Self.SaveData.size() : 0;
}

const uint8_t *hslabs_recorded_export_save_data(const hslabs_recorded_export *exported) {
    return exported && !exported->Self.SaveData.empty() ? exported->Self.SaveData.data() : nullptr;
}

const char *hslabs_recorded_export_json(const hslabs_recorded_export *exported) {
    return exported ? exported->Self.Json.c_str() : "";
}

void hslabs_free_rebuilt_star(hslabs_rebuilt_star *star) { delete star; }

int64_t hslabs_rebuilt_star_id(const hslabs_rebuilt_star *star) { return star ? star->Self->Id() : 0; }

int hslabs_rebuilt_star_subtick(const hslabs_rebuilt_star *star) { return star ? star->Self->Subtick() : 0; }

int hslabs_rebuilt_star_checksum(const hslabs_rebuilt_star *star) { return star ? star->Self->Checksum() : 0; }

int hslabs_ticks_per_second(void) { return hslabs::RebuiltStar::TicksPerSecond(); }

int hslabs_rebuilt_star_schedule(hslabs_rebuilt_star *star, const uint8_t *bytes, int size, int *last_subtick) {
    if (!star) return -1;
    try {
        auto [orders, last] = star->Self->Schedule(std::vector<uint8_t>(bytes, bytes + (bytes && size > 0 ? size : 0)));
        if (last_subtick) *last_subtick = last;
        return orders;
    } catch (const std::exception &) {
        return -1;
    }
}

int hslabs_rebuilt_star_schedule_held(hslabs_rebuilt_star *star, const uint8_t *bytes, int size, int *last_subtick) {
    if (!star) return -1;
    try {
        auto [orders, last] =
            star->Self->ScheduleHeld(std::vector<uint8_t>(bytes, bytes + (bytes && size > 0 ? size : 0)));
        if (last_subtick) *last_subtick = last;
        return orders;
    } catch (const std::exception &) {
        return -1;
    }
}

int hslabs_rebuilt_star_due(hslabs_rebuilt_star *star) {
    if (!star) return 0;
    star->Due = star->Self->Due();
    return int(star->Due.size());
}

int hslabs_rebuilt_star_due_order(const hslabs_rebuilt_star *star, int index, hslabs_rebuilt_order *out) {
    if (!star || !out || index < 0 || index >= int(star->Due.size())) return -1;
    const hslabs::RebuiltStar::Order &order = star->Due[index];
    *out = hslabs_rebuilt_order{};
    out->subtick = order.Subtick;
    Copy(out->class_name, order.Class);
    out->player = order.Player;
    out->ship = order.Ship.value_or(-1);
    Copy(out->module, order.Module.value_or(""));
    out->runs = order.Runs ? 1 : 0;
    return 0;
}

hslabs_result hslabs_rebuilt_star_tick(hslabs_rebuilt_star *star) {
    if (!star) return HSLABS_FAILED;
    try {
        star->Self->Tick();
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

int hslabs_rebuilt_star_ships(hslabs_rebuilt_star *star) {
    if (!star) return 0;
    star->Ships = star->Self->Ships();
    return int(star->Ships.size());
}

int hslabs_rebuilt_star_ship(const hslabs_rebuilt_star *star, int index, hslabs_rebuilt_ship *out) {
    if (!star || !out || index < 0 || index >= int(star->Ships.size())) return -1;
    const hslabs::RebuiltStar::Ship &ship = star->Ships[index];
    *out = hslabs_rebuilt_ship{};
    out->id = ship.Id;
    out->owner = ship.Owner;
    Copy(out->type, ship.Type);
    out->level = ship.Level;
    out->hp = ship.HP;
    out->max_hp = ship.MaxHP;
    out->last_damaged_by = ship.LastDamagedBy;
    out->jumping = ship.Jumping ? 1 : 0;
    out->destroyed_pending_jump = ship.DestroyedPendingJump ? 1 : 0;
    out->drone = ship.Drone ? 1 : 0;
    out->drone_lifetime_ticks = ship.DroneLifetimeTicks;
    return 0;
}

void hslabs_rebuilt_star_player_name(const hslabs_rebuilt_star *star, int64_t player, char *name, int capacity) {
    if (!name || capacity <= 0) return;
    hslabs::capi::CopyText(name, capacity, star ? star->Self->PlayerName(player) : "");
}

hslabs_result hslabs_rebuilt_star_read(const hslabs_rebuilt_star *star, hslabs_star_view **view) {
    if (view) *view = nullptr;
    if (!star) return HSLABS_FAILED;
    try {
        if (view) *view = new hslabs_star_view{star->Self->Read()};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_rebuilt_star_player_corporation(const hslabs_rebuilt_star *star, int64_t player,
                                                     int64_t *corporation) {
    if (corporation) *corporation = 0;
    if (!star) return HSLABS_FAILED;
    try {
        std::optional<int64_t> found = star->Self->PlayerCorporation(player);
        if (!found) return HSLABS_NOT_FOUND;
        if (corporation) *corporation = *found;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_rebuilt_star_record_departures(hslabs_rebuilt_star *star, int on) {
    if (star) star->Self->RecordDepartures(on != 0);
}

hslabs_result hslabs_rebuilt_star_take_departures(hslabs_rebuilt_star *star, hslabs_departure *departures, int capacity,
                                                  int *count) {
    if (count) *count = 0;
    if (!star) return HSLABS_FAILED;
    try {
        for (hslabs::ShipDeparture &left : star->Self->TakeDepartures()) star->Departures.push_back(std::move(left));
        int written = 0;
        while (departures && written < capacity && !star->Departures.empty()) {
            const hslabs::ShipDeparture &left = star->Departures.front();
            hslabs_departure &out = departures[written++];
            out = hslabs_departure{};
            out.ship = left.Ship;
            out.owner = left.Owner;
            hslabs::capi::CopyText(out.type, left.Type);
            out.level = left.Level;
            out.drone = left.Drone ? 1 : 0;
            out.last_damager = left.LastDamager;
            out.how = static_cast<int>(left.How);
            star->Departures.pop_front();
        }
        if (count) *count = written;
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_recorded_held_orders(const uint8_t *bytes, int size, hslabs_held_order *orders, int capacity,
                                               int *count) {
    if (count) *count = 0;
    if (!bytes || size <= 0) return HSLABS_REFUSED;
    try {
        std::vector<hslabs::HeldOrder> held = hslabs::RebuiltStar::ReadHeldOrders({bytes, bytes + size});
        for (size_t i = 0; orders && i < held.size() && (int)i < capacity; i++) {
            orders[i] = hslabs_held_order{};
            orders[i].subtick = held[i].Subtick;
            orders[i].player = held[i].Player;
            hslabs::capi::CopyText(orders[i].command, held[i].Command);
            orders[i].target = held[i].Target;
        }
        if (count) *count = (int)held.size();
        return HSLABS_OK;
    } catch (const std::invalid_argument &) {
        return HSLABS_REFUSED;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

namespace hslabs::unstable::rebuilt {

game::Object *System(const hslabs_rebuilt_star *star) { return star ? System(*star->Self) : nullptr; }

}  // namespace hslabs::unstable::rebuilt
