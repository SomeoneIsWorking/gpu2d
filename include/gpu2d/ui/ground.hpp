// ground — what a screen stands on: a colour, or one running down into another, with a soft wash
// from the top left and the bottom right corner.
#pragma once

#include "gpu2d/canvas.hpp"
#include "gpu2d/ui/theme.hpp"

namespace gpu2d::ui {

struct Ground {
  Colour top;
  Colour bottom;
  /// Transparent for none.
  Colour washStart{none};
  Colour washEnd{none};

  /// The palette's: its ground, flat, under its wash.
  [[nodiscard]] static Ground of(const Palette &colours) noexcept;
  /// The colour `x` and `y` of the way across and down.
  [[nodiscard]] Colour at(float x, float y) const noexcept;
};

/// Fills `area` with `ground` in one pass over its pixels.
void paintGround(Canvas &canvas, const Rect &area, const Ground &ground, float alpha);

} // namespace gpu2d::ui
