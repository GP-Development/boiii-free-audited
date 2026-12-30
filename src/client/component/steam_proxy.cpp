#include <std_include.hpp>

#include <utils/concurrency.hpp>

#include <steam/steam.hpp>

#include "steam_proxy.hpp"

namespace steam_proxy {
namespace {
utils::concurrency::container<subscribed_item_map> subscribed_items;

std::vector<std::filesystem::path> get_bo3_workshop_content_paths() {
  std::vector<std::filesystem::path> result;
  std::error_code ec;

  const std::filesystem::path game_path = game::get_game_path();
  const std::filesystem::path game_workshop_path =
      game_path.parent_path().parent_path() / "workshop" / "content" /
      game::APP_ID_STR;
  if (std::filesystem::exists(game_workshop_path, ec)) {
    result.push_back(game_workshop_path);
  }

  const std::filesystem::path steam_path =
      steam::SteamAPI_GetSteamInstallPath();
  if (!steam_path.empty()) {
    const std::filesystem::path steam_workshop_path =
        steam_path / "steamapps" / "workshop" / "content" / game::APP_ID_STR;
    if (std::filesystem::exists(steam_workshop_path, ec) &&
        std::find(result.begin(), result.end(), steam_workshop_path) ==
            result.end()) {
      result.push_back(steam_workshop_path);
    }
  }

  return result;
}

void merge_local_workshop_content(subscribed_item_map &map) {
  std::error_code ec;

  for (const std::filesystem::path &workshop_root :
       get_bo3_workshop_content_paths()) {
    for (const std::filesystem::directory_entry &entry :
         std::filesystem::directory_iterator(workshop_root, ec)) {
      if (ec || !entry.is_directory(ec)) {
        continue;
      }

      const std::string folder_name = entry.path().filename().string();
      if (folder_name.empty() ||
          !std::all_of(
              folder_name.begin(), folder_name.end(),
              [](const unsigned char c) { return std::isdigit(c) != 0; })) {
        continue;
      }

      const unsigned long long workshop_id =
          std::strtoull(folder_name.c_str(), nullptr, 10);
      subscribed_item &item = map[workshop_id];
      item.available = true;
      item.path = entry.path().string();
      item.state |= 0x5;
    }
  }
}

} // namespace

void update_subscribed_items() {
  subscribed_item_map map{};
  try {
    merge_local_workshop_content(map);
  } catch (const std::exception &e) {
    printf("Could not list all Steam Workshop items: %s\n", e.what());
  }
  subscribed_items.access(
      [&](subscribed_item_map &items) { items = std::move(map); });
}

void access_subscribed_items(
    const std::function<void(const subscribed_item_map &)> &callback) {
  subscribed_items.access(callback);
}
} // namespace steam_proxy
