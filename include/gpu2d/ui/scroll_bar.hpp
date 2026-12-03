#pragma once

#include "gpu2d/geometry.hpp"
#include "gpu2d/ui/widget.hpp"

namespace gpu2d::ui {

/// A scroll bar's width and its shortest length, in dp.
inline constexpr float scrollBarDp = 4.0f;
inline constexpr float scrollBarMinDp = 32.0f;
/// The bar with a bar's width either side of it, in bar widths.
inline constexpr float scrollBarGutter = 3.0f;

/// How far a view is scrolled: what it shows, where it stands and the furthest it goes, all in
/// one unit (pixels, or items for a list stepped an item at a time).
struct ScrollSpan {
  float shown{};
  float offset{};
  float limit{};
};

/// The thumb in `track` for `span`, along the track's long side; empty when nothing scrolls.
[[nodiscard]] Rect scrollThumb(const Rect &track, const ScrollSpan &span, float minLength) noexcept;
/// Draws the thumb for `span` in `track`, nothing when nothing scrolls.
void paintScrollBar(Painter &painter, const Rect &track, const ScrollSpan &span);

} // namespace gpu2d::ui
