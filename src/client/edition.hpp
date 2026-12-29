#pragma once

#include <array>
#include <string_view>

// This source is built into two programs: boiii.exe, for hosting and playing,
// and boiii-client.exe, for joining games. Inside the code the second one is
// called "guest", because "client" already means "the game, as opposed to the
// dedicated server" (is_client(), client_component).
//
// premake5.lua defines BOIII_GUEST for the guest project only. It is decided at
// build time on purpose: no option, config, menu or script can change it.
//
// Only include this from src/client. src/common is compiled once for both
// programs, so it can't know which one it is in.
namespace edition {
#ifdef BOIII_GUEST
inline constexpr bool IS_GUEST = true;
inline constexpr std::string_view NAME = "BOIII Free Audited Client";
inline constexpr std::string_view EXE_NAME = "boiii-client.exe";
// Launch options that don't exist in this edition, without dashes. They are
// dropped before the command line is read, so typing one changes nothing.
inline constexpr std::array<std::string_view, 9> REMOVED_OPTIONS{
    "c",        "cheats", "enable-cheats", "console",   "noconsole",
    "fulllogs", "nologs", "headless",      "dedicated",
};
#else
inline constexpr bool IS_GUEST = false;
inline constexpr std::string_view NAME = "BOIII Free Audited";
inline constexpr std::string_view EXE_NAME = "boiii.exe";
inline constexpr std::array<std::string_view, 0> REMOVED_OPTIONS{};
#endif
} // namespace edition
