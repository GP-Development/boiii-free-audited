#include <std_include.hpp>

#include "gpu.hpp"
#include "imgui_overlay.hpp"
#include "scheduler.hpp"
#include "workshop/workshop.hpp"

#include <launcher/official_maps.hpp>
#include <loader/component_loader.hpp>

#include <utils/io.hpp>

#include <d3dcompiler.h>
#include <future>
#include <stb_image_write.h>
#include <wrl/client.h>

#pragma comment(lib, "d3dcompiler.lib")

// Saves the game's own preview picture of each official map as a PNG, once, so
// that the launcher can show it. The pictures are only loaded inside the game.
//
// Not every part of the layouts read here is verified, so no pointer from the
// game is trusted: memory is copied with ReadProcessMemory, which fails instead
// of crashing. File names only come from OFFICIAL_MAPS, never from the game.

namespace official_previews {
namespace {
using game::db::xasset::XAssetHeader;
using game::db::xasset::XAssetType;
using game::db::xasset::maptable::MapTable;
using game::db::xasset::maptable::MapTableEntry;
using game::gfx::GfxImage;
using Microsoft::WRL::ComPtr;

// Far more than the game has, in case a count is wrong
constexpr size_t MAX_TABLES = 64;
constexpr uint32_t MAX_MAPS_PER_TABLE = 256;
constexpr size_t MAX_NAME_LENGTH = 64;

// The real ones are 600 to 1280 wide. The game's stand-in for a missing image
// is 8x8.
constexpr uint32_t MIN_SIZE = 64;
constexpr uint32_t MAX_SIZE = 2048;
// The launcher refuses anything wider
constexpr uint32_t SAVED_WIDTH = 640;

constexpr uint32_t BC7_BLOCK_LENGTH = 4;
constexpr uint32_t BC7_BLOCK_BYTES = 16;
constexpr uint32_t BYTES_PER_PIXEL = 4;

// One attempt a second on the main menu, for pictures that load late
constexpr int32_t MAX_ATTEMPTS = 10;
constexpr auto COPY_TIMEOUT = 60s;

struct job {
  std::string map;
  ComPtr<ID3D11Texture2D> texture;
};

// BC7 blocks, without gaps between the rows
struct compressed_image {
  uint32_t width{};
  uint32_t height{};
  std::vector<uint8_t> blocks;
};

struct rgba_image {
  uint32_t width{};
  uint32_t height{};
  std::vector<uint8_t> pixels;
};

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

std::string read_name(const char *address) {
  std::string text;
  while (text.size() < MAX_NAME_LENGTH) {
    const std::optional<char> character =
        read_memory<char>(address + text.size());
    if (!character) {
      return {};
    }
    if (*character == '\0') {
      break;
    }
    text += *character;
  }
  return text;
}

// Whether the address is exactly where an item of the pool starts. An address
// in the middle of one would be read as an image with mixed-up fields.
constexpr bool is_pool_item(const uintptr_t pool, const size_t item_size,
                            const size_t count, const uintptr_t address) {
  return pool != 0 && item_size != 0 && address >= pool &&
         (address - pool) % item_size == 0 &&
         (address - pool) / item_size < count;
}
static_assert(is_pool_item(1000, 8, 3, 1000) && is_pool_item(1000, 8, 3, 1016));
static_assert(!is_pool_item(1000, 8, 3, 1004)); // Inside an item
static_assert(!is_pool_item(1000, 8, 3, 1024)); // Just past the end
static_assert(!is_pool_item(1000, 8, 3, 992) &&
              !is_pool_item(1000, 8, 0, 1000));
static_assert(!is_pool_item(0, 8, 3, 0) && !is_pool_item(1000, 0, 3, 1000));

bool is_image(const GfxImage *address) {
  const game::db::xasset::pool::XAssetPool &pool =
      game::db::xasset::pool::s_assetPools->pools[+XAssetType::IMAGE];
  // Another item size means that GfxImage doesn't describe these items
  return pool.itemSize == sizeof(GfxImage) && pool.itemCount > 0 &&
         is_pool_item(reinterpret_cast<uintptr_t>(pool.pool), pool.itemSize,
                      static_cast<size_t>(pool.itemCount),
                      reinterpret_cast<uintptr_t>(address));
}

// Creates a shader resource view on the game's device and returns the address
// of its method table, or null. Every view of one Direct3D implementation has
// the same table, and no other kind of object has it. Asking the game's own
// device makes this work with DXVK and with tools that wrap the device too.
const void *read_view_table(ID3D11DeviceContext *context) {
  D3D11_TEXTURE2D_DESC info{};
  info.Width = 1;
  info.Height = 1;
  info.MipLevels = 1;
  info.ArraySize = 1;
  info.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  info.SampleDesc.Count = 1;
  info.Usage = D3D11_USAGE_DEFAULT;
  info.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  ComPtr<ID3D11Device> device;
  ComPtr<ID3D11Texture2D> texture;
  ComPtr<::ID3D11ShaderResourceView> view;
  context->GetDevice(&device);
  if (!device || FAILED(device->CreateTexture2D(&info, nullptr, &texture)) ||
      FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &view))) {
    return nullptr;
  }
  return read_memory<const void *>(view.Get()).value_or(nullptr);
}

