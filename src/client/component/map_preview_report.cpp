#include <std_include.hpp>

#include "command.hpp"

#include <launcher/official_maps.hpp>
#include <loader/component_loader.hpp>

#include <utils/io.hpp>
#include <utils/printable.hpp>

#include <set>
#include <wrl/client.h>

// "mapPreviewReport" writes down which pictures of the game's own maps are
// loaded, to find out whether the launcher could show them. It saves no
// pictures and changes nothing in the game.
//
// The layouts of MapTableEntry and GfxImage are not verified. So nothing here
// trusts a pointer from the game: memory is copied with ReadProcessMemory,
// which fails instead of crashing, and texts are cut and cleaned.

namespace map_preview_report {
namespace {
using game::db::xasset::XAssetHeader;
using game::db::xasset::XAssetType;
using game::db::xasset::maptable::MapTable;
using game::db::xasset::maptable::MapTableEntry;
using game::gfx::GfxImage;
using Microsoft::WRL::ComPtr;

// Far more than the game has. Stops a wrong count from filling the disk.
constexpr size_t MAX_TABLES = 64;
constexpr uint32_t MAX_MAPS_PER_TABLE = 256;
constexpr size_t MAX_TEXT_LENGTH = 96;

template <typename T> std::optional<T> read_memory(const void *address) {
  static_assert(std::is_trivially_copyable_v<T>);
  T value{};
  SIZE_T read = 0;
  if (!nonnull(address) ||
      !ReadProcessMemory(GetCurrentProcess(), address, &value, sizeof(value),
                         &read) ||
      read != sizeof(value)) {
    return std::nullopt;
  }
  return value;
}

std::string read_text(const char *address) {
  if (address == nullptr) {
    return "(none)";
  }
  std::string text;
  while (text.size() < MAX_TEXT_LENGTH) {
    const std::optional<char> character =
        read_memory<char>(address + text.size());
    if (!character) {
      return "(unreadable)";
    }
    if (*character == '\0') {
      break;
    }
    text += *character;
  }
  return utils::printable::text(text, MAX_TEXT_LENGTH);
}

// Until an image is loaded, its texture field can point to something else.
// This checks that every method used below lies inside a loaded DLL or exe.
bool is_shader_view(const void *object) {
  constexpr size_t USED_METHODS = 9; // Up to and including GetDesc
  using method_table = std::array<const void *, USED_METHODS>;
  const std::optional<const void *> table = read_memory<const void *>(object);
  const std::optional<method_table> methods =
      table ? read_memory<method_table>(*table) : std::nullopt;
  return methods && std::ranges::all_of(*methods, [](const void *method) {
           HMODULE module = nullptr;
           return nonnull(method) &&
                  GetModuleHandleExW(
                      GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                      static_cast<LPCWSTR>(method), &module) != FALSE;
         });
}

std::string describe_texture(const void *texture) {
  if (texture == nullptr) {
    return "none";
  }
  if (!is_shader_view(texture)) {
    return "not a texture";
  }
  // A reference of our own, so it can't be released while it is used
  const ComPtr<::ID3D11ShaderResourceView> view =
      static_cast<::ID3D11ShaderResourceView *>(const_cast<void *>(texture));
  ComPtr<::ID3D11Resource> resource;
  ComPtr<::ID3D11Texture2D> texture_2d;
  view->GetResource(&resource);
  if (!resource || FAILED(resource.As(&texture_2d))) {
    return "not a 2D texture";
  }
  D3D11_TEXTURE2D_DESC info{};
  texture_2d->GetDesc(&info);
  return std::format("{}x{}, DXGI format {}, {} mip levels, {} layers",
                     info.Width, info.Height, static_cast<int32_t>(info.Format),
                     info.MipLevels, info.ArraySize);
}

std::string describe_image(const GfxImage *address) {
  if (address == nullptr) {
    return "none\n";
  }
  if (!game::db::xasset::pool::s_assetPools->pools[+XAssetType::IMAGE].contains(
          address)) {
    return "not in the image pool, so the layout may be wrong\n";
  }
  const std::optional<GfxImage> image = read_memory<GfxImage>(address);
  if (!image) {
    return "unreadable\n";
  }

  std::string result = std::format(
      "{}\n"
      "      image: {}x{}, {}, {} mip levels, streaming {}, fallback {}\n"
      "      texture: {}\n"
      "      fallback texture: {}\n",
      read_text(image->name), image->width, image->height,
      game::gfx::serialize(image->format), image->levelCount,
      image->streaming ? "yes" : "no", image->useFallback ? "yes" : "no",
      describe_texture(image->texture.basemap),
      describe_texture(image->fallbackTexture.basemap));
  const size_t parts = std::min<size_t>(image->streamedPartCount,
                                        std::size(image->streamedParts));
  for (size_t i = 0; i < parts; ++i) {
    result += std::format("      streamed part: {}x{}\n",
                          image->streamedParts[i].width,
                          image->streamedParts[i].height);
  }
  return result;
}

// Only finds an image that is loaded already
std::string describe_image_by_name(const std::string &name) {
  const GfxImage *image = game::db::xasset::DB_FindXAssetHeader(
                              XAssetType::IMAGE, name.c_str(), false, 0)
                              .image;
  const std::optional<GfxImage> found = read_memory<GfxImage>(image);
  // The game can return a stand-in for an image it doesn't have
  if (!found || read_text(found->name) != name) {
    return name + " (not loaded)\n";
  }
  return describe_image(image);
}

std::vector<const MapTable *> find_map_tables() {
  std::vector<const MapTable *> tables;
  // Only collects here, because the game may hold a lock during the callback
  game::db::xasset::DB_EnumXAssets(
      XAssetType::MAPTABLE,
      [](const XAssetHeader header, void *data) {
        auto &found = *static_cast<std::vector<const MapTable *> *>(data);
        if (found.size() < MAX_TABLES) {
          found.push_back(header.mapTable);
        }
      },
      &tables, true);
  return tables;
}

std::string_view mode_name() {
  switch (game::com::Com_SessionMode_GetMode()) {
  case game::eModes::ZOMBIES:
    return "zm";
  case game::eModes::MULTIPLAYER:
    return "mp";
  case game::eModes::CAMPAIGN:
    return "cp";
  default:
    return "none";
  }
}

void write_report() {
  std::string maps;
  std::set<std::string> names;
  for (const MapTable *address : find_map_tables()) {
    const std::optional<MapTable> table = read_memory<MapTable>(address);
    if (!table) {
      maps += "\nUnreadable map table\n";
      continue;
    }
    maps += std::format("\nMap table {}, {} maps\n", read_text(table->name),
                        table->mapCount);
    const uint32_t count = std::min(table->mapCount, MAX_MAPS_PER_TABLE);
    for (uint32_t i = 0; i < count; ++i) {
      const std::optional<MapTableEntry> map =
          read_memory<MapTableEntry>(table->maps + i);
      if (!map) {
        maps += "  Unreadable map\n";
        break;
      }
      const std::string name = read_text(map->name);
      const std::string root_name = read_text(map->rootMapName);
      names.insert(name);
      names.insert(root_name);
      maps += std::format("  {} (root map {})\n    preview: {}    loading: {}",
                          name, root_name, describe_image(map->previewImage),
                          describe_image_by_name(read_text(map->loadingImage)));
    }
  }

  std::string missing;
  size_t found = 0;
  for (const launcher::official_map &map : launcher::OFFICIAL_MAPS) {
    if (names.contains(std::string(map.file))) {
      ++found;
    } else {
      missing += std::format("  {}\n", map.file);
    }
  }
  const std::string_view mode = mode_name();
  const std::string report = std::format(
      "Map preview report, game mode {}\n"
      "Launcher maps found: {} of {}. Not found:\n{}{}",
      mode, found, std::size(launcher::OFFICIAL_MAPS), missing, maps);

  const std::filesystem::path path =
      game::get_appdata_path() / std::format("map_previews_{}.txt", mode);
  if (utils::io::write_file(path, report)) {
    printf("Map preview report: found %zu of the launcher's maps. Saved as "
           "map_previews_%s.txt in %%LOCALAPPDATA%%\\boiii\n",
           found, std::string(mode).c_str());
  } else {
    printf("Map preview report: could not write the file\n");
  }
}
} // namespace

class component final : public client_component {
  DEFINE_COMPONENT_NAME("map_preview_report");

public:
  void post_unpack() override {
    command::add("mapPreviewReport", write_report);
  }
};
} // namespace map_preview_report

REGISTER_COMPONENT(map_preview_report::component)
