#include "gpu2d/ui/scroll_bar.hpp"

#include <algorithm>

namespace gpu2d::ui {

Rect scrollThumb(const Rect &track, const ScrollSpan &span, float minLength) noexcept {
  if (span.limit <= 0.0f || span.shown <= 0.0f) {
    return {};
  }
  const bool across = track.width > track.height;
  const float along = across ? track.width : track.height;
  const float length =
      std::min(std::max(along * span.shown / (span.shown + span.limit), minLength), along);
  const float start = (along - length) * std::clamp(span.offset / span.limit, 0.0f, 1.0f);
  return across ? Rect{track.x + start, track.y, length, track.height}
                : Rect{track.x, track.y + start, track.width, length};
}

void paintScrollBar(Painter &painter, const Rect &track, const ScrollSpan &span) {
  const Rect thumb = scrollThumb(track, span, painter.px(scrollBarMinDp));
  if (thumb.width <= 0.0f || thumb.height <= 0.0f) {
    return;
  }
  const float radius = std::min(thumb.width, thumb.height) * 0.5f;
  painter.canvas.fillRoundRect(thumb, radius, painter.fade(painter.theme.colours.inkFaint));
}

} // namespace gpu2d::ui
