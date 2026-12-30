#pragma once

#include <game/game.hpp>

#include <utils/folder_hash.hpp>

// Decides which mods and custom maps are loaded at all. The engine's old code
// reads their files with few checks, and their scripts can use files, programs
// and DLLs, so loading one is like running a program. Only content listed in
// %LOCALAPPDATA%\boiii\trusted_mods.txt is loaded, and only the owner edits
// that file: see docs/trusting-mods.md.
namespace content_trust {
// Call before a mod or custom map is loaded; nullptr means none. False means it
// must not be loaded because the owner hasn't trusted it; the player was told.
bool allow_load(game::ZoneType type, const game::ugc::UGCItem *item);

// True after allow_load last refused something
bool load_refused();

// True if every loaded mod and custom map is trusted, and at least one is.
// Call it each time a restricted function runs, just before it runs.
bool lua_unlocked();

struct approved_dll {
  std::filesystem::path path;
  // Keeps the file from being changed, so hold it until the DLL is loaded
  utils::folder_hash::locked_file file;
};

// Finds a DLL among the hashed files of the loaded, trusted content and checks
// that it is still the file that was hashed
std::optional<approved_dll> approve_dll(const std::filesystem::path &path,
                                        std::string &error);
} // namespace content_trust
