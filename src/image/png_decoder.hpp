// png_decoder — PNG bytes as RGBA pixels, through libpng alone: every bit depth, colour type,
// transparency and interlacing comes out the same whatever SDL3_image is linked.
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>

#include "gpu2d/image/bitmap.hpp"

namespace gpu2d::image {

/// Whether `bytes` start as a PNG does.
[[nodiscard]] bool isPng(std::span<const std::byte> bytes) noexcept;

/// The picture, or nothing with `error` saying why.
[[nodiscard]] std::optional<Bitmap> decodePng(std::span<const std::byte> bytes, std::string &error);

} // namespace gpu2d::image
