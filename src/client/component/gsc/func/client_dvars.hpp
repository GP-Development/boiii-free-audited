#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

// What a host's scripts may set on another player's PC with setclientdvar. Only
// settings that change how the match looks, and only to numbers, so nothing
// can point at a file, an address or a command. Kept free of game headers so
// that tests/client_dvars_test.cpp can cover it
namespace gsc::func::client_dvars {
inline constexpr std::array<std::string_view, 12> ALLOWED{
    "cg_draw2d",
    "cg_drawcrosshair",
    "cg_fov",
    "cg_fov_default",
    "cg_fovmin",
    "cg_fovscale",
    "cg_gun_x",
    "cg_gun_y",
    "cg_gun_z",
    "cg_thirdperson",
    "cg_thirdpersonangle",
    "cg_thirdpersonrange",
};

inline bool is_allowed(const std::string_view name,
                       const std::string_view value) {
  std::string lowered(name);
  std::ranges::transform(lowered, lowered.begin(), [](const char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return std::ranges::find(ALLOWED, lowered) != ALLOWED.end() &&
         !value.empty() && value.size() <= 16 &&
         std::ranges::all_of(value, [](const char c) {
           return (c >= '0' && c <= '9') || c == '.' || c == '-';
         });
}
} // namespace gsc::func::client_dvars
