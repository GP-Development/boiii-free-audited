// Run from the repository root:
// clang-format off
// clang++ -std=c++20 -Wall -Wextra -Isrc/common tests/safe_path_test.cpp -o /tmp/safe_path_test && /tmp/safe_path_test
// clang-format on

#include <utils/safe_path.hpp>

#include <cstdio>
#include <cstdlib>

namespace {
using namespace utils::safe_path;

void check(const bool condition, const std::string_view &what) {
  if (!condition) {
    std::fprintf(stderr, "FAILED: %.*s\n", static_cast<int>(what.size()),
                 what.data());
    std::exit(1);
  }
}

// The game uses both kinds of text, and both must give the same answer
bool local(const std::string &path) {
  const bool result = is_local(path);
  check(is_local(std::wstring(path.begin(), path.end())) == result, path);
  return result;
}
} // namespace

int main() {
  for (const std::string path :
       {"C:\\Games\\BO3\\boiii\\ui_scripts\\a.lua", "c:/games/a.lua",
        "boiii/ui_scripts", "a.lua", "..\\a.lua", "\\games\\a.lua", "/a",
        "C:", "C:\\", "D:a.lua", "a//b", "a\\\\b", "My Mod v1.2\\a.lua",
        "console\\nullify.lua"}) {
    check(local(path), path);
  }

  for (const std::string path : {"",
                                 "\\\\host\\share",
                                 "//host/share",
                                 "\\/host\\share",
                                 "/\\host\\share",
                                 "\\\\?\\UNC\\host\\share",
                                 "\\\\.\\pipe\\x",
                                 "//?/UNC/host/share",
                                 "//./UNC/host/share",
                                 "\\\?\?\\UNC\\host\\share",
                                 "/\?\?/UNC/host/share",
                                 "\\\\?\\C:\\a.lua",
                                 "C:\\\\host\\share",
                                 "C://host/share",
                                 "CC:\\a",
                                 "1:\\a",
                                 "a.txt:stream",
                                 "C:\\a.txt:stream",
                                 "C:C:\\a",
                                 "nul",
                                 "C:\\x\\NUL",
                                 "a/con.lua",
                                 "CONIN$",
                                 "a\\conout$",
                                 "file://host/share",
                                 "a\nb",
                                 "a*",
                                 "a|b",
                                 "a\"b",
                                 "a<b"}) {
    check(!local(path), path);
  }
  check(!local(std::string("a\0b", 3)), "embedded NUL");
  check(is_local(std::wstring(L"C:\\caf\u00E9\\\u4E2D.lua")), "other scripts");
  check(is_local(std::string("C:\\caf\xC3\xA9\\a.lua")), "UTF-8");

  for (const std::string path : {"a", "a.txt", "a/b\\c.txt", "a//b", "..a",
                                 "~-gname.png", "a b/c", ".hidden"}) {
    check(is_inside(path), path);
  }
  for (const std::string path :
       {"",      "/a",       "\\a",      "C:a",   "C:\\a", "..",
        "../a",  "a/../b",   "a\\..\\b", ".",     "a/.",   "a.",
        "a ",    "a./b",     "a /b",     "a:b",   "nul",   "a/com1.txt",
        "//h/s", "\\\\h\\s", "a\nb",     "..\\a", "...",   ".. /a"}) {
    check(!is_inside(path), path);
  }

  std::puts("safe_path: all checks passed");
}
