#pragma once

#include <string_view>

#include <game/game.hpp>

namespace dvars {
constexpr std::string_view CONFIG_FILE_PATH = "boiii_players/user/config.cfg";

// Sets a saved dvar because of a launch option. It lasts until the game closes
// or the player changes it: until then the config keeps the player's own value.
void override_for_session(game::EngineDependentDvarMut dvar, bool value);
void override_for_session(game::EngineDependentDvarMut dvar, int32_t value);
} // namespace dvars
