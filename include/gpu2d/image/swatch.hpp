// swatch — the colours a picture is remembered by: its strongest hue and the next one apart from
// it, read from a few thousand of its pixels.
#pragma once

#include <optional>

#include "gpu2d/geometry.hpp"
#include "gpu2d/image/bitmap.hpp"

namespace gpu2d::image {

struct Swatch {
  Colour first;
  /// A hue well apart from `first`; `first` again in a picture of one colour.
  Colour second;
};

/// The swatch of `pixels` (straight alpha), or nothing for a picture with next to no colour.
[[nodiscard]] std::optional<Swatch> swatchOf(const Bitmap &pixels);

} // namespace gpu2d::image
