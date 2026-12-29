#pragma once

#include <game/utils.hpp>

// Cheat states that are kept per player, not in a dvar
namespace cheat_state {
// Bits of gentity_s::flags. The same in every Call of Duty with this engine
constexpr int32_t GOD_BITS = 0x1 | 0x2; // god, demigod
// Bits of get_client_flags()
constexpr int32_t NOCLIP_BIT = 0x1;
constexpr int32_t FLY_BITS = NOCLIP_BIT | 0x2; // noclip, ufo

inline int32_t &get_client_flags(game::level::gclient_t *client) {
  return *reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(client) +
                                      game::select<uint32_t>(0x16FE4, 0x16FF4));
}
} // namespace cheat_state
