#include "gpu2d/ui/layout.hpp"

#include "gpu2d/ui/ground.hpp"
#include "gpu2d/ui/scroll_bar.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <utility>

namespace gpu2d::ui {
namespace {

/// The child's height when it is `width` wide: its fixed one or what it measures.
float heightOf(LayoutContext &context, Widget &child, float width) {
  if (const std::optional<float> fixed = child.fixedHeight()) {
    return context.theme.px(*fixed);
  }
  return child.measure(context, width).height;
}

/// The child's width in a column `width` wide: its fixed one or the whole.
float widthIn(const Theme &theme, const Widget &child, float width) {
  const std::optional<float> fixed = child.fixedWidth();
  return fixed ? std::min(theme.px(*fixed), width) : width;
}

/// A card's shadow, in dp: how far below the card, and how wide its soft edge.
constexpr float shadowDropDp = 8.0f;
constexpr float shadowSoftDp = 30.0f;

/// Between a scroll view's side and its content: the focus ring's whole reach.
float ringRoom(const Theme &theme) {
  return theme.px(theme.shape.focusGap + theme.shape.focusRing);
}

} // namespace

Rect Container::inner(const Theme &theme, const Rect &frame) const noexcept {
  return Rect{frame.x + theme.px(padding_.left), frame.y + theme.px(padding_.top),
              std::max(0.0f, frame.width - padX(theme)),
              std::max(0.0f, frame.height - padY(theme))};
}

float Container::padX(const Theme &theme) const noexcept {
  return theme.px(padding_.left + padding_.right);
}

float Container::padY(const Theme &theme) const noexcept {
  return theme.px(padding_.top + padding_.bottom);
}

float Container::gaps(const Theme &theme) const noexcept {
  return children_.empty() ? 0.0f : theme.px(spacing_) * static_cast<float>(children_.size() - 1);
}

float cardRadius(const Theme &theme) noexcept {
  return theme.px(theme.shape.radius) * 1.25f;
}

void paintCard(const Painter &painter, const Rect &frame) {
  const Theme &theme = painter.theme;
  const float radius = cardRadius(theme);
  painter.canvas.fillSoftRect(
      Rect{frame.x, frame.y + theme.px(shadowDropDp), frame.width, frame.height}, radius,
      theme.px(shadowSoftDp), painter.fade(theme.colours.cardShadow));
  painter.canvas.fillRoundRect(frame, radius, painter.fade(theme.colours.surface));
}

bool Column::joined(const Theme &theme, std::size_t index) const {
  return joins_ && theme.rows == RowLook::Grouped && index > 0 && index < children_.size() &&
         children_[index]->isRow() && children_[index - 1]->isRow();
}

float Column::before(const Theme &theme, std::size_t index) const {
  return index == 0 || joined(theme, index) ? 0.0f : theme.px(spacing_);
}

Size Column::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = std::max(0.0f, maxWidth - padX(theme));
  float height = 0.0f;
  float widest = 0.0f;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    const std::unique_ptr<Widget> &child = children_[i];
    const float childWidth = widthIn(theme, *child, width);
    height += before(theme, i) + heightOf(context, *child, childWidth);
    widest = std::max(widest,
                      child->fixedWidth() ? childWidth : child->measure(context, childWidth).width);
  }
  const Size own = Widget::measure(context, maxWidth);
  return Size{fixedWidth() ? own.width : std::min(maxWidth, widest + padX(theme)),
              fixedHeight() ? own.height : height + padY(theme)};
}

void Column::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  std::vector<float> heights;
  heights.reserve(children_.size());
  float used = 0.0f;
  float weights = 0.0f;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    const std::unique_ptr<Widget> &child = children_[i];
    // A growing child starts from nothing and takes its share of what is left.
    const float height = child->growth() > 0.0f && !child->fixedHeight()
                             ? 0.0f
                             : heightOf(context, *child, widthIn(theme, *child, area.width));
    heights.push_back(height);
    used += before(theme, i) + height;
    weights += child->fixedHeight() ? 0.0f : child->growth();
  }
  const float spare = std::max(0.0f, area.height - used);
  float y = area.y;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    Widget &child = *children_[i];
    float height = heights[i];
    if (weights > 0.0f && !child.fixedHeight()) {
      height += spare * child.growth() / weights;
    }
    y += before(theme, i);
    child.arrange(context, Rect{area.x, y, widthIn(theme, child, area.width), height});
    y += height;
  }
}

void Column::paint(Painter &painter) const {
  if (!joins_ || painter.theme.rows != RowLook::Grouped) {
    paintChildren(painter);
    return;
  }
  const bool onCard = painter.onCard;
  if (!onCard) {
    paintCards(painter);
  }
  for (const std::unique_ptr<Widget> &child : children_) {
    if (intersection(child->frame(), painter.visible).width > 0.0f) {
      painter.onCard = onCard || child->isRow();
      child->paint(painter);
    }
  }
  painter.onCard = onCard;
  paintDividers(painter);
}

