#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

// Deliberately free of Windows and game headers so tests/message_log_test.cpp
// can compile it on any host.
namespace utils::message_log {
// Servers, maps and other players choose part of these messages, so control
// codes are dropped: they could change how a terminal shows the file. The
// game's ^1 style colour codes only get in the way of reading it.
[[nodiscard]] inline std::string clean(const std::string_view text) {
  std::string result;
  result.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '^' && i + 1 < text.size() && text[i + 1] >= '0' &&
        text[i + 1] <= '9') {
      ++i;
      continue;
    }
    const auto byte = static_cast<std::uint8_t>(c);
    if (c == '\n' || c == '\t' || (byte >= 0x20 && byte != 0x7F)) {
      result += c;
    }
  }
  return result;
}

// Writes to `file`, and keeps what was in it before as `previous`. A server can
// make the game print without end, so a full file is moved aside as well: the
// two together never take much more than twice `max_size`, and always hold the
// newest messages. Errors are ignored, since the game can run without a log.
class writer {
public:
  writer(std::filesystem::path file, std::filesystem::path previous,
         const std::uintmax_t max_size)
      : file_(std::move(file)), previous_(std::move(previous)),
        max_size_(max_size) {
    std::error_code error;
    std::filesystem::create_directories(file_.parent_path(), error);
    // Fails if a second copy of the game has the file open. Both then add to it
    // instead of one erasing what the other wrote.
    std::filesystem::rename(file_, previous_, error);
    stream_.open(file_, std::ios::binary | std::ios::app);
    size_ = std::filesystem::file_size(file_, error);
    if (error) {
      size_ = 0;
    }
  }

  void write(const std::string_view messages) {
    std::string text = clean(messages);
    if (text.size() > max_size_) {
      text.erase(0, text.size() - static_cast<std::size_t>(max_size_));
    }
    if (size_ + text.size() > max_size_) {
      start_over();
    }
    stream_.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream_.flush();
    size_ += text.size();
  }

private:
  void start_over() {
    stream_.close();
    std::error_code error;
    std::filesystem::rename(file_, previous_, error);
    stream_.clear();
    stream_.open(file_, std::ios::binary | std::ios::trunc);
    size_ = 0;
  }

  std::filesystem::path file_;
  std::filesystem::path previous_;
  std::uintmax_t max_size_;
  std::uintmax_t size_{};
  std::ofstream stream_;
};
} // namespace utils::message_log
