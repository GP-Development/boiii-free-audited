// Run from the repository root:
// clang-format off
// g++ -std=c++20 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/client tests/session_overrides_test.cpp -o /tmp/session_overrides_test && /tmp/session_overrides_test
// clang-format on

#undef NDEBUG
#include <component/session_overrides.hpp>

#include <cassert>
#include <cstdio>

int main() {
  constexpr uint32_t INTRO = 1;
  constexpr uint32_t FULLSCREEN = 2;
  dvars::session_overrides overrides;

  // Without a launch option the current value is saved
  assert(!overrides.contains(INTRO));
  assert(!overrides.get_saved(INTRO));
  overrides.handle_change(INTRO, 1);
  assert(!overrides.contains(INTRO));

  // Off, started once with the option: off is what stays saved
  overrides.remember(INTRO, "0", 1);
  assert(overrides.get_saved(INTRO) == "0");
  // The menu sets what it already shows
  overrides.handle_change(INTRO, 1);
  assert(overrides.get_saved(INTRO) == "0");

  // The player turns it off in the game: from here on their choice is saved
  overrides.handle_change(INTRO, 0);
  assert(!overrides.contains(INTRO));

  // -borderless and -safe together: the player's value, not that of -borderless
  overrides.remember(FULLSCREEN, "1", 2);
  overrides.remember(FULLSCREEN, "2", 0);
  assert(overrides.get_saved(FULLSCREEN) == "1");
  overrides.handle_change(FULLSCREEN, 0);
  assert(overrides.contains(FULLSCREEN));
  overrides.handle_change(FULLSCREEN, 2);
  assert(!overrides.contains(FULLSCREEN));

  // Applied early, taken back when the config is read, then applied again
  overrides.remember(INTRO, "0", 1);
  const auto saved = overrides.take_all();
  assert(saved.size() == 1);
  assert(saved[0].first == INTRO && saved[0].second == "0");
  assert(!overrides.contains(INTRO));
  overrides.remember(INTRO, "1", 1);
  assert(overrides.get_saved(INTRO) == "1");

  std::printf("All session override tests passed\n");
}
