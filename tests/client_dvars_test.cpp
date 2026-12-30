// Run from the repository root:
// clang-format off
// clang++ -std=c++20 -Wall -Wextra -Isrc/client tests/client_dvars_test.cpp -o /tmp/client_dvars_test && /tmp/client_dvars_test
// clang-format on

#undef NDEBUG
#include <component/gsc/func/client_dvars.hpp>

#include <cassert>
#include <cstdio>

int main() {
  using gsc::func::client_dvars::is_allowed;

  assert(is_allowed("cg_fov", "120"));
  assert(is_allowed("CG_Fov", "65.5"));
  assert(is_allowed("cg_gun_x", "-1.5"));
  assert(is_allowed("cg_thirdPerson", "1"));

  for (const auto *name :
       {"", "cg_fov ", "cg_fov2", "fs_game", "name", "password", "net_password",
        "net_ip", "sv_cheats", "com_maxfps", "cl_connected_to_dedi"}) {
    assert(!is_allowed(name, "1"));
  }
  for (const auto *value : {"", "abc", "1;quit", "1 2", "%s", "\"1\"",
                            "\\\\host\\share", "11111111111111111"}) {
    assert(!is_allowed("cg_fov", value));
  }

  std::puts("client_dvars: all checks passed");
}
