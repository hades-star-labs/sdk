// What a recorded star or player message holds, described as the game's C# capture tool exports it.
//
// - A star (LogicMessageSolarSystemData), loaded the way the client loads it (Compression.Decompress, then
//   LogicSolarSystem.LoadFromFB): the decompressed save data, for decoding again later, and a description of every
//   sector with its planets and moons, buildings, ships with their fitted modules, Cerberus bases (data row, level, HP,
//   the player a Quantum base is assigned to, its server-made weapons) and Cerberus wave (the ships of each stage).
//   Planet and building levels are the game's zero-based upgrade level plus one, as the game shows them.
// - The player's own record (LogicMessageFullPlayerUpdate), loaded the way the client loads it
//   (LogicHumanPlayer.LoadFromFB): level, influence, economy, Red Star progress, every module's research (level,
//   blueprints, Dark and Light Quantum levels), ship design levels, research in progress and the linked Quantum Star.
//   Contact details and notification settings are left out.
//
// The capture tool writes each description indented by two spaces (System.Text.Json's WriteIndented).
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/json/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace hslabs::unstable::message_export {

using Json = nlohmann::ordered_json;

/// A recorded message's export: for a star, its save data and description; for the player's record, its description.
struct Exported {
    bool Star = false;
    std::vector<uint8_t> SaveData;
    Json Description;
};

/// Exports a recorded message (its type then its body). Throws std::runtime_error for one that is neither a star's
/// data nor a player record, or that cannot be read.
Exported Export(const std::vector<uint8_t> &plain);

/// The descriptions themselves.
Json DescribeSystem(int64_t systemId, const std::vector<uint8_t> &saved);
Json DescribePlayer(game::Object *player);

}  // namespace hslabs::unstable::message_export