std::future<const void *> request_view_table() {
  const auto promise = std::make_shared<std::promise<const void *>>();
  imgui_overlay::run_on_present([promise](ID3D11DeviceContext *context) {
    promise->set_value(read_view_table(context));
  });
  return promise->get_future();
}

// Until an image is loaded, its texture field can point to something else, and
// calling a method of that would crash. If a tool gives views different tables,
// this refuses them, which only costs the picture.
bool is_shader_view(const void *object, const void *view_table) {
  const std::optional<const void *> table = read_memory<const void *>(object);
  return view_table != nullptr && table && *table == view_table;
}

bool is_usable(const D3D11_TEXTURE2D_DESC &info) {
  const auto good_length = [](const uint32_t length) {
    return length >= MIN_SIZE && length <= MAX_SIZE &&
           length % BC7_BLOCK_LENGTH == 0;
  };
  return good_length(info.Width) && good_length(info.Height) &&
         (info.Format == DXGI_FORMAT_BC7_TYPELESS ||
          info.Format == DXGI_FORMAT_BC7_UNORM ||
          info.Format == DXGI_FORMAT_BC7_UNORM_SRGB);
}

// The image's texture, if it is loaded.
//
// Known risk: the game can release the view after its address is read and
// before AddRef. Nothing in this project shows which thread or lock controls
// that. Gfx_ReleaseImageTextures and GfxImage_AssignDefaultTexture are replaced
// by versions here and take no lock, their callers inside the game are unknown,
// and so is how the game's texture streaming swaps textures. So the gap is only
// kept short: AddRef follows directly after the two reads it depends on, and
// update() stays away while zones load or unload.
ComPtr<ID3D11Texture2D> find_texture(const GfxImage *address,
                                     const void *view_table) {
  if (!is_image(address)) {
    return nullptr;
  }
  const auto *const slot =
      reinterpret_cast<::ID3D11ShaderResourceView *const *>(
          &address->texture.basemap);
  const auto found = read_memory<::ID3D11ShaderResourceView *>(slot);
  if (!found || !is_shader_view(*found, view_table)) {
    return nullptr;
  }
  // The game holds a reference too, so a count of 1 means that it let go of the
  // view first. A changed address means that it may have. Then the view may be
  // destroyed already, and releasing it could destroy it twice. Giving up the
  // reference instead leaks at most this one view.
  if ((*found)->AddRef() <= 1 ||
      read_memory<::ID3D11ShaderResourceView *>(slot) != found) {
    return nullptr;
  }
  ComPtr<::ID3D11ShaderResourceView> view;
  view.Attach(*found);
  ComPtr<::ID3D11Resource> resource;
  ComPtr<ID3D11Texture2D> texture;
  view->GetResource(&resource);
  if (!resource || FAILED(resource.As(&texture))) {
    return nullptr;
  }
  D3D11_TEXTURE2D_DESC info{};
  texture->GetDesc(&info);
  return is_usable(info) ? texture : nullptr;
}

std::filesystem::path preview_path(const std::string_view map) {
  return game::get_appdata_path() / "cache" /
         launcher::OFFICIAL_PREVIEWS_FOLDER / (std::string(map) + ".png");
}

