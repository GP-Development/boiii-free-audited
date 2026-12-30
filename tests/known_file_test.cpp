// Run from the repository root:
// clang-format off
// clang++ -std=c++20 -Wall -Wextra -Isrc/common tests/known_file_test.cpp -o /tmp/known_file_test && /tmp/known_file_test
// clang-format on

#undef NDEBUG
#include <utils/known_file.hpp>

#include <cassert>
#include <cstdio>

int main() {
  using utils::known_file::find;
  const std::string a(64, 'a');
  const std::string b(64, '0');

  assert(find("", "x.exe").valid && !find("", "x.exe").hash);
  const std::string list = a + " x.exe\n" + b + " my game.exe\r\n";
  assert(find(list, "x.exe").hash == a);
  assert(find(list, "my game.exe").hash == b);
  assert(find(list, "y.exe").valid && !find(list, "y.exe").hash);
  assert(find(a + " x.exe", "x.exe").hash == a);

  for (const std::string &damaged :
       {std::string("junk\n"), a + "\n", a + " \n", a + "x.exe\n",
        std::string(64, 'A') + " x.exe\n", std::string(63, 'a') + " x.exe\n",
        a + " x.exe\n" + b + " x.exe\n", a + " x.exe\njunk"}) {
    assert(!find(damaged, "x.exe").valid && !find(damaged, "x.exe").hash);
  }
  std::puts("known_file: all checks passed");
}
