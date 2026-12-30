// Run from the repository root, with the argparse submodule checked out. The
// second command tests boiii-client.exe's list of removed options:
// clang-format off
// g++ -std=c++20 -g -DNDEBUG -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/client -Isrc/common -isystem deps/argparse/include tests/flags_test.cpp src/common/utils/flags.cpp -o /tmp/flags_test && /tmp/flags_test
// g++ -DBOIII_GUEST -std=c++20 -g -DNDEBUG -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/client -Isrc/common -isystem deps/argparse/include tests/flags_test.cpp src/common/utils/flags.cpp -o /tmp/flags_guest_test && /tmp/flags_guest_test
// clang-format on

#undef NDEBUG
#include <edition.hpp>
#include <utils/flags.hpp>

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

int main() {
  using utils::flags::has_flag;

  // Parsing works once per process, so this is one long command line. Repeated
  // options are an error in boiii.exe, so each is typed once here.
  std::vector<std::string> arguments{
      edition::EXE_NAME.data(), "-cheats", "--console", "-noconsole",
      "-fulllogs", "--nologs", "-headless", "-dedicated",
      // Neither edition removes these
      "+set", "sv_cheats", "1", "+exec", "console", "-nointro", "--safe",
      "-unknown", "-script-debug", "-xpbar", "-allow-no-steam"};
  if (edition::IS_GUEST) {
    // Other spellings, and repeated ones
    arguments.insert(arguments.end(),
                     {"-c", "-enable-cheats", "--enable-cheats", "-cheats=1",
                      "-console", "-console"});
  }
  std::vector<char *> argv;
  for (std::string &argument : arguments) {
    argv.push_back(argument.data());
  }
  assert(utils::flags::parse_flags(static_cast<int>(argv.size()), argv.data(),
                                   edition::REMOVED_OPTIONS) == 0);

  assert(has_flag("nointro"));
  assert(has_flag("safe"));
  assert(has_flag("script-debug"));
  assert(has_flag("xpbar"));
  assert(has_flag("allow-no-steam"));
  assert(!has_flag("nosteam"));
  const std::string help =
      utils::flags::program.help().str() + utils::flags::program.usage();
  assert(help.find("-nointro") != std::string::npos);
  for (const char *name : {"cheats", "enable-cheats", "console", "noconsole",
                           "fulllogs", "nologs", "headless", "dedicated"}) {
    const bool typed =
        std::string_view(name) != "enable-cheats" || has_flag("cheats");
    assert(has_flag(name) == (!edition::IS_GUEST && typed));
    const std::string option = std::string{"--"} + name;
    assert((help.find(option) != std::string::npos) == !edition::IS_GUEST);
  }
  assert(!has_flag("extract-assets"));
  assert(!has_flag("output"));

  std::printf("All flag tests passed (%s)\n", edition::EXE_NAME.data());
}
