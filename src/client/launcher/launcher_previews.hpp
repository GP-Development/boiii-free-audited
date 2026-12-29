#pragma once

// The only part of the launcher that opens and decodes images

#include "launcher_view.hpp"

#include <wincodec.h>
#include <wrl/client.h>

namespace launcher {
class preview_loader {
public:
  // `cache` holds the folders where the game keeps its cached previews
  explicit preview_loader(std::filesystem::path cache);

  // For drawing. If the preview isn't loaded yet, remembers that it is wanted.
  preview find(size_t item, const installed_item &info);

  // Loads one wanted preview, scaled down to cover `area`. Returns whether
  // there was one. Only call this between frames: it can release a texture that
  // the current frame still uses.
  bool load_next(ID3D11Device *device, image_size area);

  // Looks again for previews that weren't there, because the game may have
  // saved them since. Each card in view then reads the disk once, so don't call
  // this for every frame.
  void retry_missing() { missing_.clear(); }

  // Releases the textures, so that they are loaded again when needed
  void clear();

private:
  struct loaded_preview {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture;
    image_size size;
  };

  struct wanted_preview {
    size_t item;
    std::string id;
    bool is_official;
  };

  std::filesystem::path cache_;
  Microsoft::WRL::ComPtr<IWICImagingFactory> factory_;
  recent_cache<loaded_preview> loaded_;
  std::unordered_set<size_t> missing_;
  std::optional<wanted_preview> wanted_;

  std::optional<loaded_preview>
  load(ID3D11Device *device, const wanted_preview &wanted, image_size area);
};
} // namespace launcher
