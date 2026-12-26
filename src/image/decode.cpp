#include "gpu2d/image/decode.hpp"

#include <cstring>
#include <memory>
#include <string>

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include "png_decoder.hpp"

namespace gpu2d::image {
namespace {

struct SurfaceFree {
  void operator()(SDL_Surface *surface) const noexcept {
    SDL_DestroySurface(surface);
  }
};
using Surface = std::unique_ptr<SDL_Surface, SurfaceFree>;

struct LoadedFree {
  void operator()(void *bytes) const noexcept {
    SDL_free(bytes);
  }
};

/// `what` names the source in a failure.
std::optional<Bitmap> decodeBytes(std::span<const std::byte> bytes, const std::string &what,
                                  std::string &error) {
  if (isPng(bytes)) {
    std::string reason;
    std::optional<Bitmap> picture = decodePng(bytes, reason);
    if (!picture) {
      error = "cannot decode " + what + ": " + reason;
    }
    return picture;
  }
  const Surface loaded{IMG_Load_IO(SDL_IOFromConstMem(bytes.data(), bytes.size()), true)};
  if (loaded == nullptr) {
    error = "cannot decode " + what + ": " + SDL_GetError();
    return std::nullopt;
  }
  // RGBA32 is R, G, B, A in memory whatever the byte order.
  const Surface rgba{SDL_ConvertSurface(loaded.get(), SDL_PIXELFORMAT_RGBA32)};
  if (rgba == nullptr) {
    error = "cannot convert " + what + ": " + SDL_GetError();
    return std::nullopt;
  }
  Bitmap bitmap{.width = rgba->w, .height = rgba->h, .rgba = {}};
  const auto row = static_cast<std::size_t>(rgba->w) * 4;
  bitmap.rgba.resize(row * static_cast<std::size_t>(rgba->h));
  const auto *source = static_cast<const std::uint8_t *>(rgba->pixels);
  for (int y = 0; y < rgba->h; ++y) {
    std::memcpy(bitmap.rgba.data() + row * static_cast<std::size_t>(y),
                source + static_cast<std::ptrdiff_t>(y) * rgba->pitch, row);
  }
  return bitmap;
}

} // namespace

std::optional<Bitmap> decodeFile(const std::filesystem::path &file, std::string &error) {
  const std::string name = file.string();
  std::size_t size = 0;
  const std::unique_ptr<void, LoadedFree> loaded{SDL_LoadFile(name.c_str(), &size)};
  if (loaded == nullptr) {
    error = "cannot open " + name + ": " + SDL_GetError();
    return std::nullopt;
  }
  return decodeBytes({static_cast<const std::byte *>(loaded.get()), size}, name, error);
}

std::optional<Bitmap> decode(std::span<const std::byte> bytes, std::string &error) {
  return decodeBytes(bytes, std::to_string(bytes.size()) + " bytes in memory", error);
}

} // namespace gpu2d::image
