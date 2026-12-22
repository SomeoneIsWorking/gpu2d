// geometry — the canvas's points, rectangles, colours and gradients, in target pixels with y down.
#pragma once

#include <cstdint>

namespace gpu2d {

struct Point {
  float x{};
  float y{};
};

struct Rect {
  float x{};
  float y{};
  float width{};
  float height{};

  [[nodiscard]] float right() const noexcept {
    return x + width;
  }
  [[nodiscard]] float bottom() const noexcept {
    return y + height;
  }
};

/// Straight (not premultiplied) 8-bit sRGB colour.
struct Colour {
  std::uint8_t r{};
  std::uint8_t g{};
  std::uint8_t b{};
  std::uint8_t a{255};
};

/// A colour running from `from` at `start` to `to` at `end`, in drawing coordinates, and flat past
/// both.
struct Gradient {
  Colour from;
  Colour to;
  Point start;
  Point end;

  /// Left to right across `rect`.
  [[nodiscard]] static Gradient across(const Rect &rect, Colour from, Colour to) noexcept {
    return Gradient{from, to, Point{rect.x, rect.y}, Point{rect.right(), rect.y}};
  }
};

} // namespace gpu2d