void Column::paintCards(Painter &painter) const {
  for (std::size_t first = 0; first < children_.size(); ++first) {
    if (!children_[first]->isRow()) {
      continue;
    }
    std::size_t last = first;
    while (joined(painter.theme, last + 1)) {
      ++last;
    }
    const Rect &top = children_[first]->frame();
    paintCard(painter, Rect{top.x, top.y, top.width, children_[last]->frame().bottom() - top.y});
    first = last;
  }
}

void Column::paintDividers(Painter &painter) const {
  const Theme &theme = painter.theme;
  const float height = std::max(1.0f, theme.px(1.0f));
  const float inset = theme.px(theme.spacing.pad);
  for (std::size_t i = 1; i < children_.size(); ++i) {
    if (!joined(theme, i)) {
      continue;
    }
    const auto focused = [&painter](const Widget &child) {
      return !child.id().empty() && child.id() == painter.focused;
    };
    // The focused row's fill is its edge.
    if (focused(*children_[i - 1]) || focused(*children_[i])) {
      continue;
    }
    const Rect &below = children_[i]->frame();
    const Rect line{below.x + inset, below.y - height * 0.5f,
                    std::max(0.0f, below.width - inset * 2.0f), height};
    if (intersection(line, painter.visible).height > 0.0f) {
      painter.canvas.fillRect(line, painter.fade(theme.colours.divider));
    }
  }
}

void Column::print(PrintContext &context) const {
  context.out.add(joins_);
  Container::print(context);
}

std::vector<float> Row::widths(LayoutContext &context, float width) {
  const Theme &theme = context.theme;
  std::vector<float> widths(children_.size(), 0.0f);
  float used = gaps(theme);
  float weights = 0.0f;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    Widget &child = *children_[i];
    if (const std::optional<float> fixed = child.fixedWidth()) {
      widths[i] = theme.px(*fixed);
    } else if (child.growth() > 0.0f) {
      weights += child.growth();
      continue;
    } else {
      widths[i] = child.measure(context, std::max(0.0f, width - used)).width;
    }
    used += widths[i];
  }
  const float spare = std::max(0.0f, width - used);
  for (std::size_t i = 0; i < children_.size(); ++i) {
    const Widget &child = *children_[i];
    if (weights > 0.0f && !child.fixedWidth() && child.growth() > 0.0f) {
      widths[i] = spare * child.growth() / weights;
    }
  }
  return widths;
}

bool Row::stacked(const Theme &theme, float width) const {
  // Less than half a pixel short is scaling's rounding, not a narrower screen.
  return stackBelowDp_ && width + 0.5f < theme.px(*stackBelowDp_);
}

void Row::arrangeStacked(LayoutContext &context, const Rect &area) {
  const Theme &theme = context.theme;
  const float gap = theme.px(spacing_);
  const auto grows = [](const Widget &child) {
    return child.growth() > 0.0f && !child.fixedHeight();
  };
  std::vector<float> heights(children_.size(), 0.0f);
  const float room = std::max(0.0f, area.height - gaps(theme));
  float kept = 0.0f;
  float all = 0.0f;
  float weights = 0.0f;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    heights[i] = heightOf(context, *children_[i], area.width);
    all += heights[i];
    if (grows(*children_[i])) {
      weights += children_[i]->growth();
    } else {
      kept += heights[i];
    }
  }
  const bool fits = kept <= room;
  float y = area.y;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    Widget &child = *children_[i];
    if (!fits) {
      // Too tall for the row: each child gives up the same share, so every one stays reachable.
      heights[i] *= room / all;
    } else if (grows(child)) {
      heights[i] = (room - kept) * child.growth() / weights;
    }
    child.arrange(context, Rect{area.x, y, area.width, heights[i]});
    y += heights[i] + gap;
  }
}

Size Row::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = std::max(0.0f, maxWidth - padX(theme));
  if (stacked(theme, width)) {
    float height = gaps(theme);
    for (const std::unique_ptr<Widget> &child : children_) {
      height += heightOf(context, *child, width);
    }
    return Size{maxWidth, height + padY(theme)};
  }
  const std::vector<float> sizes = widths(context, width);
  float height = 0.0f;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    height = std::max(height, heightOf(context, *children_[i], sizes[i]));
  }
  const float total = std::accumulate(sizes.begin(), sizes.end(), gaps(theme));
  const Size own = Widget::measure(context, maxWidth);
  return Size{fixedWidth() ? own.width : std::min(maxWidth, total + padX(theme)),
              fixedHeight() ? own.height : height + padY(theme)};
}