// The installed official maps without a saved picture
std::unordered_set<std::string> list_missing() {
  std::unordered_set<std::string> missing;
  for (const launcher::official_map &map : launcher::OFFICIAL_MAPS) {
    const std::string file{map.file};
    std::error_code error;
    if (std::filesystem::exists(game::get_game_path() / "zone" / (file + ".ff"),
                                error) &&
        !std::filesystem::exists(preview_path(file), error)) {
      missing.insert(file);
    }
  }
  return missing;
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

// Moves every map whose picture is loaded from `missing` to `jobs`
void find_pictures(std::unordered_set<std::string> &missing,
                   std::vector<job> &jobs, const void *view_table) {
  for (const MapTable *address : find_map_tables()) {
    const std::optional<MapTable> table = read_memory<MapTable>(address);
    const uint32_t count =
        table ? std::min(table->mapCount, MAX_MAPS_PER_TABLE) : 0;
    for (uint32_t i = 0; i < count; ++i) {
      const std::optional<MapTableEntry> map =
          read_memory<MapTableEntry>(table->maps + i);
      if (!map) {
        break;
      }
      const auto wanted = missing.find(read_name(map->name));
      if (wanted == missing.end()) {
        continue;
      }
      if (ComPtr<ID3D11Texture2D> texture =
              find_texture(map->previewImage, view_table)) {
        jobs.push_back({*wanted, std::move(texture)});
        missing.erase(wanted);
      }
    }
  }
}

// Whether both belong to the same device. Compared through IUnknown, the only
// interface for which COM promises one address per object.
bool have_same_device(ID3D11DeviceChild *first, ID3D11DeviceChild *second) {
  const auto get_device = [](ID3D11DeviceChild *child) {
    ComPtr<ID3D11Device> device;
    ComPtr<IUnknown> identity;
    child->GetDevice(&device);
    if (device) {
      device.As(&identity);
    }
    return identity;
  };
  const ComPtr<IUnknown> device = get_device(first);
  return device && device == get_device(second);
}

// Runs where the game draws, because `context` can't be shared between threads.
// Only copies, so it leaves the game's drawing state alone.
std::optional<compressed_image> copy_texture(ID3D11DeviceContext *context,
                                             ID3D11Texture2D *texture) {
  D3D11_TEXTURE2D_DESC info{};
  texture->GetDesc(&info);
  info.MipLevels = 1;
  info.ArraySize = 1;
  info.Usage = D3D11_USAGE_STAGING;
  info.BindFlags = 0;
  info.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  info.MiscFlags = 0;

  ComPtr<ID3D11Device> device;
  ComPtr<ID3D11Texture2D> staging;
  context->GetDevice(&device);
  if (!device || FAILED(device->CreateTexture2D(&info, nullptr, &staging))) {
    return std::nullopt;
  }
  // The frame can belong to another swap chain than the game's, and copying
  // between two devices is undefined. This asks the new texture instead of
  // `context`, because a tool that wraps the device may not wrap textures.
  if (!have_same_device(staging.Get(), texture)) {
    return std::nullopt;
  }
  context->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, texture, 0,
                                 nullptr);
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
    return std::nullopt;
  }
  const auto _ = gsl_lite::finally(
      [&context, &staging] { context->Unmap(staging.Get(), 0); });

  const size_t row_size =
      size_t{info.Width / BC7_BLOCK_LENGTH} * BC7_BLOCK_BYTES;
  const size_t rows = info.Height / BC7_BLOCK_LENGTH;
  if (mapped.RowPitch < row_size) {
    return std::nullopt;
  }
  compressed_image result{info.Width, info.Height,
                          std::vector<uint8_t>(row_size * rows)};
  for (size_t row = 0; row < rows; ++row) {
    std::memcpy(&result.blocks[row * row_size],
                static_cast<const uint8_t *>(mapped.pData) +
                    (row * mapped.RowPitch),
                row_size);
  }
  return result;
}

