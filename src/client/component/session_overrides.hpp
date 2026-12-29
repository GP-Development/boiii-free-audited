#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// Launch options change some saved settings, such as -nointro and -safe, but
// only for the running game. This remembers what the player had saved, so that
// goes back into the config instead of the launch option's value. Otherwise a
// launch option could turn a setting on and never off again.
namespace dvars {
class session_overrides {
public:
  // The first call wins: a second one would take the value set by the first
  // launch option for the player's
  void remember(const uint32_t name, std::string saved, const int32_t value) {
    const std::lock_guard<std::mutex> _{mutex_};
    const auto [entry, added] =
        entries_.try_emplace(name, std::move(saved), value);
    if (!added) {
      entry->second.second = value;
    }
  }

  // Somebody set it in the game. A different value is the player's new choice,
  // which has to be saved. The same value is not: the menus set what they show.
  void handle_change(const uint32_t name, const int32_t value) {
    const std::lock_guard<std::mutex> _{mutex_};
    const auto entry = entries_.find(name);
    if (entry != entries_.end() && entry->second.second != value) {
      entries_.erase(entry);
    }
  }

  // What to write to the config instead of the current value
  std::optional<std::string> get_saved(const uint32_t name) const {
    const std::lock_guard<std::mutex> _{mutex_};
    const auto entry = entries_.find(name);
    return entry == entries_.end() ? std::nullopt
                                   : std::optional{entry->second.first};
  }

  bool contains(const uint32_t name) const {
    return get_saved(name).has_value();
  }

  // Forgets every override and returns the saved values
  std::vector<std::pair<uint32_t, std::string>> take_all() {
    const std::lock_guard<std::mutex> _{mutex_};
    std::vector<std::pair<uint32_t, std::string>> result;
    for (auto &[name, entry] : entries_) {
      result.emplace_back(name, std::move(entry.first));
    }
    entries_.clear();
    return result;
  }

private:
  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, std::pair<std::string, int32_t>> entries_;
};
} // namespace dvars