void Row::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  if (stacked(theme, area.width)) {
    arrangeStacked(context, area);
    return;
  }
  const std::vector<float> sizes = widths(context, area.width);
  float x = area.x;
  for (std::size_t i = 0; i < children_.size(); ++i) {
    Widget &child = *children_[i];
    float height = area.height;
    float y = area.y;
    if (align_ != Align::Stretch || child.fixedHeight()) {
      height = std::min(area.height, heightOf(context, child, sizes[i]));
      if (align_ == Align::Centre) {
        y += (area.height - height) * 0.5f;
      } else if (align_ == Align::End) {
        y += area.height - height;
      }
    }
    child.arrange(context, Rect{x, y, sizes[i], height});
    x += sizes[i] + theme.px(spacing_);
  }
}

std::vector<float> ButtonRow::widths(LayoutContext &context) const {
  std::vector<float> widths;
  widths.reserve(children_.size());
  for (const std::unique_ptr<Widget> &child : children_) {
    widths.push_back(child->measure(context, std::numeric_limits<float>::max()).width);
  }
  return widths;
}

Size ButtonRow::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = std::max(0.0f, maxWidth - padX(theme));
  const std::vector<float> sizes = widths(context);
  const float total = std::accumulate(sizes.begin(), sizes.end(), gaps(theme));
  const bool beside = total <= width;
  float height = beside ? 0.0f : gaps(theme);
  for (const std::unique_ptr<Widget> &child : children_) {
    const float childHeight = heightOf(context, *child, width);
    height = beside ? std::max(height, childHeight) : height + childHeight;
  }
  return Size{std::min(maxWidth, total + padX(theme)), height + padY(theme)};
}

void ButtonRow::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  const std::vector<float> sizes = widths(context);
  const float total = std::accumulate(sizes.begin(), sizes.end(), gaps(theme));
  const float gap = theme.px(spacing_);
  if (total <= area.width) {
    float x = area.x + area.width - total;
    for (std::size_t i = 0; i < children_.size(); ++i) {
      Widget &child = *children_[i];
      const float height = std::min(area.height, heightOf(context, child, sizes[i]));
      child.arrange(context, Rect{x, area.y + (area.height - height) * 0.5f, sizes[i], height});
      x += sizes[i] + gap;
    }
    return;
  }
  float y = area.y;
  for (const std::unique_ptr<Widget> &child : children_) {
    const float height = heightOf(context, *child, area.width);
    child->arrange(context, Rect{area.x, y, area.width, height});
    y += height + gap;
  }
}

Size Stack::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = std::max(0.0f, maxWidth - padX(theme));
  Size size;
  for (const std::unique_ptr<Widget> &child : children_) {
    const Size measured = child->measure(context, widthIn(theme, *child, width));
    size.width = std::max(size.width, measured.width);
    size.height = std::max(size.height, heightOf(context, *child, widthIn(theme, *child, width)));
  }
  const Size own = Widget::measure(context, maxWidth);
  return Size{fixedWidth() ? own.width : size.width + padX(theme),
              fixedHeight() ? own.height : size.height + padY(theme)};
}

void Stack::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Rect area = inner(context.theme, frame);
  for (const std::unique_ptr<Widget> &child : children_) {
    child->arrange(context, area);
  }
}

Size Grid::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = std::max(0.0f, maxWidth - padX(theme));
  const std::size_t columns = std::max<std::size_t>(columns_, 1);
  const float gap = theme.px(spacing_);
  const float cell = (width - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
  float height = 0.0f;
  for (std::size_t first = 0; first < children_.size(); first += columns) {
    float line = 0.0f;
    for (std::size_t i = first; i < std::min(first + columns, children_.size()); ++i) {
      line = std::max(line, heightOf(context, *children_[i], cell));
    }
    height += line + (first == 0 ? 0.0f : gap);
  }
  return Size{maxWidth, height + padY(theme)};
}

void Grid::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  const std::size_t columns = std::max<std::size_t>(columns_, 1);
  const float gap = theme.px(spacing_);
  const float cell =
      (area.width - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
  float y = area.y;
  for (std::size_t first = 0; first < children_.size(); first += columns) {
    const std::size_t end = std::min(first + columns, children_.size());
    float line = 0.0f;
    for (std::size_t i = first; i < end; ++i) {
      line = std::max(line, heightOf(context, *children_[i], cell));
    }
    for (std::size_t i = first; i < end; ++i) {
      const float x = area.x + static_cast<float>(i - first) * (cell + gap);
      children_[i]->arrange(context, Rect{x, y, cell, line});
    }
    y += line + gap;
  }
}