// Decompresses and scales pictures on a device of its own, away from the game's
class converter {
public:
  converter() {
    // The software device first. It doesn't depend on the graphics driver.
    for (const D3D_DRIVER_TYPE type :
         {D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_HARDWARE}) {
      constexpr D3D_FEATURE_LEVEL LEVEL = D3D_FEATURE_LEVEL_11_0;
      if (SUCCEEDED(D3D11CreateDevice(nullptr, type, nullptr, 0, &LEVEL, 1,
                                      D3D11_SDK_VERSION, &device_, nullptr,
                                      &context_))) {
        break;
      }
    }
    if (!device_) {
      throw std::runtime_error("no Direct3D 11 device");
    }

    // One triangle that covers the whole picture
    constexpr std::string_view SHADERS = R"(
Texture2D picture;
SamplerState picture_sampler;
struct corner { float4 position : SV_Position; float2 uv : TEXCOORD; };
corner vertex_main(uint id : SV_VertexID) {
  corner result;
  result.uv = float2((id << 1) & 2, id & 2);
  result.position = float4(result.uv * float2(2, -2) + float2(-1, 1), 0, 1);
  return result;
}
float4 pixel_main(corner input) : SV_Target {
  return float4(picture.Sample(picture_sampler, input.uv).rgb, 1);
}
)";
    const auto compile = [&SHADERS](const char *entry, const char *target) {
      ComPtr<ID3DBlob> code;
      check(D3DCompile(SHADERS.data(), SHADERS.size(), nullptr, nullptr,
                       nullptr, entry, target, 0, 0, &code, nullptr));
      return code;
    };
    const ComPtr<ID3DBlob> vertex_code = compile("vertex_main", "vs_5_0");
    const ComPtr<ID3DBlob> pixel_code = compile("pixel_main", "ps_5_0");
    check(device_->CreateVertexShader(vertex_code->GetBufferPointer(),
                                      vertex_code->GetBufferSize(), nullptr,
                                      &vertex_shader_));
    check(device_->CreatePixelShader(pixel_code->GetBufferPointer(),
                                     pixel_code->GetBufferSize(), nullptr,
                                     &pixel_shader_));

    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    check(device_->CreateSamplerState(&sampler, &sampler_));
  }

  rgba_image convert(const compressed_image &image) {
    D3D11_TEXTURE2D_DESC info{};
    info.Width = image.width;
    info.Height = image.height;
    info.MipLevels = 1;
    info.ArraySize = 1;
    // Not the SRGB format: the colors must stay as they are stored
    info.Format = DXGI_FORMAT_BC7_UNORM;
    info.SampleDesc.Count = 1;
    info.Usage = D3D11_USAGE_IMMUTABLE;
    info.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = image.blocks.data();
    data.SysMemPitch = image.width / BC7_BLOCK_LENGTH * BC7_BLOCK_BYTES;
    ComPtr<ID3D11Texture2D> source;
    ComPtr<ID3D11ShaderResourceView> source_view;
    check(device_->CreateTexture2D(&info, &data, &source));
    check(
        device_->CreateShaderResourceView(source.Get(), nullptr, &source_view));

    rgba_image result;
    result.width = std::min(image.width, SAVED_WIDTH);
    result.height = std::max(1U, image.height * result.width / image.width);
    info.Width = result.width;
    info.Height = result.height;
    info.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    info.Usage = D3D11_USAGE_DEFAULT;
    info.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target;
    ComPtr<ID3D11RenderTargetView> target_view;
    check(device_->CreateTexture2D(&info, nullptr, &target));
    check(device_->CreateRenderTargetView(target.Get(), nullptr, &target_view));
    info.Usage = D3D11_USAGE_STAGING;
    info.BindFlags = 0;
    info.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    check(device_->CreateTexture2D(&info, nullptr, &staging));

    const D3D11_VIEWPORT viewport{0,
                                  0,
                                  static_cast<float>(result.width),
                                  static_cast<float>(result.height),
                                  0,
                                  1};
    context_->OMSetRenderTargets(1, target_view.GetAddressOf(), nullptr);
    context_->RSSetViewports(1, &viewport);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vertex_shader_.Get(), nullptr, 0);
    context_->PSSetShader(pixel_shader_.Get(), nullptr, 0);
    context_->PSSetSamplers(0, 1, sampler_.GetAddressOf());
    context_->PSSetShaderResources(0, 1, source_view.GetAddressOf());
    context_->Draw(3, 0);
    context_->CopyResource(staging.Get(), target.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    check(context_->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped));
    const size_t row_size = size_t{result.width} * BYTES_PER_PIXEL;
    result.pixels.resize(row_size * result.height);
    for (size_t row = 0; row < result.height; ++row) {
      std::memcpy(&result.pixels[row * row_size],
                  static_cast<const uint8_t *>(mapped.pData) +
                      (row * mapped.RowPitch),
                  row_size);
    }
    context_->Unmap(staging.Get(), 0);
    return result;
  }

