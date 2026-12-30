#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include <utils/content_id.hpp>

// Checks on file paths that come from scripts, mods or other PCs. They only
// look at the text and never at the disk, because on Windows even checking
// whether \\server\share exists sends your login data to that server. Kept free
// of Windows and game headers so that tests/safe_path_test.cpp can cover it
namespace utils::safe_path {
namespace detail {
template <typename Char> constexpr bool is_slash(const Char c) {
  return c == Char('/') || c == Char('\\');
}

template <typename Char> constexpr bool is_letter(const Char c) {
  return (c >= Char('a') && c <= Char('z')) ||
         (c >= Char('A') && c <= Char('Z'));
}

// Not allowed in a Windows file name, or with a special meaning. The colon
// after a drive letter is handled by the caller
template <typename Char> constexpr bool is_forbidden(const Char c) {
  return (c >= Char(0) && c < Char(0x20)) || c == Char(0x7F) ||
         c == Char(':') || c == Char('?') || c == Char('*') || c == Char('<') ||
         c == Char('>') || c == Char('|') || c == Char('"');
}

template <typename Char>
bool is_device(const std::basic_string_view<Char> part) {
  // A device name is short and plain ASCII, so other characters can't matter
  std::string name;
  for (const Char c : part) {
    name.push_back(c >= Char(0x20) && c < Char(0x7F) ? static_cast<char>(c)
                                                     : '?');
  }
  if (content_id::is_device_name(name)) {
    return true;
  }
  std::ranges::transform(name, name.begin(), [](const char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return name.starts_with("conin$") || name.starts_with("conout$");
}

// Calls check(part) for each part between slashes, until one returns false
template <typename Char, typename F>
bool every_part(std::basic_string_view<Char> path, F &&check) {
  while (!path.empty()) {
    const auto end = std::ranges::find_if(path, is_slash<Char>);
    const size_t length = static_cast<size_t>(end - path.begin());
    if (length && !check(path.substr(0, length))) {
      return false;
    }
    path.remove_prefix(std::min(length + 1, path.size()));
  }
  return true;
}
} // namespace detail

// Whether the path can only mean something on a drive of this PC. Refuses
// network paths however the slashes are mixed, the \\?\, \\.\ and \??\ forms,
// devices such as NUL, and hidden streams such as "a.txt:b"
template <typename Char> bool is_local(std::basic_string_view<Char> path) {
  using namespace detail;
  if (path.empty()) {
    return false;
  }
  if (path.size() >= 2 && is_letter(path[0]) && path[1] == Char(':')) {
    path.remove_prefix(2);
  }
  // Also after a drive letter: "C:\\server" has no use, so take no chances
  if (path.size() >= 2 && is_slash(path[0]) && is_slash(path[1])) {
    return false;
  }
  return std::ranges::none_of(path, is_forbidden<Char>) &&
         every_part(path, [](const std::basic_string_view<Char> part) {
           return !is_device(part);
         });
}

// Whether the path stays inside the folder it is added to: no drive, no leading
// slash, no "..", and no part that Windows would shorten to another name
template <typename Char> bool is_inside(std::basic_string_view<Char> path) {
  using namespace detail;
  return is_local(path) && !is_slash(path.front()) &&
         std::ranges::find(path, Char(':')) == path.end() &&
         every_part(path, [](const std::basic_string_view<Char> part) {
           return part.back() != Char('.') && part.back() != Char(' ');
         });
}

inline bool is_inside(const std::string &path) {
  return is_inside(std::string_view(path));
}

inline bool is_local(const std::string &path) {
  return is_local(std::string_view(path));
}
inline bool is_local(const std::wstring &path) {
  return is_local(std::wstring_view(path));
}
} // namespace utils::safe_path
