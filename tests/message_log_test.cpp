// Run from the repository root:
// clang-format off
// g++ -std=c++20 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/common tests/message_log_test.cpp -o /tmp/message_log_test && /tmp/message_log_test
// clang-format on

#undef NDEBUG
#include <utils/message_log.hpp>

#include <cassert>
#include <cstdio>
#include <iterator>

namespace {
namespace fs = std::filesystem;
using utils::message_log::clean;
using utils::message_log::writer;

std::string read(const fs::path &file) {
  std::ifstream stream(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), {}};
}

void test_clean() {
  assert(clean("Loading map\n") == "Loading map\n");
  assert(clean("^1Error: ^7a\tb\r\n") == "Error: a\tb\n");
  assert(clean("2^x ^") == "2^x ^");
  assert(clean("\x1B[2J\x07 \x7F!") == "[2J !");
  assert(clean(std::string_view("a\0b", 3)) == "ab");
  assert(clean("Zo\xC3\xAB") == "Zo\xC3\xAB");
  assert(clean("%s%n") == "%s%n");
  assert(clean("").empty());
}

void test_writer() {
  const fs::path root = fs::temp_directory_path() / "boiii_message_log_test";
  fs::remove_all(root);
  const fs::path file = root / "logs" / "a.log";
  const fs::path previous = root / "logs" / "a.old.log";

  {
    writer log(file, previous, 100);
    log.write("^2first\n");
    assert(read(file) == "first\n"); // Readable while the game still runs
    log.write("second\n");
    assert(read(file) == "first\nsecond\n");
    assert(!fs::exists(previous));
  }
  {
    // The next start keeps what the last one wrote, once
    writer log(file, previous, 100);
    log.write("third\n");
    assert(read(file) == "third\n");
    assert(read(previous) == "first\nsecond\n");
  }
  {
    // However much is printed, the size stays bounded and the end is kept
    writer log(file, previous, 100);
    for (int i = 0; i < 1000; ++i) {
      log.write("line " + std::to_string(i) + "\n");
      assert(fs::file_size(file) <= 100);
    }
    assert(fs::file_size(previous) <= 100);
    assert(read(file).ends_with("line 999\n"));

    log.write(std::string(5000, 'x') + "end");
    assert(fs::file_size(file) == 100);
    assert(read(file).ends_with("xend"));
  }

  // A file that can't be moved aside is added to, not erased
  fs::remove_all(root);
  fs::create_directories(previous / "in the way");
  std::ofstream(file) << "other copy\n";
  {
    writer log(file, previous, 100);
    log.write("mine\n");
    assert(read(file) == "other copy\nmine\n");
    log.write(std::string(90, 'y'));
    assert(read(file) == std::string(90, 'y'));
  }

  // Nowhere to write to
  fs::remove_all(root);
  std::ofstream(root) << "a file, not a folder";
  {
    writer log(file, previous, 100);
    log.write("lost\n");
    log.write(std::string(200, 'z'));
  }
  fs::remove_all(root);
}
} // namespace

int main() {
  test_clean();
  test_writer();
  std::puts("All message log tests passed");
}
