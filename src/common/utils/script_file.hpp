#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include <utils/safe_path.hpp>

// What GSC scripts may write. Kept free of Windows and game headers so that
// tests/script_file_test.cpp can cover it
namespace utils::script_file {
// Plain data that Windows opens in a viewer or not at all, never runs
inline constexpr std::array<std::string_view, 8> EXTENSIONS{
    "csv", "dat", "ini", "json", "log", "tsv", "txt", "xml"};
inline constexpr uint64_t MAX_WRITE_SIZE = 16ull * 1024 * 1024;
// Together, until the game is restarted
inline constexpr uint64_t MAX_TOTAL_SIZE = 512ull * 1024 * 1024;

inline bool has_data_extension(const std::string_view path) {
  const size_t dot = path.find_last_of("./\\");
  if (dot == std::string_view::npos || path[dot] != '.') {
    return false;
  }
  std::string extension(path.substr(dot + 1));
  std::ranges::transform(extension, extension.begin(), [](const char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return std::ranges::find(EXTENSIONS, extension) != EXTENSIONS.end();
}

// Empty if the write is allowed, or else why not
inline std::string_view refuse_write(const std::string_view path,
                                     const uint64_t size,
                                     const uint64_t written_before) {
  if (!safe_path::is_inside(path)) {
    return "the path must stay inside the scriptdata folder";
  }
  if (!has_data_extension(path)) {
    return "only .csv, .dat, .ini, .json, .log, .tsv, .txt and .xml files can "
           "be written";
  }
  if (size > MAX_WRITE_SIZE) {
    return "more than 16 MB at once";
  }
  if (written_before > MAX_TOTAL_SIZE - size) {
    return "scripts have written 512 MB since the game started";
  }
  return {};
}
} // namespace utils::script_file
