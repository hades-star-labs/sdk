// A rebuilt star's game objects (hslabs/rebuilt_star.hpp), for a program that reads more of it than the views give.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/rebuilt_star.hpp>
#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <vector>

struct hslabs_rebuilt_star;

namespace hslabs::unstable::rebuilt {

/// A message's bytes (its type then its body) read into the game's message, or null for bytes too short, cut short or
/// of a type the game does not make.
game::Object *Unpack(const std::vector<uint8_t> &bytes);
/// The rebuilt star's LogicSolarSystem.
game::Object *System(const RebuiltStar &star);
/// The same, for the C API's handle.
game::Object *System(const hslabs_rebuilt_star *star);

}  // namespace hslabs::unstable::rebuilt
