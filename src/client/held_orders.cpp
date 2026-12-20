#include <hslabs/unstable/client/held_orders.hpp>

#include <hslabs/unstable/game_names.hpp>

#include <algorithm>

namespace hslabs::unstable::held_orders {

namespace {

const game::ClassName Response{"Logic", "Logic", "LogicMessageFutureCommandsForAllianceResponse"};
const game::FieldName FutureCommands{Response, "FutureCommands"};
const game::FieldName CommandPlayer{names::LogicCommand, "m_playerId"};
const game::MethodName TargetObject{names::LogicCommand, "client_GetFutureCommandTargetObjectId", 0};

}  // namespace

game::Object *Orders(game::Object *response) {
    return response ? FutureCommands.Read<game::Object *>(response) : nullptr;
}

std::string CommandName(game::Object *command) {
    std::string name = game::ShortClassOf(command);
    if (name.rfind("Logic", 0) == 0) name = name.substr(5);
    if (name.rfind("Command", 0) == 0) name = name.substr(7);
    if (name.size() > 7 && name.compare(name.size() - 7, 7, "Command") == 0) name.resize(name.size() - 7);
    return name;
}

std::vector<HeldOrder> Read(game::Object *response) {
    std::vector<HeldOrder> orders;
    game::ForEachEntry<int32_t, game::Object *>(Orders(response), [&](int32_t subtick, game::Object *list) {
        if (!list) return;
        auto *commands = reinterpret_cast<game::List<game::Object *> *>(list);
        for (int i = 0; i < commands->size; i++) {
            game::Object *command = commands->items->m_Items[i];
            if (!command) continue;
            orders.push_back({subtick, CommandPlayer.Read<int64_t>(command), CommandName(command),
                              game::CallVirtual<int>(command, TargetObject)});
        }
    });
    std::stable_sort(orders.begin(), orders.end(),
                     [](const HeldOrder &a, const HeldOrder &b) { return a.Subtick < b.Subtick; });
    return orders;
}

}  // namespace hslabs::unstable::held_orders
