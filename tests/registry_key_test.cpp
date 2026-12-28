// See registry_key_test.sh. Writes to the registry, so run it only through that

#include <windows.h>

#include <utils/nt.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
void check(const bool condition, const char *what) {
  if (!condition) {
    std::printf("FAILED: %s\n", what);
    std::exit(1);
  }
}

// Every key below this one, as paths
void list(const HKEY key, const std::string &path,
          std::vector<std::string> &found) {
  char name[256];
  DWORD length = sizeof(name);
  for (DWORD i = 0; RegEnumKeyExA(key, i, name, &length, nullptr, nullptr,
                                  nullptr, nullptr) == ERROR_SUCCESS;
       ++i, length = sizeof(name)) {
    found.push_back(path + name);
    HKEY child{};
    if (RegOpenKeyExA(key, name, 0, KEY_READ, &child) == ERROR_SUCCESS) {
      list(child, path + name + "\\", found);
      RegCloseKey(child);
    }
  }
}

std::vector<std::string> keys_below(const char *path) {
  std::vector<std::string> found;
  HKEY key{};
  if (RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ, &key) ==
      ERROR_SUCCESS) {
    list(key, "", found);
    RegCloseKey(key);
  }
  return found;
}
} // namespace

int main() {
  const std::vector<std::string> expected{"One", "One\\Two", "One\\Two\\Three"};
  // The first call creates the keys, the second finds them
  for (DWORD round = 1; round <= 2; ++round) {
    {
      const utils::nt::registry_key key =
          utils::nt::open_or_create_registry_key(
              HKEY_CURRENT_USER, R"(Software\BoiiiTest\One\Two\Three)");
      check(key, "the key opens");
      check(RegSetValueExA(key, "round", 0, REG_DWORD,
                           reinterpret_cast<const BYTE *>(&round),
                           sizeof(round)) == ERROR_SUCCESS,
            "a value can be saved");
    }

    check(keys_below(R"(Software\BoiiiTest)") == expected,
          "only the keys in the path exist");
    DWORD value = 0;
    DWORD size = sizeof(value);
    check(RegGetValueA(HKEY_CURRENT_USER, R"(Software\BoiiiTest\One\Two\Three)",
                       "round", RRF_RT_REG_DWORD, nullptr, &value,
                       &size) == ERROR_SUCCESS &&
              value == round,
          "the value is in the last key of the path");
  }

  // The path itself can be a part of a longer text
  const std::string_view text = R"(Software\BoiiiTest\One\Two\Three\Four)";
  check(utils::nt::open_or_create_registry_key(
            HKEY_CURRENT_USER, text.substr(0, text.rfind('\\'))),
        "a part of a text opens");
  check(keys_below(R"(Software\BoiiiTest)") == expected,
        "nothing after the end of the path is used");
  std::puts("passed");
}
