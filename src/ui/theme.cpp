#include "gpu2d/ui/theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gpu2d::ui {
namespace {

std::uint8_t channel(float value) noexcept {
  return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L));
}

/// `colour`, or `other` when the app left it out.
Colour orElse(Colour colour, Colour other) noexcept {
  return colour.a == 0 ? other : colour;
}

/// How strongly the accent's ink tints a word's own fill.
constexpr float pillTint = 0.13f;

} // namespace

Gradient Theme::accentAcross(const Rect &area) const noexcept {
  return Gradient::across(area, colours.accent, orElse(colours.accentEnd, colours.accent));
}

Gradient Theme::focusAcross(const Rect &area) const noexcept {
  if (colours.focusFill.a == 0) {
    return accentAcross(area);
  }
  return Gradient::across(area, colours.focusFill, orElse(colours.focusFillEnd, colours.focusFill));
}

Colour Theme::onFocus() const noexcept {
  return orElse(colours.onFocus, colours.onAccent);
}

Colour Theme::accentInk() const noexcept {
  return orElse(colours.accentInk, colours.accent);
}

RowInk Theme::rowInk(bool focused) const noexcept {
  if (focused && fillsFocus()) {
    return RowInk{onFocus(), onFocus(), onFocus()};
  }
  return RowInk{colours.ink, colours.inkMuted, orElse(colours.accentInk, colours.inkMuted)};
}

PillLook Theme::pill(bool focused) const noexcept {
  if (focused && fillsFocus()) {
    return PillLook{onFocus(), orElse(colours.focusFill, colours.accent)};
  }
  if (colours.accentInk.a == 0) {
    return PillLook{colours.accent, colours.onAccent};
  }
  return PillLook{faded(colours.accentInk, pillTint), colours.accentInk};
}

Colour faded(Colour colour, float alpha) noexcept {
  colour.a = channel(static_cast<float>(colour.a) * std::clamp(alpha, 0.0f, 1.0f));
  return colour;
}

Gradient faded(Gradient gradient, float alpha) noexcept {
  gradient.from = faded(gradient.from, alpha);
  gradient.to = faded(gradient.to, alpha);
  return gradient;
}

Colour mix(Colour from, Colour to, float t) noexcept {
  const float u = std::clamp(t, 0.0f, 1.0f);
  const auto lerp = [u](std::uint8_t a, std::uint8_t b) {
    return channel(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * u);
  };
  return Colour{lerp(from.r, to.r), lerp(from.g, to.g), lerp(from.b, to.b), lerp(from.a, to.a)};
}

} // namespace gpu2d::ui
