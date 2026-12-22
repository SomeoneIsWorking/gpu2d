#include "gpu2d/ui/widget.hpp"

#include <algorithm>
#include <cmath>
#include <typeinfo>

namespace gpu2d::ui {

const ViewState::Scroll *ViewState::findScroll(const std::string &id) const {
  const auto found = scrolls_.find(id);
  return found == scrolls_.end() ? nullptr : &found->second;
}

void ViewState::print(Fingerprint &out) const {
  out.add(std::string_view{focused});
  out.add(focusFromPointer);
  out.add(std::string_view{hovered});
  out.add(std::string_view{editing});
  out.add(caret);
  out.add(std::string_view{adjusting});
  for (const auto &[id, scroll] : scrolls_) {
    out.add(std::string_view{id});
    out.add(scroll.offset.value());
    out.add(scroll.offset.target());
    out.add(scroll.limit);
    out.add(scroll.viewport);
  }
}

bool ViewState::settled() const noexcept {
  return std::ranges::all_of(scrolls_, [](const auto &entry) {
    return entry.second.offset.settled();
  });
}

Rect bled(const Rect &area, const Rect &window, const Insets &safe) noexcept {
  const auto on = [](float edge, float line) {
    return std::abs(edge - line) < 0.5f;
  };
  const float left = on(area.x, window.x + safe.left) ? window.x : area.x;
  const float top = on(area.y, window.y + safe.top) ? window.y : area.y;
  const float right = on(area.right(), window.right() - safe.right) ? window.right() : area.right();
  const float bottom =
      on(area.bottom(), window.bottom() - safe.bottom) ? window.bottom() : area.bottom();
  return Rect{left, top, right - left, bottom - top};
}

void Painter::label(std::string_view words, Point start, float sizeDp, Colour colour) const {
  if (words.empty()) {
    return;
  }
  text.drawCentred(canvas, words, start, px(sizeDp), fade(colour));
}

float Painter::labelEndingAt(std::string_view words, Point end, float sizeDp, Colour colour) const {
  const float left = end.x - text.measure(words, px(sizeDp));
  label(words, Point{left, end.y}, sizeDp, colour);
  return left;
}

Size Widget::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  return Size{fixedWidth_ ? theme.px(*fixedWidth_) : maxWidth,
              fixedHeight_ ? theme.px(*fixedHeight_) : 0.0f};
}

void Widget::arrange(LayoutContext & /*context*/, const Rect &frame) {
  frame_ = frame;
}

float Widget::cornerRadius(const Theme &theme) const {
  return theme.px(theme.shape.smallRadius);
}

bool Widget::act(Action /*action*/, ActContext & /*context*/) {
  return false;
}

bool Widget::press(Point /*at*/, ActContext &context) {
  return act(Action::Accept, context);
}

void Widget::paint(Painter &painter) const {
  paintChildren(painter);
}

void Widget::print(PrintContext &context) const {
  context.out.add(typeid(*this).hash_code());
  context.out.add(std::string_view{id_});
  context.out.add(frame_);
  for (const std::unique_ptr<Widget> &child : children_) {
    child->print(context);
  }
}

void Widget::paintChildren(Painter &painter) const {
  const std::optional<Rect> area = clip();
  const Rect outer = painter.visible;
  if (area) {
    painter.canvas.pushClip(*area);
    painter.visible = intersection(outer, *area);
  }
  for (const std::unique_ptr<Widget> &child : children_) {
    if (intersection(child->frame(), painter.visible).width <= 0.0f) {
      continue;
    }
    child->paint(painter);
  }
  if (area) {
    painter.canvas.popClip();
    painter.visible = outer;
  }
}

bool contains(const Rect &rect, Point point) noexcept {
  return point.x >= rect.x && point.x < rect.right() && point.y >= rect.y &&
         point.y < rect.bottom();
}

Rect intersection(const Rect &a, const Rect &b) noexcept {
  const float left = std::max(a.x, b.x);
  const float top = std::max(a.y, b.y);
  const float right = std::min(a.right(), b.right());
  const float bottom = std::min(a.bottom(), b.bottom());
  if (right <= left || bottom <= top) {
    return Rect{left, top, 0.0f, 0.0f};
  }
  return Rect{left, top, right - left, bottom - top};
}

} // namespace gpu2d::ui
