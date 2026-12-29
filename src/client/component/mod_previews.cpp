#include <std_include.hpp>

#include "mod_previews.hpp"
#include "scheduler.hpp"

#include <component/lua/lua_state.hpp>
#include <component/workshop/workshop.hpp>

#include <launcher/preview_files.hpp>
#include <loader/component_loader.hpp>

#include <utils/content_id.hpp>
#include <utils/image.hpp>
#include <utils/io.hpp>

#include <semaphore>

#include <game/impl/ugc/ugc.hpp>

#pragma warning(push)
#pragma warning(disable : 4996)
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_resize2.h>
#include <stb_image_write.h>
#pragma warning(pop)

namespace mod_previews {
namespace {
using namespace game::lua;
using namespace game::lua::hks;
using game::db::xasset::XAssetType;

constexpr std::string_view IMAGE_PREFIX = "mod_preview_";
constexpr std::uintmax_t MAX_PREVIEW_SIZE = 16 * 1024 * 1024;

enum class preview_state { loading, cached, ready, missing };

struct preview {
  preview_state state = preview_state::loading;
  std::filesystem::path path;
  std::string image_name;
  game::gfx::GfxImage *image = nullptr;
};

std::mutex previews_mutex;
std::counting_semaphore<> load_slots{2};
// By the path of the saved picture, which no two items share. Never removed.
std::map<std::filesystem::path, std::unique_ptr<preview>> previews;
// What GetPreview returns for an ID
std::unordered_map<std::string, launcher::preview_file> preview_ids;

static_assert(launcher::STEAM_ITEMS_FOLDER == game::APP_ID_STR);

std::filesystem::path saved_path(const launcher::preview_file &file) {
  return game::get_appdata_path() / "cache" / file.folder /
         (file.name + ".png");
}

// Workshop items keep their preview next to the zone folder, under any of
// these names
std::optional<std::string>
read_local_preview(const std::filesystem::path &folder) {
  std::error_code ec;
  for (const std::filesystem::path &dir : {folder, folder / "zone"}) {
    for (const char *name :
         {"previewimage.png", "previewimage.jpg", "previewimage.jpeg"}) {
      std::string data;
      if (std::filesystem::is_regular_file(dir / name, ec) &&
          std::filesystem::file_size(dir / name, ec) <= MAX_PREVIEW_SIZE &&
          !ec && utils::io::read_file(dir / name, &data)) {
        return data;
      }
    }
  }
  return std::nullopt;
}

// Whether the launcher and the game's menus can use the saved picture. The
// launcher refuses links, so they count as damaged too.
bool is_usable_preview(const std::filesystem::path &path) {
  std::error_code error;
  std::string data;
  // The size is checked before reading, and the picture's before decoding
  return std::filesystem::symlink_status(path, error).type() ==
             std::filesystem::file_type::regular &&
         std::filesystem::hard_link_count(path, error) == 1 && !error &&
         launcher::is_preview_file_size_allowed(
             std::filesystem::file_size(path, error)) &&
         !error && utils::io::read_file(path, &data) &&
         launcher::is_intact_preview(data) &&
         !utils::image::load_image(data).data.empty();
}

bool cache_preview(const std::filesystem::path &folder,
                   const std::filesystem::path &path) {
  const std::optional<std::string> data = read_local_preview(folder);
  if (!data) {
    return false;
  }
  const utils::image::image decoded = utils::image::load_image(*data);
  const launcher::image_size size =
      launcher::fit_preview({static_cast<uint32_t>(decoded.width),
                             static_cast<uint32_t>(decoded.height)});
  const int32_t width = static_cast<int32_t>(size.width);
  const int32_t height = static_cast<int32_t>(size.height);
  std::string scaled(size_t{size.width} * size.height * 4, '\0');
  if (!stbir_resize_uint8_srgb(
          reinterpret_cast<const uint8_t *>(decoded.data.data()),
          static_cast<int32_t>(decoded.width),
          static_cast<int32_t>(decoded.height), 0,
          reinterpret_cast<uint8_t *>(scaled.data()), width, height, 0,
          STBIR_RGBA)) {
    return false;
  }
  std::string png;
  const auto append = [](void *output, void *bytes, const int count) {
    static_cast<std::string *>(output)->append(static_cast<const char *>(bytes),
                                               static_cast<size_t>(count));
  };
  return stbi_write_png_to_func(append, &png, width, height, 4, scaled.data(),
                                width * 4) != 0 &&
         launcher::is_intact_preview(png) && utils::io::replace_file(path, png);
}

// Replaces a damaged file, so that it can't stay forever
bool prepare_preview(const std::filesystem::path &folder,
                     const std::filesystem::path &path) {
  // Separate, because decoding a damaged file can throw
  try {
    if (is_usable_preview(path)) {
      return true;
    }
  } catch (const std::exception &) {
  }
  try {
    return cache_preview(folder, path);
  } catch (const std::exception &) {
    return false;
  }
}

void request_preview(const launcher::preview_file &file,
                     const std::filesystem::path &folder) {
  // Checked by find_preview_file already. Checked again right where it becomes
  // a path that is written, so that no later change can skip it.
  if (!utils::content_id::is_valid(file.name)) {
    return;
  }
  const std::filesystem::path path = saved_path(file);
  std::unique_ptr<preview> &entry = previews[path];
  if (!entry) {
    entry = std::make_unique<preview>();
    entry->path = path;
    // Numbered, so that no text from a map or mod ends up in an asset's name
    entry->image_name =
        std::string(IMAGE_PREFIX) + std::to_string(previews.size());
    // Not on the async pipeline: scaling images would block the server list
    std::thread([path, folder] {
      load_slots.acquire();
      const bool cached = prepare_preview(folder, path);
      load_slots.release();
      std::scoped_lock lock(previews_mutex);
      previews[path]->state =
          cached ? preview_state::cached : preview_state::missing;
    }).detach();
  }
}

void load_texture(preview &entry) {
  const game::gfx::GfxImage *base =
      game::db::xasset::DB_FindXAssetHeader(XAssetType::IMAGE,
                                            "img_t7_mod_preview", false, 0)
          .image;
  if (base) {
    const game::gfx::GfxTexture texture =
        game::gfx::Gfx_LoadTextureFromPng(entry.path.string().c_str());
    if (texture.basemap &&
        nonnull(game::db::xasset::pool::s_assetPools->pools[+XAssetType::IMAGE]
                    .freeHead)) {
      entry.image = static_cast<game::gfx::GfxImage *>(
          game::db::xasset::pool::DB_AssetPoolAlloc(XAssetType::IMAGE));
      *entry.image = *base;
      entry.image->texture = texture;
      entry.image->name = entry.image_name.c_str();
      entry.state = preview_state::ready;
    } else {
      entry.state = preview_state::missing;
    }
  }
}

std::filesystem::path item_folder(const std::string_view zone_files) {
  std::filesystem::path folder = zone_files;
  if (folder.filename() == "zone") {
    folder = folder.parent_path();
  }
  return folder;
}

// Maps too, so the workshop menu can show every installed item instantly
void request_installed_items() {
  // The folder of the zone files, and the ID from workshop.json
  using item_texts = std::pair<std::string, std::string>;
  static std::vector<item_texts> known;
  std::vector<item_texts> current;
  for (game::ugc::ExtendedUGCPool *pool :
       {&game::ugc::modsPool, &game::ugc::usermapsPool}) {
    for (const game::ugc::UGCItem &item : pool->iter()) {
      current.emplace_back(item.absolutePathZoneFiles, item.publisherId);
    }
  }
  if (current == known) {
    return;
  }

  std::scoped_lock lock(previews_mutex);
  std::vector<launcher::preview_item> items;
  for (const auto &[zone_files, claimed_id] : current) {
    // One this long may have been cut off, and then name another item's folder
    if (zone_files.size() + 1 >= sizeof(game::ugc::UGCPath)) {
      continue;
    }
    try {
      const std::filesystem::path folder = item_folder(zone_files);
      if (std::optional<launcher::preview_file> file =
              launcher::find_preview_file(folder)) {
        request_preview(*file, folder);
        items.push_back({std::move(*file), claimed_id});
      }
    } catch (const std::system_error &) {
      // A name that can't be converted. The other items still can.
    }
  }
  preview_ids = launcher::assign_preview_ids(items);
  known = std::move(current);
}

luaReturnCount_e get_preview_image(lua_State *luaVM) {
  const char *ugc_name = lua_tostring(luaVM, 1);
  if (ugc_name && utils::content_id::is_valid(ugc_name)) {
    std::scoped_lock lock(previews_mutex);
    const auto file = preview_ids.find(ugc_name);
    const auto found = file == preview_ids.end()
                           ? previews.end()
                           : previews.find(saved_path(file->second));
    if (found != previews.end()) {
      preview &entry = *found->second;
      if (entry.state == preview_state::cached) {
        load_texture(entry);
      }
      if (entry.state == preview_state::ready) {
        lua_pushstring(luaVM, entry.image_name);
        return luaReturnCount_e::ONE;
      }
    }
  }

  lua_pushnil(luaVM);
  return luaReturnCount_e::ONE;
}

} // namespace

game::gfx::GfxImage *find_image(const char *name) {
  if (name && std::string_view(name).starts_with(IMAGE_PREFIX)) {
    std::scoped_lock lock(previews_mutex);
    for (const auto &[path, entry] : previews) {
      if (entry->image_name == name && entry->state == preview_state::ready) {
        return entry->image;
      }
    }
  }
  return nullptr;
}

class component final : public client_component {
  DEFINE_COMPONENT_NAME("mod_previews");

public:
  void post_unpack() override {
    static constexpr const luaL_Reg ModsMenuLibrary[] = {
        lua_state::luaL_LoggedReg<"ModsMenu", "GetPreview",
                                  get_preview_image>(),
        {nullptr, nullptr},
    };
    lua_state::register_library("ModsMenu", ModsMenuLibrary);
    scheduler::loop(request_installed_items, scheduler::pipeline::main, 1s);
  }
};
} // namespace mod_previews

REGISTER_COMPONENT(mod_previews::component)