void Card::paintContents(Painter &painter) const {
  const bool outside = std::exchange(painter.onCard, true);
  Column::paint(painter);
  painter.onCard = outside;
}

void Card::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  if (raised_) {
    painter.canvas.fillRoundRect(frame_, theme.px(theme.shape.radius),
                                 painter.fade(theme.colours.control));
  } else {
    paintCard(painter, frame_);
  }
  paintContents(painter);
}

void Backdrop::paint(Painter &painter) const {
  paintGround(painter.canvas, painter.bled(frame_), Ground::of(painter.theme.colours),
              painter.alpha);
  paintChildren(painter);
}

float Centre::childWidth(LayoutContext &context, float room) {
  float width = context.theme.px(maxWidth_);
  if (widenedFor_ != nullptr) {
    width = std::max(width, widenedFor_->measure(context, std::numeric_limits<float>::max()).width +
                                context.theme.px(widenedBy_));
  }
  return std::max(0.0f, std::min(room, width));
}

Size Centre::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float width = childWidth(context, maxWidth - padX(theme));
  Size size;
  for (const std::unique_ptr<Widget> &child : children_) {
    const Size measured = child->measure(context, width);
    size.width = std::max(size.width, measured.width);
    size.height = std::max(size.height, heightOf(context, *child, width));
  }
  return Size{maxWidth, size.height + padY(theme)};
}

void Centre::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  const float width = childWidth(context, area.width);
  for (const std::unique_ptr<Widget> &child : children_) {
    const float height = child->growth() > 0.0f
                             ? area.height
                             : std::min(area.height, heightOf(context, *child, width));
    child->arrange(context, Rect{area.x + (area.width - width) * 0.5f,
                                 area.y + (area.height - height) * 0.5f, width, height});
  }
}

Size ScrollView::measure(LayoutContext &context, float maxWidth) {
  if (children_.empty()) {
    return Widget::measure(context, maxWidth);
  }
  const float room = ringRoom(context.theme);
  const Size content = children_.front()->measure(context, std::max(0.0f, maxWidth - room * 2.0f));
  const Size own = Widget::measure(context, maxWidth);
  return Size{maxWidth, fixedHeight() ? own.height : content.height};
}

void ScrollView::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const bool shadowed = context.theme.rows == RowLook::Grouped;
  const float soft = shadowed ? context.theme.px(shadowSoftDp) : 0.0f;
  const float drop = shadowed ? context.theme.px(shadowDropDp) : 0.0f;
  sides_ = soft;
  above_ = soft - drop;
  below_ = soft + drop;
  ViewState::Scroll &scroll = context.state.scroll(id());
  if (children_.empty()) {
    scroll.limit = 0.0f;
    limit_ = 0.0f;
    return;
  }
  Widget &content = *children_.front();
  const float room = ringRoom(context.theme);
  float width = std::max(0.0f, frame.width - room * 2.0f);
  float height = heightOf(context, content, width);
  if (height > frame.height) {
    width = std::max(0.0f, width - context.theme.px(scrollBarDp) * scrollBarGutter);
    height = heightOf(context, content, width);
  }
  const bool atEnd =
      followsEnd_ && (scroll.viewport <= 0.0f || scroll.offset.target() >= scroll.limit - 1.0f);
  const bool resized = frame.height != scroll.viewport;
  scroll.shrank = frame.height < scroll.viewport;
  scroll.viewport = frame.height;
  scroll.limit = std::max(0.0f, height - frame.height);
  if (atEnd && resized) {
    scroll.offset.snap(scroll.limit);
  } else if (atEnd) {
    scroll.offset.aim(scroll.limit);
  }
  scroll.offset.aim(std::clamp(scroll.offset.target(), 0.0f, scroll.limit));
  const float offset = std::clamp(
      scroll.offset.step(Timing{context.now, context.theme.motion.scroll}), 0.0f, scroll.limit);
  offset_ = offset;
  limit_ = scroll.limit;
  above_ = std::max(0.0f, above_ - offset_);
  below_ = std::max(0.0f, below_ - (limit_ - offset_));
  content.arrange(context,
                  Rect{frame.x + room, frame.y - offset, width, std::max(height, frame.height)});
}

void ScrollView::paint(Painter &painter) const {
  paintChildren(painter);
  const float width = painter.px(scrollBarDp);
  const Rect track{frame_.right() - width * 2.0f, frame_.y, width, frame_.height};
  paintScrollBar(painter, track, ScrollSpan{frame_.height, offset_, limit_});
}

void Card::print(PrintContext &context) const {
  context.out.add(raised_);
  Column::print(context);
}

void ScrollView::print(PrintContext &context) const {
  context.out.add(offset_);
  context.out.add(limit_);
  Widget::print(context);
}
} // namespace gpu2d::ui
