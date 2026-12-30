#pragma once

#include <optional>
#include <string>
#include <string_view>

// The list of game files whose hash was remembered the first time they were
// used. One per line: <SHA-256 in lowercase hex> <file name>. Kept free of
// Windows headers so that tests/known_file_test.cpp can cover it
namespace utils::known_file {
inline bool is_hash(const std::string_view text) {
  return text.size() == 64 &&
         text.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

struct lookup {
  // False if any line is damaged. Then nothing in the list can be relied on
  bool valid = true;
  std::optional<std::string> hash;
};

inline lookup find(std::string_view list, const std::string_view name) {
  lookup result;
  while (!list.empty()) {
    const size_t end = list.find('\n');
    std::string_view line = list.substr(0, end);
    list.remove_prefix(end == std::string_view::npos ? list.size() : end + 1);
    if (line.ends_with('\r')) {
      line.remove_suffix(1);
    }
    if (line.empty()) {
      continue;
    }
    if (line.size() < 66 || line[64] != ' ' || !is_hash(line.substr(0, 64))) {
      return {.valid = false, .hash = {}};
    }
    if (line.substr(65) == name) {
      if (result.hash) {
        return {.valid = false, .hash = {}};
      }
      result.hash = std::string(line.substr(0, 64));
    }
  }
  return result;
}
} // namespace utils::known_file