private:
  ComPtr<ID3D11Device> device_;
  ComPtr<ID3D11DeviceContext> context_;
  ComPtr<ID3D11VertexShader> vertex_shader_;
  ComPtr<ID3D11PixelShader> pixel_shader_;
  ComPtr<ID3D11SamplerState> sampler_;

  static void check(const HRESULT result) {
    if (FAILED(result)) {
      throw std::runtime_error(
          std::format("Direct3D error {:08X}", static_cast<uint32_t>(result)));
    }
  }
};

bool save(const std::string &map, const rgba_image &image) {
  std::string png;
  const auto append = [](void *output, void *data, const int size) {
    static_cast<std::string *>(output)->append(static_cast<const char *>(data),
                                               static_cast<size_t>(size));
  };
  if (stbi_write_png_to_func(
          append, &png, static_cast<int>(image.width),
          static_cast<int>(image.height), BYTES_PER_PIXEL, image.pixels.data(),
          static_cast<int>(image.width * BYTES_PER_PIXEL)) == 0) {
    return false;
  }

  // Renamed when complete, so that closing the game halfway can't leave a
  // broken picture that is never replaced
  const std::filesystem::path path = preview_path(map);
  std::filesystem::path unfinished = path;
  unfinished += ".tmp";
  std::error_code error;
  if (!utils::io::write_file(unfinished, png) ||
      std::filesystem::file_size(unfinished, error) != png.size() || error) {
    return false;
  }
  std::filesystem::rename(unfinished, path, error);
  return !error;
}

std::optional<compressed_image> copy_on_present(const job &item) {
  using copy_result = std::optional<compressed_image>;
  const auto promise = std::make_shared<std::promise<copy_result>>();
  std::future<copy_result> result = promise->get_future();
  imgui_overlay::run_on_present(
      [promise, texture = item.texture](ID3D11DeviceContext *context) {
        promise->set_value(copy_texture(context, texture.Get()));
      });
  return result.wait_for(COPY_TIMEOUT) == std::future_status::ready
             ? result.get()
             : std::nullopt;
}

void save_all(const std::vector<job> &jobs) {
  size_t saved = 0;
  try {
    converter convert;
    for (const job &item : jobs) {
      const std::optional<compressed_image> image = copy_on_present(item);
      if (image && save(item.map, convert.convert(*image))) {
        ++saved;
      } else {
        printf("[Launcher] Could not save the picture of %s\n",
               item.map.c_str());
      }
    }
  } catch (const std::exception &error) {
    printf("[Launcher] Could not save map pictures: %s\n", error.what());
  }
  printf("[Launcher] Saved %zu of %zu map pictures\n", saved, jobs.size());
}

// Returns whether it is done
bool update() {
  static int32_t attempts = 0;
  static std::optional<std::unordered_set<std::string>> missing;
  static std::vector<job> jobs;
  static std::future<const void *> requested_table;
  static const void *view_table = nullptr;

  // A mod can replace the game's pictures, and these are kept for good
  if (!gpu::on_main_menu() || game::ugc::UGC_ActiveMod_Loaded()) {
    return scheduler::COND_CONTINUE;
  }
  // Images are released with their zone. See find_texture.
  if (workshop::are_xzones_loading()) {
    return scheduler::COND_CONTINUE;
  }
  if (!missing) {
    missing = list_missing();
  }
  if (!missing->empty()) {
    if (view_table == nullptr) {
      if (!requested_table.valid()) {
        requested_table = request_view_table();
      }
      // Never waits here, because drawing can depend on this thread
      if (requested_table.wait_for(0s) != std::future_status::ready) {
        return scheduler::COND_CONTINUE;
      }
      view_table = requested_table.get();
      if (view_table == nullptr) {
        printf("[Launcher] Could not check the game's map pictures\n");
        return scheduler::COND_END;
      }
    }
    find_pictures(*missing, jobs, view_table);
    if (!missing->empty() && ++attempts < MAX_ATTEMPTS) {
      return scheduler::COND_CONTINUE;
    }
  }
  for (const std::string &map : *missing) {
    printf("[Launcher] The game has no picture loaded for %s\n", map.c_str());
  }
  if (!jobs.empty()) {
    std::thread(save_all, std::exchange(jobs, {})).detach();
  }
  return scheduler::COND_END;
}
} // namespace

class component final : public client_component {
  DEFINE_COMPONENT_NAME("official_previews");

public:
  void post_unpack() override {
    scheduler::schedule(update, scheduler::pipeline::main, 1s);
  }
};
} // namespace official_previews

REGISTER_COMPONENT(official_previews::component)
