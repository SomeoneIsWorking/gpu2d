#include "gpu2d/image/swatch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace gpu2d::image {
namespace {

/// The most pixels read of a side.
constexpr int samplesAcross = 64;
/// Hues are counted in bins of 15 degrees.
constexpr std::size_t binCount = 24;
/// How far apart the two colours stand, in bins.
constexpr std::size_t binsApart = 3;
/// What counts as coloured at all.
constexpr float leastChroma = 0.16f;
constexpr int leastAlpha = 128;
/// The share of the picture that must be coloured, and of the first colour the second must reach.
constexpr float leastShare = 0.02f;
constexpr float secondShare = 0.12f;

struct Bin {
  float weight{};
  float red{};
  float green{};
  float blue{};

  void add(const Bin &other) noexcept {
    weight += other.weight;
    red += other.red;
    green += other.green;
    blue += other.blue;
  }
};

using Bins = std::array<Bin, binCount>;

/// The hue of a colour whose channels span `chroma` below `high`, 0 to 1 round the wheel.
float hueOf(float red, float green, float blue, float high, float chroma) noexcept {
  float sixth = 0.0f;
  if (high == red) {
    sixth = (green - blue) / chroma;
  } else if (high == green) {
    sixth = (blue - red) / chroma + 2.0f;
  } else {
    sixth = (red - green) / chroma + 4.0f;
  }
  const float turn = sixth / 6.0f;
  return turn < 0.0f ? turn + 1.0f : turn;
}

/// A bin with its neighbours, so a hue on a boundary is not split.
Bin around(const Bins &bins, std::size_t at) noexcept {
  Bin sum = bins[at];
  sum.add(bins[(at + 1) % binCount]);
  sum.add(bins[(at + binCount - 1) % binCount]);
  return sum;
}

std::size_t apart(std::size_t a, std::size_t b) noexcept {
  const std::size_t span = a > b ? a - b : b - a;
  return std::min(span, binCount - span);
}

Colour average(const Bin &bin) noexcept {
  const auto channel = [&bin](float sum) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(sum / bin.weight * 255.0f), 0L, 255L));
  };
  return Colour{channel(bin.red), channel(bin.green), channel(bin.blue), 255};
}

} // namespace

std::optional<Swatch> swatchOf(const Bitmap &pixels) {
  if (pixels.empty()) {
    return std::nullopt;
  }
  Bins bins{};
  float coloured = 0.0f;
  int read = 0;
  const int stepX = std::max(1, pixels.width / samplesAcross);
  const int stepY = std::max(1, pixels.height / samplesAcross);
  for (int y = stepY / 2; y < pixels.height; y += stepY) {
    for (int x = stepX / 2; x < pixels.width; x += stepX) {
      const std::size_t at = pixels.offset(x, y);
      ++read;
      if (pixels.rgba[at + 3] < leastAlpha) {
        continue;
      }
      const float red = static_cast<float>(pixels.rgba[at]) / 255.0f;
      const float green = static_cast<float>(pixels.rgba[at + 1]) / 255.0f;
      const float blue = static_cast<float>(pixels.rgba[at + 2]) / 255.0f;
      const float high = std::max({red, green, blue});
      const float chroma = high - std::min({red, green, blue});
      if (chroma < leastChroma) {
        continue;
      }
      coloured += 1.0f;
      // Strong colours count for more than the same area of a dull one.
      const float weight = chroma * chroma;
      const auto bin = std::min(
          static_cast<std::size_t>(hueOf(red, green, blue, high, chroma) * binCount), binCount - 1);
      bins[bin].add(Bin{weight, red * weight, green * weight, blue * weight});
    }
  }
  if (coloured < static_cast<float>(read) * leastShare || coloured == 0.0f) {
    return std::nullopt;
  }
  std::size_t first = 0;
  for (std::size_t i = 1; i < binCount; ++i) {
    if (around(bins, i).weight > around(bins, first).weight) {
      first = i;
    }
  }
  const Bin strongest = around(bins, first);
  Bin next;
  for (std::size_t i = 0; i < binCount; ++i) {
    if (const Bin here = around(bins, i);
        apart(i, first) >= binsApart && here.weight > next.weight) {
      next = here;
    }
  }
  const Colour main = average(strongest);
  return Swatch{main, next.weight >= strongest.weight * secondShare ? average(next) : main};
}

} // namespace gpu2d::image
