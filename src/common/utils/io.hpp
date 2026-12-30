#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace utils::io {
bool remove_file(const std::filesystem::path &file);
bool remove_directory(const std::filesystem::path &directory,
                      bool recursive = false);
bool file_exists(const std::filesystem::path &file);

bool write_file_bytes(const std::filesystem::path &file, const uint8_t *data,
                      size_t size, bool append = false);

inline bool write_file_bytes(const std::filesystem::path &file,
                             const std::span<const uint8_t> data,
                             const bool append = false) {
  return write_file_bytes(file, data.data(), data.size(), append);
}

inline bool write_file(const std::filesystem::path &file,
                       const std::vector<uint8_t> &data, bool append = false) {
  return write_file_bytes(file, data.data(), data.size(), append);
}
inline bool write_file(const std::filesystem::path &file,
                       const std::string &data, bool append = false) {
  return write_file_bytes(file, reinterpret_cast<const uint8_t *>(data.data()),
                          data.size(), append);
}
// Writes a temporary file next to it and renames that when it is complete, so
// that stopping halfway can't leave a broken file. False if anything failed.
bool replace_file(const std::filesystem::path &file, const std::string &data);
bool read_file(const std::filesystem::path &file, std::string *data);
std::string read_file(const std::filesystem::path &file);
// For files that come with a mod or map. Empty if it is missing or over 1 MB,
// so that a huge one can't fill the memory or overflow a parser's counters
std::string read_small_file(const std::filesystem::path &file);
size_t file_size(const std::filesystem::path &file);
bool create_directory(const std::filesystem::path &directory);
bool directory_exists(const std::filesystem::path &directory);
bool directory_is_empty(const std::filesystem::path &directory);
void copy_folder(const std::filesystem::path &src,
                 const std::filesystem::path &target);

std::vector<std::filesystem::path>
list_files(const std::filesystem::path &directory, bool recursive = false,
           bool includeDirectories = true);
} // namespace utils::io
