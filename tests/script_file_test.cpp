// Run from the repository root:
// clang-format off
// clang++ -std=c++20 -Wall -Wextra -Isrc/common tests/script_file_test.cpp -o /tmp/script_file_test && /tmp/script_file_test
// clang-format on

#undef NDEBUG
#include <utils/script_file.hpp>

#include <cassert>
#include <cstdio>

int main() {
  using namespace utils::script_file;

  for (const auto *path : {"a.txt", "logs/state.json", "logs\\A.TXT", "a.b.csv",
                           "x/a.exe.log", ".hidden/a.ini"}) {
    assert(refuse_write(path, 10, 0).empty());
  }
  for (const auto *path : {"",          "a",           "a.exe",
                           "a.txt.exe", "a.bat",       "a.cmd",
                           "a.ps1",     "a.lnk",       "a.lua",
                           "a.dll",     "a.url",       "a.cfg",
                           "a.txt.",    "a.txt ",      "a.exe .txt/",
                           "a.txt/b",   "a.exe:x.txt", "a.txt:b.exe",
                           "../a.txt",  "C:\\a.txt",   "\\\\h\\s\\a.txt",
                           "nul.txt",   "a.",          "a.txt/"}) {
    assert(!refuse_write(path, 10, 0).empty());
  }

  assert(refuse_write("a.txt", MAX_WRITE_SIZE, 0).empty());
  assert(!refuse_write("a.txt", MAX_WRITE_SIZE + 1, 0).empty());
  assert(!refuse_write("a.txt", UINT64_MAX, 0).empty());
  assert(refuse_write("a.txt", 1, MAX_TOTAL_SIZE - 1).empty());
  assert(!refuse_write("a.txt", 1, MAX_TOTAL_SIZE).empty());

  std::puts("script_file: all checks passed");
}
