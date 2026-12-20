#include <hslabs/unstable/actions/miner_program.hpp>

#include "order_checks.hpp"

#include <set>

namespace hslabs::unstable::actions {

namespace {

using game::Object;

const game::ClassName MiningComponent{"Logic", "Logic", "LogicMiningComponent"};
const game::MethodName MaxSectors{MiningComponent, "GetMaxMiningSectorsToClear", 0};
const game::ClassName HexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::MethodName GetSector{HexGridMap, "GetSector", 2};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};
const game::ClassName Sector{"Logic", "Logic", "LogicSector"};
const game::MethodName HasCerberus{Sector, "HasCerberus", 0};
const game::MethodName IsVisibleByPlayer{Sector, "IsVisibleByPlayer", 1};
const game::ClassName SetMinerProgram{"Logic", "Logic", "LogicCommandSetMinerProgram"};
const game::MethodName NewSetMinerProgram{SetMinerProgram, ".ctor", 2};

std::string Named(std::pair<int, int> sector) {
    return std::to_string(sector.first) + "," + std::to_string(sector.second);
}

}  // namespace

int MinerProgramLength(Object *miner) {
    Object *mining = miner ? objects::Component(miner, MiningComponent) : nullptr;
    return mining ? game::Run<int>(MaxSectors, mining) : 0;
}

PlannedOrder PlanSetMinerProgram(Object *player, Object *system, Object *miner,
                                 const std::vector<std::pair<int, int>> &sectors) {
    using order_checks::Refuse;
    if (!player || !system || !miner) return Refuse("no such ship");
    int length = MinerProgramLength(miner);
    if (length == 0) return Refuse("not a Miner");
    // The UI offers "program" only once as many sectors are picked as the Miner clears.
    if ((int)sectors.size() != length) {
        return Refuse("a program of this Miner's is " + std::to_string(length) + " sectors");
    }
    std::set<std::pair<int, int>> picked;
    std::vector<int> cells;
    for (const auto &at : sectors) {
        // PlacementPrompt.OnSectorClicked: a sector picked already takes the picks back.
        if (!picked.insert(at).second) return Refuse("sector " + Named(at) + " is in the program twice");
        Object *sector = game::Run<Object *>(GetSector, HexGrid.Read<Object *>(system), at.first, at.second);
        if (!sector) return Refuse("no sector " + Named(at) + " in the star");
        // PlacementPrompt.IsValidSector: the UI ignores a pick of any other.
        if (at == std::pair{0, 0}) return Refuse("the star's own sector cannot be mined");
        if (game::Run<bool>(HasCerberus, sector)) return Refuse("sector " + Named(at) + " holds Cerberus");
        if (!game::Run<bool>(IsVisibleByPlayer, sector, names::PlayerId(player))) {
            return Refuse("sector " + Named(at) + " is not explored");
        }
        cells.push_back(at.first);
        cells.push_back(at.second);
    }
    PlannedOrder plan;
    plan.Command = game::Handle(SetMinerProgram.Get().CreateNewInstance());
    game::Run<void>(NewSetMinerProgram, plan.Command.Get(), miner, objects::NewIntList(cells));
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
