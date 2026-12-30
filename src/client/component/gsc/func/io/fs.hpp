#pragma once

#include <filesystem>

#include <component/path.hpp>
#include <utils/safe_path.hpp>

namespace gsc {
namespace func {
namespace io {
namespace fs {
const std::filesystem::path &scriptdata_path();

inline std::filesystem::path resolve_path(const std::filesystem::path &path) {
  return std::filesystem::absolute(scriptdata_path() / path).lexically_normal();
}

inline bool is_safe_path(const std::string &path) {
  // An empty path is the folder itself. Streams and devices are refused too
  return (path.empty() || utils::safe_path::is_local(path)) &&
         path::has_parent(resolve_path(path), scriptdata_path());
}

// Writes a script's data, or prints why it isn't allowed. The only way for a
// script to write a file
bool write_script_file(const std::string &path, const std::string &data,
                       bool append);

inline std::filesystem::path
relative_path(const std::filesystem::path &full_path) {
  return std::filesystem::relative(full_path, scriptdata_path());
}
} // namespace fs
} // namespace io
} // namespace func
} // namespace gsc
