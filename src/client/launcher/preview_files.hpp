#pragma once

// What the game, which saves previews, and the launcher, which shows them, must
// agree on. No Windows calls, so that tests/launcher_model_test.cpp can run it
// on any platform.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <utils/content_id.hpp>

namespace launcher {
inline std::string to_utf8(const std::filesystem::path &path) {
  const std::u8string text = path.u8string();
  return {text.begin(), text.end()};
}

// Steam's name for the folder with this game's items
constexpr std::string_view STEAM_ITEMS_FOLDER = "311210";

constexpr std::string_view STEAM_PREVIEWS_FOLDER = "previews_steam";

// Where the saved preview of a map or mod is
struct preview_file {
  // Inside the cache folder. Always one of the constants in the code.
  std::string_view folder;
  // Without ".png"
  std::string name;

  bool operator==(const preview_file &) const = default;
};

// Decided only by where the item is installed. An author can write any ID in
// workshop.json, another item's too, so that never chooses the file. Steam
// names its folders after the item's number, and each place has a cache folder
// of its own, so no two items share a file. Nothing if the name isn't safe in a
// path.
inline std::optional<preview_file>
find_preview_file(const std::filesystem::path &item) {
  std::string name = to_utf8(item.filename());
  if (!utils::content_id::is_valid(name)) {
    return std::nullopt;
  }
  const std::string parent = to_utf8(item.parent_path().filename());
  if (parent == STEAM_ITEMS_FOLDER) {
    const bool is_number = std::ranges::all_of(
        name, [](const char c) { return c >= '0' && c <= '9'; });
    return is_number ? std::optional(
                           preview_file{STEAM_PREVIEWS_FOLDER, std::move(name)})
                     : std::nullopt;
  }
  if (parent == "usermaps") {
    return preview_file{"previews_usermaps", std::move(name)};
  }
  if (parent == "mods") {
    return preview_file{"previews_mods", std::move(name)};
  }
  return std::nullopt;
}

struct preview_item {
  preview_file file;
  // From the item's own workshop.json, so it can be another item's
  std::string claimed_id;
};

// Which preview the game's menus get for an ID, since an ID is all they have.
// Steam's folder numbers come first, then other folder names. A claimed ID only
// counts if no folder has that name, so it can't take over another item's.
inline std::unordered_map<std::string, preview_file>
assign_preview_ids(const std::vector<preview_item> &items) {
  std::unordered_map<std::string, preview_file> result;
  for (const bool from_steam : {true, false}) {
    for (const preview_item &item : items) {
      if ((item.file.folder == STEAM_PREVIEWS_FOLDER) == from_steam) {
        result.try_emplace(item.file.name, item.file);
      }
    }
  }
  for (const preview_item &item : items) {
    if (utils::content_id::is_valid(item.claimed_id)) {
      result.try_emplace(item.claimed_id, item.file);
    }
  }
  return result;
}

struct image_size {
  uint32_t width{};
  uint32_t height{};

  bool operator==(const image_size &) const = default;
};

// The game writes previews at most 640 wide and keeps their shape. Twice as
// high as wide is more than any real one needs. An image of that size takes
// 3.1 MiB without any compression.
constexpr uint32_t MAX_PREVIEW_WIDTH = 640;
constexpr uint32_t MAX_PREVIEW_HEIGHT = 1280;
constexpr uint64_t MAX_PREVIEW_FILE_SIZE = 4 * 1024 * 1024;

constexpr bool is_preview_file_size_allowed(const uint64_t size) {
  return size > 0 && size <= MAX_PREVIEW_FILE_SIZE;
}

constexpr bool is_preview_size_allowed(const uint32_t width,
                                       const uint32_t height) {
  return width > 0 && width <= MAX_PREVIEW_WIDTH && height > 0 &&
         height <= MAX_PREVIEW_HEIGHT;
}

// The largest allowed size with the image's shape, but never larger than the
// image. Its width and height must be at least 1.
constexpr image_size fit_preview(image_size image) {
  const auto scale = [](const uint32_t length, const uint32_t from,
                        const uint32_t to) {
    return static_cast<uint32_t>(
        std::max(uint64_t{1}, uint64_t{length} * to / from));
  };
  if (image.width > MAX_PREVIEW_WIDTH) {
    image.height = scale(image.height, image.width, MAX_PREVIEW_WIDTH);
    image.width = MAX_PREVIEW_WIDTH;
  }
  if (image.height > MAX_PREVIEW_HEIGHT) {
    image.width = scale(image.width, image.height, MAX_PREVIEW_HEIGHT);
    image.height = MAX_PREVIEW_HEIGHT;
  }
  return image;
}

constexpr uint32_t png_number(const std::string_view bytes) {
  uint32_t result = 0;
  for (const char byte : bytes.substr(0, 4)) {
    result = (result << 8) | static_cast<uint8_t>(byte);
  }
  return result;
}

constexpr uint32_t png_checksum(const std::string_view data) {
  constexpr auto TABLE = [] {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < table.size(); ++i) {
      uint32_t value = i;
      for (int32_t bit = 0; bit < 8; ++bit) {
        value = (value >> 1) ^ ((value & 1) != 0 ? 0xEDB88320 : 0);
      }
      table[i] = value;
    }
    return table;
  }();
  uint32_t result = 0xFFFFFFFF;
  for (const char byte : data) {
    result =
        TABLE[(result ^ static_cast<uint8_t>(byte)) & 0xFF] ^ (result >> 8);
  }
  return ~result;
}

// Whether the file is a whole PNG that the launcher accepts. Reads its size but
// decodes nothing, so call this first. The checksums matter because stb_image
// ignores them, while the launcher's decoder may refuse a file for them.
constexpr bool is_intact_preview(std::string_view file) {
  constexpr std::string_view SIGNATURE = "\x89PNG\r\n\x1A\n";
  constexpr size_t LENGTH_SIZE = 4;
  constexpr size_t TYPE_SIZE = 4;
  constexpr size_t CHECKSUM_SIZE = 4;
  constexpr size_t EXTRA_SIZE = LENGTH_SIZE + TYPE_SIZE + CHECKSUM_SIZE;
  if (!is_preview_file_size_allowed(file.size()) ||
      !file.starts_with(SIGNATURE)) {
    return false;
  }
  file.remove_prefix(SIGNATURE.size());

  bool is_first = true;
  bool has_pixels = false;
  while (file.size() >= EXTRA_SIZE) {
    const size_t length = png_number(file);
    if (length > file.size() - EXTRA_SIZE) {
      return false;
    }
    const std::string_view checked =
        file.substr(LENGTH_SIZE, TYPE_SIZE + length);
    const std::string_view type = checked.substr(0, TYPE_SIZE);
    const std::string_view content = checked.substr(TYPE_SIZE);
    file.remove_prefix(LENGTH_SIZE + checked.size());
    if (png_number(file) != png_checksum(checked)) {
      return false;
    }
    file.remove_prefix(CHECKSUM_SIZE);

    if (is_first != (type == "IHDR")) {
      return false;
    }
    if (is_first && (content.size() != 13 ||
                     !is_preview_size_allowed(png_number(content),
                                              png_number(content.substr(4))))) {
      return false;
    }
    is_first = false;
    has_pixels |= type == "IDAT";
    if (type == "IEND") {
      return has_pixels && file.empty();
    }
  }
  return false;
}
} // namespace launcher
