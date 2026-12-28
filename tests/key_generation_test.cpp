// See key_generation_test.sh

#include <windows.h>

#include <utils/cryptography.hpp>

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string_view>

namespace {
namespace ecc = utils::cryptography::ecc;
using namespace std::string_view_literals;

void check(const bool condition, const char *what) {
  if (!condition) {
    std::printf("FAILED: %s\n", what);
    std::exit(1);
  }
}

void test_new_keys_work_and_differ() {
  std::set<uint64_t> hashes;
  for (int i = 0; i < 20; ++i) {
    const ecc::key key = ecc::generate_key(512);
    check(key.is_valid(), "a new key is valid");
    check(hashes.insert(key.get_hash()).second, "every new key is different");
  }

  const ecc::key key = ecc::generate_key(512);
  const std::string signature = ecc::sign_message(key, "challenge");
  check(ecc::verify_message(key, "challenge"sv, std::string_view(signature)),
        "a signature by the key is accepted");
  check(!ecc::verify_message(ecc::generate_key(512), "challenge"sv,
                             std::string_view(signature)),
        "a signature by another key is refused");

  // What happens when it is saved and loaded again
  ecc::key loaded;
  loaded.deserialize(key.serialize());
  check(loaded.is_valid() && loaded.get_hash() == key.get_hash(),
        "a saved key keeps its player ID");
}
} // namespace

int main(const int argc, char **argv) {
  if (argc > 1 && argv[1] == "generation-fails"sv) {
    check(!ecc::generate_key(512).is_valid(),
          "a key that could not be made is not valid");
  } else {
    test_new_keys_work_and_differ();
  }
  std::puts("passed");
}
