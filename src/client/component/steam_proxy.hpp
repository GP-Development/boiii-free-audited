#pragma once

// Stands in for the Steam client. The game never loads Steam's DLLs or talks to
// the Steam client, which has its own internet connection. It only finds the
// Workshop items that Steam has already downloaded, by looking at the folders
namespace steam_proxy {
struct subscribed_item {
  bool available;
  std::string path;
  uint32_t state;
  uint32_t time_stamp;
  uint64_t size_on_disk;
};

using subscribed_item_map = std::unordered_map<uint64_t, subscribed_item>;

void update_subscribed_items();
void access_subscribed_items(
    const std::function<void(const subscribed_item_map &)> &callback);
} // namespace steam_proxy
