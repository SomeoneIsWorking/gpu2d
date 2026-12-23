#include "gpu2d/ui/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/text_fit.hpp"

namespace gpu2d::ui {
namespace {

/// A switch's track, in dp.
constexpr float switchWidthDp = 52.0f;
constexpr float switchHeightDp = 30.0f;
/// A slider's track and the number after it, in dp.
constexpr float trackWidthDp = 200.0f;
constexpr float trackHeightDp = 6.0f;
constexpr float knobDp = 22.0f;
constexpr float numberWidthDp = 56.0f;
/// The ring round a held slider's knob: how far it reaches past the knob, in dp, and how strong.
constexpr float haloDp = 6.0f;
constexpr float haloAlpha = 0.35f;
/// A chevron's half height and its stroke, in dp.
constexpr float chevronDp = 6.0f;
constexpr float strokeDp = 2.2f;
/// The share of a row its end may take.
constexpr float trailingShare = 0.45f;
/// An unmeasured bar's moving stretch: its share of the track, and the seconds one sweep takes.
constexpr float sweepShare = 0.3f;
constexpr double sweepSeconds = 1.4;
/// A button's height, in dp.
constexpr float buttonHeightDp = 52.0f;
/// A chip's height and its widest, in dp.
constexpr float chipHeightDp = 26.0f;
constexpr float chipMaxWidthDp = 220.0f;
/// A caret's width, in dp, and the seconds it shows and hides in.
constexpr float caretDp = 2.0f;
/// What a masked field draws for each character.
constexpr std::string_view maskDot = "\xE2\x80\xA2";
constexpr double caretSeconds = 0.5;
/// Glyphs in the hint bar against the hint text size.
constexpr float glyphShare = 1.55f;
/// A chevron pointing `sign` (1 right, -1 left) with its tip at `tipX`.
void chevron(const Painter &painter, float tipX, float centreY, float sign, Colour colour) {
  const float half = painter.px(chevronDp);
  const float stroke = painter.px(strokeDp);
  const Colour ink = painter.fade(colour);
  const Point tip{tipX, centreY};
  const Point top{tipX - sign * half, centreY - half};
  const Point bottom{tipX - sign * half, centreY + half};
  painter.canvas.line(top, tip, stroke, ink);
  painter.canvas.line(tip, bottom, stroke, ink);
  painter.canvas.fillCircle(tip, stroke * 0.5f, ink);
  painter.canvas.fillCircle(top, stroke * 0.5f, ink);
  painter.canvas.fillCircle(bottom, stroke * 0.5f, ink);
}

/// A tick inside `box`.
void tick(const Painter &painter, const Rect &box, Colour colour) {
  const float stroke = painter.px(strokeDp) * 1.2f;
  const Colour ink = painter.fade(colour);
  const Point a{box.x + box.width * 0.15f, box.y + box.height * 0.55f};
  const Point b{box.x + box.width * 0.42f, box.y + box.height * 0.8f};
  const Point c{box.x + box.width * 0.88f, box.y + box.height * 0.22f};
  painter.canvas.line(a, b, stroke, ink);
  painter.canvas.line(b, c, stroke, ink);
  for (const Point p : {a, b, c}) {
    painter.canvas.fillCircle(p, stroke * 0.5f, ink);
  }
}

float rowRadius(const Theme &theme) {
  return theme.px(theme.shape.radius);
}

/// The width a chevron takes in a row's end with its gaps, in pixels.
float chevronZone(const Theme &theme) {
  return theme.px(chevronDp * 2.0f + theme.spacing.gap * 2.0f);
}

/// `text` fitted to an end `end` wide beside `beside` pixels of chevrons, compared as the same sum
/// the end was sized from so a value that set the width is never cut by float rounding.
std::string fittedBeside(Typesetter &typesetter, std::string_view text, float end, float beside,
                         float size) {
  if (typesetter.measure(text, size) + beside <= end) {
    return std::string{text};
  }
  return fitted(typesetter, text, std::max(0.0f, end - beside), size);
}

/// The square an icon before a label takes, its chip's included, and the gap after it.
float markSide(const Theme &theme, const Mark &mark) noexcept {
  return theme.px(theme.type.body) * (mark.chip.a == 0 ? 1.2f : 1.6f);
}
float markRoom(const Theme &theme, const Mark &mark) noexcept {
  return mark ? markSide(theme, mark) + theme.px(theme.spacing.pad) * 0.5f : 0.0f;
}

/// A chip's corner radius and its icon's side, as shares of its own.
constexpr float chipRadiusShare = 0.3f;
constexpr float chipIconShare = 0.6f;
/// How strongly what stands on the focus fill tints a chip, a track or a switch that is off.
constexpr float onFillTint = 0.25f;
constexpr float onFillTrack = 0.4f;
constexpr Colour chipIcon{255, 255, 255, 255};

/// Draws `mark` before a label at `left`, in `ink`; `filled` when it stands on the focus fill.
void paintMark(Painter &painter, const Mark &mark, Point left, Colour ink, bool filled) {
  if (!mark) {
    return;
  }
  const float side = markSide(painter.theme, mark);
  const Rect box{left.x, left.y - side * 0.5f, side, side};
  if (mark.chip.a == 0) {
    mark.paint(painter, box, ink);
    return;
  }
  painter.canvas.fillRoundRect(box, side * chipRadiusShare,
                               painter.fade(filled ? faded(ink, onFillTint) : mark.chip));
  const float inset = side * (1.0f - chipIconShare) * 0.5f;
  mark.paint(painter,
             Rect{box.x + inset, box.y + inset, side * chipIconShare, side * chipIconShare},
             filled ? ink : chipIcon);
}

/// The light a focused tab throws under itself, in dp and as a share of its fill.
constexpr float glowDropDp = 6.0f;
constexpr float glowSoftDp = 22.0f;
constexpr float glowAlpha = 0.33f;

} // namespace

// Label

float Label::sizeDp(const Theme &theme) const noexcept {
  switch (role_) {
  case TextRole::Title:
    return theme.type.title;
  case TextRole::Heading:
    return theme.type.heading;
  case TextRole::Caption:
    return theme.type.caption;
  case TextRole::Body:
    break;
  }
  return theme.type.body;
}

Colour Label::ink(const Theme &theme) const noexcept {
  if (colour_) {
    return *colour_;
  }
  switch (role_) {
  case TextRole::Heading:
    return theme.colours.inkFaint;
  case TextRole::Caption:
    return theme.colours.inkMuted;
  case TextRole::Title:
  case TextRole::Body:
    break;
  }
  return theme.colours.ink;
}

Size Label::measure(LayoutContext &context, float maxWidth) {
  const float size = context.theme.px(sizeDp(context.theme));
  const float line = context.text.lineHeight(size);
  if (!wraps_) {
    return Size{std::min(maxWidth, context.text.measure(text_, size)), line};
  }
  const std::vector<std::string> lines = wrapped(context.text, text_, maxWidth, size);
  float widest = 0.0f;
  for (const std::string &each : lines) {
    widest = std::max(widest, context.text.measure(each, size));
  }
  return Size{widest, line * static_cast<float>(std::max<std::size_t>(lines.size(), 1))};
}

void Label::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const float size = context.theme.px(sizeDp(context.theme));
  lines_ = wraps_ ? wrapped(context.text, text_, frame.width, size)
                  : std::vector<std::string>{fitted(context.text, text_, frame.width, size)};
}

void Label::paint(Painter &painter) const {
  const float size = painter.px(sizeDp(painter.theme));
  const float line = painter.text.lineHeight(size);
  float y = frame_.y;
  for (const std::string &each : lines_) {
    painter.label(each, Point{frame_.x, y + line * 0.5f}, sizeDp(painter.theme),
                  ink(painter.theme));
    y += line;
  }
}

// SectionHeading

Size SectionHeading::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  return Size{maxWidth, theme.px(theme.spacing.section) +
                            context.text.lineHeight(theme.px(theme.type.heading)) +
                            theme.px(theme.spacing.gap)};
}

void SectionHeading::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const float line = painter.text.lineHeight(painter.px(theme.type.heading));
  const float centreY = frame_.bottom() - painter.px(theme.spacing.gap) - line * 0.5f;
  painter.label(text_, Point{frame_.x + painter.px(theme.spacing.pad * 0.5f), centreY},
                theme.type.heading, theme.colours.inkFaint);
}

// Button

Size Button::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float text = context.text.measure(label_, theme.px(theme.type.body));
  const float width =
      fixedWidth() ? theme.px(*fixedWidth()) : text + theme.px(theme.spacing.pad) * 3.0f;
  return Size{std::min(maxWidth, width), theme.px(buttonHeightDp)};
}

float Button::cornerRadius(const Theme & /*theme*/) const {
  return frame_.height * 0.5f;
}

bool Button::act(Action action, ActContext & /*context*/) {
  if (action != Action::Accept) {
    return false;
  }
  if (pressed_) {
    pressed_();
  }
  return true;
}

std::vector<Hint> Button::hints() const {
  return {Hint{{Action::Accept}, label_}};
}

Colour Button::paintFace(const Painter &painter) const {
  const Theme &theme = painter.theme;
  const bool focused = painter.focused == id() && !id().empty();
  Colour fill = focused ? theme.colours.controlFocused : theme.colours.control;
  Colour ink = theme.colours.ink;
  if (kind_ == ButtonKind::Primary) {
    painter.canvas.fillRoundRect(frame_, frame_.height * 0.5f,
                                 painter.fade(theme.focusAcross(frame_)));
    return theme.onFocus();
  }
  if (kind_ == ButtonKind::Danger) {
    fill = theme.colours.danger;
    ink = theme.colours.onAccent;
  }
  painter.canvas.fillRoundRect(frame_, frame_.height * 0.5f, painter.fade(fill));
  if (kind_ == ButtonKind::Normal) {
    painter.canvas.strokeRoundRect(frame_, frame_.height * 0.5f, painter.px(theme.shape.outline),
                                   painter.fade(theme.colours.track));
  }
  return ink;
}

void Button::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const Colour ink = paintFace(painter);
  const float size = painter.px(theme.type.body);
  const std::string shown =
      fitted(painter.text, label_, frame_.width - painter.px(theme.spacing.pad), size);
  const float width = painter.text.measure(shown, size);
  painter.label(shown,
                Point{frame_.x + (frame_.width - width) * 0.5f, frame_.y + frame_.height * 0.5f},
                theme.type.body, ink);
}

// TextField

TextField::~TextField() {
  if (!masked_) {
    return;
  }
  // A password's copy is wiped before its memory goes back.
  volatile char *bytes = text_.data();
  for (std::size_t i = 0; i < text_.size(); ++i) {
    bytes[i] = '\0';
  }
}

std::string TextField::drawn() const {
  if (!masked_) {
    return text_;
  }
  std::string dots;
  for (const char byte : text_) {
    // One dot for each byte that starts a UTF-8 character.
    if ((static_cast<unsigned char>(byte) & 0xC0U) != 0x80U) {
      dots += maskDot;
    }
  }
  return dots;
}

void TextField::edit() {
  if (editing_ || state_ == nullptr) {
    return;
  }
  editing_ = true;
  caret_ = text_.size();
  state_->editing = id();
  state_->caret = caret_;
}

void TextField::change(std::string next, std::size_t at) {
  if (state_ != nullptr) {
    state_->caret = at;
  }
  if (changed_) {
    changed_(std::move(next));
  }
}

Size TextField::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  return Size{maxWidth, theme.px(fixedHeight().value_or(theme.spacing.rowHeight))};
}

void TextField::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  state_ = &context.state;
  editing_ = !id().empty() && context.state.editing == id() && context.state.focused == id();
  caret_ = editing_ ? characterStart(text_, context.state.caret) : text_.size();
  const Theme &theme = context.theme;
  const float room = std::max(0.0f, frame.width - 2.0f * theme.px(theme.spacing.pad));
  labelShown_ = fitted(context.text, label_, room, theme.px(theme.type.caption));
  if (text_.empty()) {
    lineShown_ = fitted(context.text, placeholder_, room, theme.px(theme.type.body));
    caretShown_ = 0;
    return;
  }
  std::size_t at = caret_;
  if (masked_) {
    at = 0;
    for (std::size_t i = 0; i < caret_; i = nextCharacter(text_, i)) {
      at += maskDot.size();
    }
  }
  const float caret = theme.px(caretDp + theme.spacing.gap);
  FittedAt shown = fittedAround(context.text, drawn(), at, std::max(0.0f, room - caret),
                                theme.px(theme.type.body));
  lineShown_ = std::move(shown.text);
  caretShown_ = shown.at;
}

float TextField::cornerRadius(const Theme &theme) const {
  return rowRadius(theme);
}

bool TextField::act(Action action, ActContext &context) {
  switch (action) {
  case Action::Accept:
    edit();
    context.openKeyboard();
    return true;
  case Action::Erase: {
    edit();
    if (caret_ == 0) {
      return true;
    }
    const std::size_t from = characterStart(text_, caret_ - 1);
    std::string next{text_};
    next.erase(from, caret_ - from);
    change(std::move(next), from);
    return true;
  }
  case Action::Left:
  case Action::Right:
    if (!editing_) {
      return false;
    }
    if (state_ != nullptr) {
      state_->caret = action == Action::Left ? (caret_ == 0 ? 0 : characterStart(text_, caret_ - 1))
                                             : nextCharacter(text_, caret_);
    }
    return true;
  case Action::Tertiary:
    if (text_.empty()) {
      return false;
    }
    change({}, 0);
    return true;
  case Action::Submit:
    if (state_ != nullptr) {
      state_->editing.clear();
    }
    if (!submitted_) {
      return false;
    }
    submitted_();
    return true;
  default:
    return false;
  }
}

bool TextField::type(std::string_view typed, ActContext & /*context*/) {
  edit();
  if (typed.empty() || typed.size() > limit_ - std::min(limit_, text_.size())) {
    return true;
  }
  std::string next{text_};
  next.insert(caret_, typed);
  change(std::move(next), caret_ + typed.size());
  return true;
}

bool TextField::paste(std::string_view text, ActContext &context) {
  constexpr std::string_view space = " \t\r\n\f\v";
  const std::size_t from = text.find_first_not_of(space);
  if (from == std::string_view::npos) {
    return false;
  }
  std::string_view line = text.substr(from);
  line = line.substr(0, line.find_first_of("\r\n"));
  line = line.substr(0, line.find_last_not_of(space) + 1);
  if (!pasted_) {
    return type(line, context);
  }
  edit();
  pasted_(std::string{line});
  return true;
}

bool TextField::context(Point /*at*/, ActContext &context) {
  return paste(context.clipboard(), context);
}

std::vector<Hint> TextField::hints() const {
  std::vector<Hint> hints{Hint{{Action::Accept}, "Type"}};
  if (submitted_) {
    hints.push_back(Hint{{Action::Submit}, verb_});
  }
  if (!text_.empty()) {
    hints.push_back(Hint{{Action::Tertiary}, "Clear"});
  }
  return hints;
}

void TextField::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const bool focused = painter.focused == id() && !id().empty();
  painter.canvas.fillRoundRect(
      frame_, rowRadius(theme),
      painter.fade(focused ? theme.colours.controlFocused : theme.colours.control));
  painter.canvas.strokeRoundRect(
      frame_, rowRadius(theme), painter.px(theme.shape.outline),
      painter.fade(focused ? theme.colours.accent : theme.colours.track));
  const float x = frame_.x + painter.px(theme.spacing.pad);
  const float label = painter.text.lineHeight(painter.px(theme.type.caption));
  const float line = painter.text.lineHeight(painter.px(theme.type.body));
  const float gap = painter.px(2.0f);
  const float top = frame_.y + (frame_.height - (label + gap + line)) * 0.5f;
  painter.label(labelShown_, Point{x, top + label * 0.5f}, theme.type.caption,
                theme.colours.inkMuted);
  const float lineY = top + label + gap + line * 0.5f;
  painter.label(lineShown_, Point{x, lineY}, theme.type.body,
                text_.empty() ? theme.colours.inkFaint : theme.colours.ink);
  const bool shown = std::fmod(painter.now, 2.0 * caretSeconds) < caretSeconds;
  if (focused && shown) {
    const float after =
        text_.empty() ? 0.0f
                      : painter.text.measure(std::string_view{lineShown_}.substr(0, caretShown_),
                                             painter.px(theme.type.body));
    const float caretX = x + after + painter.px(1.0f);
    painter.canvas.fillRect(Rect{caretX, lineY - line * 0.5f, painter.px(caretDp), line},
                            painter.fade(theme.accentInk()));
  }
}

// Item

Size Item::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  if (fixedHeight() || text_.subtitle.empty()) {
    return Size{maxWidth, theme.px(fixedHeight().value_or(theme.spacing.compactRowHeight))};
  }
  const float inner = maxWidth - 2.0f * theme.px(theme.spacing.pad);
  const float size = theme.px(theme.type.caption);
  const float room = wordsRoom(context, inner, trailingWidth(context, inner));
  const bool second = context.text.measure(text_.subtitle, size) > room;
  return Size{maxWidth,
              theme.px(theme.spacing.rowHeight) + (second ? context.text.lineHeight(size) : 0.0f)};
}

float Item::chipWidth(LayoutContext &context, float room) const {
  const Theme &theme = context.theme;
  const float widest = std::min(theme.px(chipMaxWidthDp), room * 0.5f);
  const float inset = theme.px(theme.spacing.gap * 1.5f);
  const float size = theme.px(theme.type.caption);
  const std::string shown =
      fitted(context.text, chip_, std::max(0.0f, widest - 2.0f * inset), size);
  return context.text.measure(shown, size) + 2.0f * inset;
}

float Item::wordsRoom(LayoutContext &context, float width, float end) const {
  const Theme &theme = context.theme;
  const float endGap = end > 0.0f ? theme.px(theme.spacing.pad) : 0.0f;
  const float room = std::max(0.0f, width - end - endGap - leadRoom(theme));
  return chip_.empty()
             ? room
             : std::max(0.0f, room - chipWidth(context, room) - theme.px(theme.spacing.gap * 2.0f));
}

float Item::trailingWidth(LayoutContext &context, float width) {
  const Theme &theme = context.theme;
  float wanted = 0.0f;
  if (marked_) {
    wanted = theme.px(theme.type.value) * 1.2f;
  } else if (!value_.empty()) {
    wanted = context.text.measure(value_, theme.px(theme.type.value));
    if (button_) {
      wanted += theme.px(theme.spacing.pad) * 2.0f;
    }
  }
  if (opens_) {
    wanted += chevronZone(theme);
  }
  return std::min(wanted, endRoom(context, width));
}

float Item::endRoom(LayoutContext &context, float width) const {
  const Theme &theme = context.theme;
  const float share = width * trailingShare;
  if (!chip_.empty()) {
    return share;
  }
  const float words = std::max(context.text.measure(text_.title, theme.px(theme.type.body)),
                               context.text.measure(text_.subtitle, theme.px(theme.type.caption)));
  return std::max(share, width - words - leadRoom(theme) - theme.px(theme.spacing.pad));
}

float Item::leadRoom(const Theme &theme) const noexcept {
  return markRoom(theme, leading_);
}

void Item::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const float pad = theme.px(theme.spacing.pad);
  const float inner = frame.width - 2.0f * pad;
  const float end = trailingWidth(context, inner);
  const float endGap = end > 0.0f ? theme.px(theme.spacing.pad) : 0.0f;
  trailing_ = Rect{frame.right() - pad - end, frame.y, end, frame.height};
  const float room = wordsRoom(context, inner, end);
  chipBox_ = Rect{};
  chipShown_.clear();
  if (!chip_.empty()) {
    const float size = theme.px(theme.type.caption);
    const float inset = theme.px(theme.spacing.gap * 1.5f);
    const float width = chipWidth(context, std::max(0.0f, inner - end - endGap - leadRoom(theme)));
    chipShown_ = fitted(context.text, chip_, width - 2.0f * inset, size);
    const float height = theme.px(chipHeightDp);
    const float right =
        end > 0.0f ? trailing_.x - theme.px(theme.spacing.gap * 2.0f) : frame.right() - pad;
    chipBox_ = Rect{right - width, frame.y + (frame.height - height) * 0.5f, width, height};
  }
  // Compared as the sum an end sized from the title was, so float rounding never cuts that title.
  const float title = context.text.measure(text_.title, theme.px(theme.type.body));
  titleShown_ = chip_.empty() && inner - leadRoom(theme) - title - endGap >= end
                    ? text_.title
                    : fitted(context.text, text_.title, room, theme.px(theme.type.body));
  const float caption = theme.px(theme.type.caption);
  subtitleShown_ = fitted(context.text, text_.subtitle, room, caption);
  subtitleRest_.clear();
  if (!fixedHeight() && context.text.measure(text_.subtitle, caption) > room) {
    const std::vector<std::string> lines = wrapped(context.text, text_.subtitle, room, caption);
    if (lines.size() > 1) {
      std::string rest = lines[1];
      for (std::size_t i = 2; i < lines.size(); ++i) {
        rest += " " + lines[i];
      }
      subtitleShown_ = lines.front();
      subtitleRest_ = fitted(context.text, rest, room, caption);
    }
  }
  valueShown_ = fittedBeside(context.text, value_, end, opens_ ? chevronZone(theme) : 0.0f,
                             theme.px(theme.type.value));
}

bool Item::focusable() const {
  return !disabled_ && static_cast<bool>(pressed_);
}

float Item::cornerRadius(const Theme &theme) const {
  return rowRadius(theme);
}

bool Item::act(Action action, ActContext &context) {
  if (action != Action::Accept || !pressed_ || disabled_) {
    return actExtra(action);
  }
  if (confirm_) {
    context.push(confirm(confirm_->question, confirm_->detail, confirm_->verb, pressed_));
    return true;
  }
  pressed_();
  return true;
}

bool Item::actExtra(Action action) {
  if (disabled_) {
    return false;
  }
  const auto extra = std::ranges::find(extras_, action, &Extra::key);
  if (extra == extras_.end() || !extra->action) {
    return false;
  }
  extra->action();
  return true;
}

void Item::addExtraHints(std::vector<Hint> &hints) const {
  if (disabled_) {
    return;
  }
  for (const Extra &extra : extras_) {
    hints.push_back(Hint{{extra.key}, extra.verb});
  }
}

std::vector<Hint> Item::hints() const {
  if (!pressed_ || disabled_) {
    return {};
  }
  std::vector<Hint> hints{Hint{{Action::Accept}, verb_}};
  addExtraHints(hints);
  return hints;
}

void Item::paintTrailing(Painter &painter, const Rect &area) const {
  const Theme &theme = painter.theme;
  const bool filled = focusedIn(painter) && theme.fillsFocus();
  const Colour ink = theme.rowInk(filled).value;
  const float centreY = area.y + area.height * 0.5f;
  float right = area.right();
  if (opens_) {
    chevron(painter, right - painter.px(chevronDp * 0.5f), centreY, 1.0f, ink);
    right -= painter.px(chevronDp * 2.0f + theme.spacing.gap * 2.0f);
  }
  if (marked_) {
    const float box = painter.px(theme.type.value);
    tick(painter, Rect{right - box, centreY - box * 0.5f, box, box},
         filled ? ink : theme.accentInk());
    return;
  }
  if (button_ && !valueShown_.empty()) {
    const float pad = painter.px(theme.spacing.pad);
    const float height = std::min(area.height, painter.px(theme.type.value) * 2.2f);
    const float width =
        painter.text.measure(valueShown_, painter.px(theme.type.value)) + pad * 2.0f;
    const Rect pill{right - width, centreY - height * 0.5f, width, height};
    const PillLook look = theme.pill(filled);
    painter.canvas.fillRoundRect(pill, height * 0.5f, painter.fade(look.fill));
    painter.labelEndingAt(valueShown_, Point{right - pad, centreY}, theme.type.value, look.words);
    return;
  }
  painter.labelEndingAt(valueShown_, Point{right, centreY}, theme.type.value, ink);
}

void Item::paintGround(const Painter &painter, bool focused) const {
  const Theme &theme = painter.theme;
  if (!theme.fillsFocus()) {
    painter.canvas.fillRoundRect(
        frame_, rowRadius(theme),
        painter.fade(focused ? theme.colours.controlFocused : theme.colours.control));
    return;
  }
  if (!focused) {
    if (!painter.onCard) {
      painter.canvas.fillRoundRect(frame_, rowRadius(theme), painter.fade(theme.colours.control));
    }
    return;
  }
  // Inside its card's edge, its corners round the same centres.
  const float gap = theme.px(theme.shape.focusGap);
  const Rect fill{frame_.x + gap, frame_.y + gap, frame_.width - gap * 2.0f,
                  frame_.height - gap * 2.0f};
  painter.canvas.fillRoundRect(fill, cardRadius(theme) - gap,
                               painter.fade(theme.focusAcross(fill)));
}

void Item::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const bool focused = focusedIn(painter);
  const RowInk ink = theme.rowInk(focused);
  const float alpha = painter.alpha;
  if (disabled_) {
    painter.alpha *= 0.5f;
  }
  paintGround(painter, focused);
  const float left = frame_.x + painter.px(theme.spacing.pad);
  const float centreY = frame_.y + frame_.height * 0.5f;
  paintMark(painter, leading_, Point{left, centreY}, ink.words, focused && theme.fillsFocus());
  const float x = left + leadRoom(theme);
  if (subtitleShown_.empty()) {
    painter.label(titleShown_, Point{x, centreY}, theme.type.body, ink.words);
  } else {
    const float title = painter.text.lineHeight(painter.px(theme.type.body));
    const float subtitle = painter.text.lineHeight(painter.px(theme.type.caption));
    const float gap = painter.px(2.0f);
    const float lines = subtitleRest_.empty() ? 1.0f : 2.0f;
    const float top = centreY - (title + gap + subtitle * lines) * 0.5f;
    painter.label(titleShown_, Point{x, top + title * 0.5f}, theme.type.body, ink.words);
    painter.label(subtitleShown_, Point{x, top + title + gap + subtitle * 0.5f}, theme.type.caption,
                  ink.detail);
    painter.label(subtitleRest_, Point{x, top + title + gap + subtitle * 1.5f}, theme.type.caption,
                  ink.detail);
  }
  if (!chipShown_.empty()) {
    const float radius = chipBox_.height * 0.5f;
    const bool filled = focused && theme.fillsFocus();
    const PillLook look = theme.pill(filled);
    if (chipStrong_) {
      painter.canvas.fillRoundRect(chipBox_, radius, painter.fade(look.fill));
    } else {
      painter.canvas.strokeRoundRect(chipBox_, radius, painter.px(theme.shape.outline),
                                     painter.fade(filled ? ink.words : theme.colours.inkFaint));
    }
    const float width = painter.text.measure(chipShown_, painter.px(theme.type.caption));
    painter.label(
        chipShown_,
        Point{chipBox_.x + (chipBox_.width - width) * 0.5f, chipBox_.y + chipBox_.height * 0.5f},
        theme.type.caption, chipStrong_ ? look.words : ink.detail);
  }
  if (trailing_.width > 0.0f) {
    paintTrailing(painter, trailing_);
  }
  painter.alpha = alpha;
}

// Toggle

float Toggle::trailingWidth(LayoutContext &context, float /*width*/) {
  return context.theme.px(switchWidthDp);
}

bool Toggle::act(Action action, ActContext & /*context*/) {
  if (action != Action::Accept || !interactive()) {
    return actExtra(action);
  }
  on_ = !on_;
  if (changed_) {
    changed_(on_);
  }
  return true;
}

std::vector<Hint> Toggle::hints() const {
  std::vector<Hint> hints{Hint{{Action::Accept}, on_ ? "Turn off" : "Turn on"}};
  addExtraHints(hints);
  return hints;
}

void Toggle::paintTrailing(Painter &painter, const Rect &area) const {
  const Theme &theme = painter.theme;
  const float height = painter.px(switchHeightDp);
  const Rect track{area.right() - painter.px(switchWidthDp), area.y + (area.height - height) * 0.5f,
                   painter.px(switchWidthDp), height};
  const bool filled = focusedIn(painter) && theme.fillsFocus();
  Colour knobColour = theme.colours.onAccent;
  if (filled) {
    // On the focus fill a switch is drawn in what stands on it, its knob cut out when on.
    const Colour ink = theme.onFocus();
    knobColour = on_ ? theme.focusAcross(track).to : ink;
    painter.canvas.fillRoundRect(track, height * 0.5f,
                                 painter.fade(on_ ? ink : faded(ink, onFillTrack)));
  } else if (on_) {
    painter.canvas.fillRoundRect(track, height * 0.5f, painter.fade(theme.accentAcross(track)));
  } else {
    painter.canvas.fillRoundRect(track, height * 0.5f, painter.fade(theme.colours.track));
  }
  const float inset = painter.px(3.0f);
  const float knob = height * 0.5f - inset;
  const float centreX = on_ ? track.right() - inset - knob : track.x + inset + knob;
  painter.canvas.fillCircle(Point{centreX, track.y + height * 0.5f}, knob,
                            painter.fade(knobColour));
}

// Choice

float Choice::trailingWidth(LayoutContext &context, float width) {
  const Theme &theme = context.theme;
  float widest = 0.0f;
  for (const std::string &option : options_) {
    widest = std::max(widest, context.text.measure(option, theme.px(theme.type.value)));
  }
  const float chevron = chevronZone(theme);
  const float end = std::min(widest + chevron, endRoom(context, width));
  shown_ = chosen_ < options_.size() ? fittedBeside(context.text, options_[chosen_], end, chevron,
                                                    theme.px(theme.type.value))
                                     : std::string{};
  return end;
}

void Choice::openList(ActContext &context) {
  context.push(std::make_unique<ChoiceList>(
      text().title, listed_.size() == options_.size() ? listed_ : options_, chosen_, changed_));
}

bool Choice::act(Action action, ActContext &context) {
  if (!focusable()) {
    return false;
  }
  switch (action) {
  case Action::Accept:
    openList(context);
    return true;
  default:
    return actExtra(action);
  }
}

bool Choice::press(Point /*at*/, ActContext &context) {
  if (!focusable()) {
    return false;
  }
  openList(context);
  return true;
}

std::vector<Hint> Choice::hints() const {
  std::vector<Hint> hints{Hint{{Action::Accept}, "Choose"}};
  addExtraHints(hints);
  return hints;
}

void Choice::paintTrailing(Painter &painter, const Rect &area) const {
  const Theme &theme = painter.theme;
  const float centreY = area.y + area.height * 0.5f;
  const bool focused = focusedIn(painter);
  const Colour ink =
      focused && !theme.fillsFocus() ? theme.colours.ink : theme.rowInk(focused).value;
  // A opens the options as a list, so the row ends in the chevron of a row that opens something.
  chevron(painter, area.right() - painter.px(chevronDp * 0.5f), centreY, 1.0f, ink);
  const float size = painter.px(theme.type.value);
  const float width = painter.text.measure(shown_, size);
  const float right = area.right() - chevronZone(theme);
  painter.label(shown_, Point{right - width, centreY}, theme.type.value, ink);
}

// Slider

float Slider::trailingWidth(LayoutContext &context, float width) {
  const Theme &theme = context.theme;
  return std::min(theme.px(trackWidthDp + numberWidthDp), endRoom(context, width));
}

Rect Slider::track(const Theme &theme) const noexcept {
  const Rect &area = trailing();
  const float knob = theme.px(knobDp) * 0.5f;
  const float width = std::max(0.0f, area.width - theme.px(numberWidthDp) - 2.0f * knob);
  return Rect{area.x + knob, area.y + (area.height - theme.px(trackHeightDp)) * 0.5f, width,
              theme.px(trackHeightDp)};
}

void Slider::set(int level, ActContext &context) {
  const int next = std::clamp(level, range_.low, range_.high);
  if (next == level_) {
    return;
  }
  level_ = next;
  context.sound(Sound::Move);
  if (changed_) {
    changed_(level_);
  }
}

void Slider::arrange(LayoutContext &context, const Rect &frame) {
  Item::arrange(context, frame);
  state_ = &context.state;
  adjusting_ = !id().empty() && context.state.adjusting == id() && context.state.focused == id();
}

void Slider::begin() {
  if (adjusting_ || state_ == nullptr) {
    return;
  }
  adjusting_ = true;
  state_->adjusting = id();
}

void Slider::end() {
  adjusting_ = false;
  if (state_ != nullptr) {
    state_->adjusting.clear();
  }
}

bool Slider::act(Action action, ActContext &context) {
  if (!interactive()) {
    return false;
  }
  switch (action) {
  case Action::Accept:
    if (adjusting_) {
      end();
    } else {
      begin();
    }
    return true;
  case Action::Back:
    // Back ends adjusting as A does, keeping the level: on a pad B is how a player leaves it.
    if (!adjusting_) {
      return false;
    }
    end();
    context.sound(Sound::Back);
    return true;
  case Action::Left:
  case Action::Right:
    if (!adjusting_) {
      return false;
    }
    set(level_ + (action == Action::Left ? -range_.step : range_.step), context);
    return true;
  default:
    return actExtra(action);
  }
}

bool Slider::press(Point at, ActContext &context) {
  if (!interactive()) {
    return false;
  }
  const Rect line = track(context.theme());
  const float slack = context.theme().px(knobDp);
  if (line.width <= 0.0f || at.x < line.x - slack || at.x > line.right() + slack) {
    if (adjusting_) {
      end();
    } else {
      begin();
    }
    return true;
  }
  begin();
  setAt(at, context);
  return true;
}

bool Slider::takesDrag(Point by) const {
  return interactive() && std::abs(by.x) > std::abs(by.y);
}

void Slider::drag(Point at, Point /*by*/, ActContext &context) {
  if (track(context.theme()).width > 0.0f) {
    setAt(at, context);
  }
}

void Slider::setAt(Point at, ActContext &context) {
  const Rect line = track(context.theme());
  const float t = std::clamp((at.x - line.x) / line.width, 0.0f, 1.0f);
  const float span = static_cast<float>(range_.high - range_.low);
  const int steps = std::max(range_.step, 1);
  const int raw = range_.low + static_cast<int>(std::lround(t * span));
  set(range_.low + (raw - range_.low + steps / 2) / steps * steps, context);
}

std::vector<Hint> Slider::hints() const {
  if (adjusting_) {
    return {Hint{{Action::Left, Action::Right}, "Adjust"}, Hint{{Action::Accept}, "Done"},
            Hint{{Action::Back}, "Done"}};
  }
  std::vector<Hint> hints{Hint{{Action::Accept}, "Adjust"}};
  addExtraHints(hints);
  return hints;
}

std::string Slider::shown() const {
  return written_ ? written_(level_) : std::to_string(level_) + unit_;
}

void Slider::paintTrailing(Painter &painter, const Rect &area) const {
  const Theme &theme = painter.theme;
  const bool focused = focusedIn(painter);
  const bool filled = focused && theme.fillsFocus();
  const Rect line = track(theme);
  const float span = static_cast<float>(std::max(range_.high - range_.low, 1));
  const float t = static_cast<float>(level_ - range_.low) / span;
  const float round = line.height * 0.5f;
  const Rect reached{line.x, line.y, line.width * t, line.height};
  const Colour ink = theme.onFocus();
  const Gradient fill = filled ? Gradient::across(line, ink, ink) : theme.accentAcross(reached);
  painter.canvas.fillRoundRect(
      line, round, painter.fade(filled ? faded(ink, onFillTrack) : theme.colours.track));
  painter.canvas.fillRoundRect(reached, round, painter.fade(fill));
  const Point knob{line.x + line.width * t, line.y + line.height * 0.5f};
  const float radius = painter.px(knobDp) * 0.5f;
  if (adjusting_) {
    // Held: a halo round the knob and the number in the accent.
    painter.canvas.fillCircle(knob, radius + painter.px(haloDp),
                              painter.fade(faded(fill.to, haloAlpha)));
  }
  // Grouped rows show the knob once it can be taken: focused, or under a finger.
  if (!theme.fillsFocus() || focused || painter.touch) {
    painter.canvas.fillCircle(knob, radius, painter.fade(fill.to));
    painter.canvas.fillCircle(
        knob, radius - painter.px(3.0f),
        painter.fade(filled ? theme.focusAcross(line).to : theme.colours.onAccent));
  }
  Colour number = theme.rowInk(focused).words;
  if (adjusting_ && !filled) {
    number = theme.accentInk();
  }
  painter.labelEndingAt(shown(), Point{area.right(), area.y + area.height * 0.5f}, theme.type.value,
                        number);
}

// CardButton

float CardButton::cornerRadius(const Theme &theme) const {
  return rowRadius(theme);
}

bool CardButton::act(Action action, ActContext & /*context*/) {
  if (action != Action::Accept || !pressed_) {
    return false;
  }
  pressed_();
  return true;
}

std::vector<Hint> CardButton::hints() const {
  if (!pressed_) {
    return {};
  }
  return {Hint{{Action::Accept}, verb_}};
}

void CardButton::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const bool focused = painter.focused == id() && !id().empty();
  painter.canvas.fillRoundRect(
      frame_, rowRadius(theme),
      painter.fade(focused ? theme.colours.controlFocused : theme.colours.control));
  paintChildren(painter);
  if (!marked_) {
    return;
  }
  const float badge = painter.px(theme.type.value) * 1.6f;
  const float inset = painter.px(theme.spacing.gap);
  const Rect box{frame_.right() - inset - badge, frame_.y + inset, badge, badge};
  painter.canvas.fillRoundRect(box, badge * 0.5f, painter.fade(theme.focusAcross(box)));
  const float margin = badge * 0.22f;
  tick(painter, Rect{box.x + margin, box.y + margin, badge - 2.0f * margin, badge - 2.0f * margin},
       theme.onFocus());
}

// Progress

Size Progress::measure(LayoutContext &context, float maxWidth) {
  return Size{maxWidth, context.theme.px(fixedHeight().value_or(trackHeightDp))};
}

void Progress::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const float radius = frame_.height * 0.5f;
  painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.colours.track));
  if (!fraction_) {
    const float stretch = frame_.width * sweepShare;
    const double lap = std::fmod(painter.now, sweepSeconds) / sweepSeconds;
    const float from = frame_.x - stretch + static_cast<float>(lap) * (frame_.width + stretch);
    const float left = std::max(from, frame_.x);
    const float right = std::min(from + stretch, frame_.right());
    if (right - left > 0.0f) {
      painter.canvas.fillRoundRect(Rect{left, frame_.y, right - left, frame_.height}, radius,
                                   painter.fade(theme.accentAcross(frame_)));
    }
    return;
  }
  const float filled = std::clamp(*fraction_, 0.0f, 1.0f);
  if (filled > 0.0f) {
    painter.canvas.fillRoundRect(
        Rect{frame_.x, frame_.y, std::max(frame_.height, frame_.width * filled), frame_.height},
        radius, painter.fade(theme.accentAcross(frame_)));
  }
}

// Tabs

namespace {

/// One tab: focusing it chooses it; A goes on into what it shows.
class TabButton : public Widget {
public:
  TabButton(std::string id, Tabs::Tab tab, bool chosen, Orientation orientation,
            std::function<void()> choose)
      : Widget{std::move(id)}, label_{std::move(tab.label)}, mark_{std::move(tab.mark)},
        chosen_{chosen}, orientation_{orientation}, choose_{std::move(choose)} {
  }
  [[nodiscard]] Size measure(LayoutContext &context, float maxWidth) override {
    const Theme &theme = context.theme;
    const float width =
        orientation_ == Orientation::Vertical ? maxWidth : std::min(maxWidth, wholeWidth(context));
    return Size{width, theme.px(theme.spacing.compactRowHeight)};
  }
  void arrange(LayoutContext &context, const Rect &frame) override {
    frame_ = frame;
    const Theme &theme = context.theme;
    // Compared with the measured width itself: subtracting the padding back loses float precision.
    if (frame.width >= wholeWidth(context)) {
      shown_ = label_;
      return;
    }
    shown_ = fitted(context.text, label_,
                    frame.width - theme.px(theme.spacing.pad) * 2.0f - markRoom(theme, mark_),
                    theme.px(theme.type.body));
  }
  [[nodiscard]] bool focusable() const override {
    return true;
  }
  [[nodiscard]] float cornerRadius(const Theme &theme) const override {
    return rowRadius(theme);
  }
  [[nodiscard]] bool drawsFocus(const Theme &theme) const override {
    return theme.fillsFocus();
  }
  void focused(ActContext & /*context*/) override {
    if (!chosen_ && choose_) {
      choose_();
    }
  }
  bool act(Action action, ActContext &context) override {
    if (action != Action::Accept) {
      return false;
    }
    // A goes on into what the tab shows, the way a direction would.
    context.perform(orientation_ == Orientation::Vertical ? Action::Right : Action::Down);
    return true;
  }
  [[nodiscard]] std::vector<Hint> hints() const override {
    return {Hint{{Action::Accept}, "Open"}};
  }
  void paint(Painter &painter) const override {
    const Theme &theme = painter.theme;
    const bool focused = painter.focused == id();
    const bool filled = focused && theme.fillsFocus();
    paintGround(painter, focused);
    const float centreY = frame_.y + frame_.height * 0.5f;
    Colour ink = theme.colours.ink;
    if (filled) {
      ink = theme.onFocus();
    } else if (!chosen_ && !focused && mark_.chip.a == 0) {
      ink = theme.colours.inkMuted;
    }
    if (orientation_ == Orientation::Vertical) {
      const float left = frame_.x + painter.px(theme.spacing.pad);
      paintMark(painter, mark_, Point{left, centreY}, ink, filled);
      painter.label(shown_, Point{left + markRoom(theme, mark_), centreY}, theme.type.body, ink);
      if (chosen_ && !theme.fillsFocus()) {
        const float bar = painter.px(4.0f);
        const float height = frame_.height * 0.4f;
        painter.canvas.fillRoundRect(
            Rect{frame_.x + painter.px(5.0f), centreY - height * 0.5f, bar, height}, bar * 0.5f,
            painter.fade(theme.colours.accent));
      }
      return;
    }
    const float width =
        painter.text.measure(shown_, painter.px(theme.type.body)) + markRoom(theme, mark_);
    const float left = frame_.x + (frame_.width - width) * 0.5f;
    paintMark(painter, mark_, Point{left, centreY}, ink, filled);
    painter.label(shown_, Point{left + markRoom(theme, mark_), centreY}, theme.type.body, ink);
  }
  void print(PrintContext &context) const override {
    context.out.add(std::string_view{shown_});
    context.out.add(chosen_);
    context.out.add(orientation_);
    context.out.add(static_cast<bool>(mark_));
    context.out.add(mark_.identity);
    context.out.add(mark_.chip);
    Widget::print(context);
  }

private:
  void paintGround(const Painter &painter, bool focused) const {
    const Theme &theme = painter.theme;
    const float radius = rowRadius(theme);
    if (focused && theme.fillsFocus()) {
      const Gradient fill = theme.focusAcross(frame_);
      painter.canvas.fillSoftRect(
          Rect{frame_.x, frame_.y + painter.px(glowDropDp), frame_.width, frame_.height}, radius,
          painter.px(glowSoftDp), painter.fade(faded(fill.to, glowAlpha)));
      painter.canvas.fillRoundRect(frame_, radius, painter.fade(fill));
      return;
    }
    if (focused) {
      painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.colours.controlFocused));
    } else if (chosen_) {
      painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.colours.selected));
    } else if (!theme.fillsFocus()) {
      painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.colours.control));
    }
  }
  [[nodiscard]] float wholeWidth(LayoutContext &context) const {
    const Theme &theme = context.theme;
    return context.text.measure(label_, theme.px(theme.type.body)) +
           theme.px(theme.spacing.pad) * 2.0f + markRoom(theme, mark_);
  }

  std::string label_;
  Mark mark_;
  bool chosen_;
  Orientation orientation_;
  std::function<void()> choose_;
  std::string shown_;
};

} // namespace

Tabs::Tabs(std::string id, std::vector<Tab> tabs, std::size_t chosen,
           std::function<void(std::size_t)> chose, Orientation orientation)
    : Container{std::move(id)}, tabs_{std::move(tabs)},
      chosen_{std::min(chosen, tabs_.empty() ? 0 : tabs_.size() - 1)}, chose_{std::move(chose)},
      orientation_{orientation} {
  for (std::size_t i = 0; i < tabs_.size(); ++i) {
    adopt(std::make_unique<TabButton>(tabId(tabs_[i].key), tabs_[i], i == chosen_, orientation_,
                                      [this, i] {
                                        chosen_ = i;
                                        if (chose_) {
                                          chose_(i);
                                        }
                                      }));
  }
}

std::string Tabs::tabId(std::string_view key) const {
  return id() + "/" + std::string{key};
}

std::optional<std::string> Tabs::step(int step) {
  if (tabs_.empty()) {
    return std::nullopt;
  }
  const auto last = static_cast<long>(tabs_.size()) - 1;
  const auto next = static_cast<std::size_t>(
      std::clamp(static_cast<long>(chosen_) + static_cast<long>(step), 0L, last));
  if (next == chosen_) {
    return std::nullopt;
  }
  chosen_ = next;
  if (chose_) {
    chose_(next);
  }
  return tabId(tabs_[next].key);
}

std::optional<Rect> Tabs::clip() const {
  if (!overflows_) {
    return std::nullopt;
  }
  return frame_;
}

std::optional<std::string> Tabs::preferredFocus() const {
  if (tabs_.empty()) {
    return std::nullopt;
  }
  return tabId(tabs_[chosen_].key);
}

Size Tabs::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float gap = theme.px(spacing_);
  if (orientation_ == Orientation::Vertical) {
    float height = 0.0f;
    for (const std::unique_ptr<Widget> &tab : children_) {
      height += tab->measure(context, maxWidth - padX(theme)).height;
    }
    return Size{maxWidth, height + gaps(theme) + padY(theme)};
  }
  float width = 0.0f;
  float height = 0.0f;
  for (const std::unique_ptr<Widget> &tab : children_) {
    const Size size = tab->measure(context, maxWidth);
    width += size.width;
    height = std::max(height, size.height);
  }
  return Size{std::min(maxWidth, width + gap * static_cast<float>(children_.size()) + padX(theme)),
              height + padY(theme)};
}

void Tabs::arrange(LayoutContext &context, const Rect &frame) {
  frame_ = frame;
  const Theme &theme = context.theme;
  const Rect area = inner(theme, frame);
  float at = orientation_ == Orientation::Vertical ? area.y : area.x;
  overflows_ = false;
  if (orientation_ == Orientation::Horizontal && !children_.empty()) {
    // The strip scrolls so the chosen tab stands whole inside the frame.
    float total = 0.0f;
    float chosenStart = 0.0f;
    float chosenEnd = 0.0f;
    for (std::size_t i = 0; i < children_.size(); ++i) {
      const float width = children_[i]->measure(context, area.width).width;
      if (i == chosen_) {
        chosenStart = total;
        chosenEnd = total + width;
      }
      total += width + (i + 1 < children_.size() ? theme.px(spacing_) : 0.0f);
    }
    overflows_ = total > area.width + 0.5f;
    ViewState::Scroll &scroll = context.state.scroll(id());
    scroll.viewport = area.width;
    scroll.limit = std::max(0.0f, total - area.width);
    float target = std::clamp(scroll.offset.target(), 0.0f, scroll.limit);
    const float margin = theme.px(theme.spacing.pad);
    if (chosenStart - margin < target) {
      target = std::max(0.0f, chosenStart - margin);
    } else if (chosenEnd + margin > target + area.width) {
      target = std::min(scroll.limit, chosenEnd + margin - area.width);
    }
    scroll.offset.aim(overflows_ ? target : 0.0f);
    at -= std::clamp(scroll.offset.step(Timing{context.now, theme.motion.scroll}), 0.0f,
                     scroll.limit);
  }
  for (const std::unique_ptr<Widget> &tab : children_) {
    const Size size = tab->measure(context, area.width);
    if (orientation_ == Orientation::Vertical) {
      tab->arrange(context, Rect{area.x, at, area.width, size.height});
      at += size.height + theme.px(spacing_);
    } else {
      tab->arrange(context, Rect{at, area.y, size.width, area.height});
      at += size.width + theme.px(spacing_);
    }
  }
}

// List

List::List(std::string id, float spacingDp) : ScrollView{std::move(id)} {
  rows_ = &content<Column>();
  rows_->join().space(spacingDp);
}

// HintBar

namespace {

/// Whether `keys` step one way then the other: Left and Right, or the previous and next tab.
bool stepsPair(const std::vector<Action> &keys) {
  return keys.size() == 2 && ((keys[0] == Action::Left && keys[1] == Action::Right) ||
                              (keys[0] == Action::PreviousTab && keys[1] == Action::NextTab));
}

} // namespace

Size HintBar::measure(LayoutContext &context, float maxWidth) {
  const Theme &theme = context.theme;
  const float height = context.touch ? theme.spacing.touchTarget + 2.0f * theme.spacing.gap
                                     : theme.spacing.hintBarHeight;
  return Size{maxWidth, theme.px(std::max(theme.spacing.hintBarHeight, height))};
}

void HintBar::show(std::vector<Hint> hints, const Theme &theme, Typesetter &text, Prompts &prompts,
                   bool touch) {
  placed_.clear();
  touch_ = touch;
  const float size = theme.px(theme.type.hint);
  const float glyph = size * glyphShare;
  const float gap = theme.px(theme.spacing.gap);
  const float between = touch ? gap * 1.5f : theme.px(theme.spacing.pad * 1.5f);
  const float pad = theme.px(theme.spacing.pad);
  // A finger's margin either side of the glyph and label.
  const float inset = touch ? theme.px(theme.spacing.pad * 0.75f) : 0.0f;
  const float tall = touch ? theme.px(theme.spacing.touchTarget) : glyph + 2.0f * gap;
  const float centreY = frame_.y + frame_.height * 0.5f;
  std::vector<Placed> start;
  std::vector<Placed> end;
  for (Hint &hint : hints) {
    Placed placed;
    // A finger steps a pair with the chevrons either side of the label, not the pad's buttons.
    placed.arrows = touch && stepsPair(hint.keys);
    float width = inset;
    for (const Action key : hint.keys) {
      if (placed.arrows && key == hint.keys.back()) {
        break;
      }
      const float wide = placed.arrows ? glyph : prompts.width(key, glyph);
      placed.glyphs.push_back(Rect{width, centreY - glyph * 0.5f, wide, glyph});
      width += wide + gap * 0.5f;
    }
    placed.labelX = width + gap * 0.5f;
    width = placed.labelX + text.measure(hint.label, size);
    if (placed.arrows) {
      placed.glyphs.push_back(Rect{width + gap * 0.5f, centreY - glyph * 0.5f, glyph, glyph});
      width += gap * 0.5f + glyph;
    }
    width += inset;
    placed.whole = Rect{0.0f, centreY - tall * 0.5f, std::max(width, tall), tall};
    // A short hint sits in the middle of its finger-wide target.
    const float centring = (placed.whole.width - width) * 0.5f;
    for (Rect &box : placed.glyphs) {
      box.x += centring;
    }
    placed.labelX += centring;
    const bool back = std::ranges::find(hint.keys, Action::Back) != hint.keys.end();
    placed.hint = std::move(hint);
    (back ? start : end).push_back(std::move(placed));
  }
  const auto shift = [](Placed &placed, float x) {
    for (Rect &box : placed.glyphs) {
      box.x += x;
    }
    placed.labelX += x;
    placed.whole.x += x;
  };
  float x = frame_.x + pad;
  for (Placed &placed : start) {
    shift(placed, x);
    x += placed.whole.width + between;
    placed_.push_back(std::move(placed));
  }
  // A bar too narrow for every prompt drops the last ones, the screen's own, first.
  const float room = frame_.right() - pad - x;
  float needed = 0.0f;
  for (const Placed &placed : end) {
    needed += placed.whole.width + between;
  }
  while (!end.empty() && needed - between > room) {
    needed -= end.back().whole.width + between;
    end.pop_back();
  }
  x = frame_.right() - pad;
  for (auto placed = end.rbegin(); placed != end.rend(); ++placed) {
    x -= placed->whole.width;
    shift(*placed, x);
    x -= between;
    placed_.push_back(std::move(*placed));
  }
}

std::vector<Hint> HintBar::shown() const {
  std::vector<Hint> hints;
  hints.reserve(placed_.size());
  for (const Placed &placed : placed_) {
    hints.push_back(placed.hint);
  }
  return hints;
}

bool HintBar::press(Point at, ActContext &context) {
  for (const Placed &placed : placed_) {
    if (!contains(placed.whole, at) || placed.hint.keys.empty()) {
      continue;
    }
    // The key whose glyph is nearest the tap: either chevron of a pair.
    const auto away = [&at](const Rect &box) {
      return std::abs(box.x + box.width * 0.5f - at.x);
    };
    std::size_t nearest = 0;
    for (std::size_t i = 1; i < placed.glyphs.size(); ++i) {
      if (away(placed.glyphs[i]) < away(placed.glyphs[nearest])) {
        nearest = i;
      }
    }
    context.perform(placed.hint.keys[std::min(nearest, placed.hint.keys.size() - 1)]);
    return true;
  }
  return false;
}

void HintBar::paint(Painter &painter) const {
  const Theme &theme = painter.theme;
  const Colour words = touch_ ? theme.colours.ink : theme.colours.inkMuted;
  const Colour ink = painter.fade(words);
  const float centreY = frame_.y + frame_.height * 0.5f;
  for (const Placed &placed : placed_) {
    for (std::size_t i = 0; i < placed.glyphs.size(); ++i) {
      const Rect &box = placed.glyphs[i];
      if (placed.arrows) {
        const float sign = i == 0 ? -1.0f : 1.0f;
        chevron(painter, box.x + box.width * 0.5f + sign * painter.px(chevronDp) * 0.5f, centreY,
                sign, words);
      } else {
        painter.prompts.draw(painter.canvas, placed.hint.keys[i], box, ink);
      }
    }
    painter.label(placed.hint.label, Point{placed.labelX, centreY}, theme.type.hint, words);
  }
}

// Toast

void Toast::show(std::string text, bool error, double now, double seconds) {
  text_ = std::move(text);
  error_ = error;
  shown_ = now;
  until_ = now + seconds;
}

void Toast::clear() noexcept {
  text_.clear();
}

bool Toast::visible(double now) const noexcept {
  return !text_.empty() && now < until_;
}

void Toast::paint(Painter &painter, const Rect &area) const {
  if (!visible(painter.now)) {
    return;
  }
  const Theme &theme = painter.theme;
  const double fade = static_cast<double>(theme.motion.toast) / 1000.0;
  const auto look = static_cast<float>(
      std::clamp(std::min(painter.now - shown_, until_ - painter.now) / fade, 0.0, 1.0));
  const float size = painter.px(theme.type.toast);
  const float padX = painter.px(theme.spacing.pad * 1.3f);
  const float padY = painter.px(theme.spacing.pad * 0.7f);
  const float room = std::max(0.0f, area.width - 4.0f * padX);
  const std::string shown = fitted(painter.text, text_, room, size);
  const float width = painter.text.measure(shown, size) + 2.0f * padX;
  const float height = painter.text.lineHeight(size) + 2.0f * padY;
  const float rise = painter.px(12.0f) * (1.0f - easeOut(look));
  const Rect box{area.x + (area.width - width) * 0.5f, area.bottom() - height + rise, width,
                 height};
  const float alpha = painter.alpha;
  painter.alpha *= look;
  painter.canvas.fillRoundRect(
      box, height * 0.5f, painter.fade(error_ ? theme.colours.toastError : theme.colours.toast));
  painter.label(shown, Point{box.x + padX, box.y + height * 0.5f}, theme.type.toast,
                theme.colours.onToast);
  painter.alpha = alpha;
}

// Printing: what each widget's paint reads, beside its frame and children.

void Label::print(PrintContext &context) const {
  context.out.add(role_);
  context.out.add(colour_);
  for (const std::string &line : lines_) {
    context.out.add(std::string_view{line});
  }
  Widget::print(context);
}

void SectionHeading::print(PrintContext &context) const {
  context.out.add(std::string_view{text_});
  Widget::print(context);
}

void Button::print(PrintContext &context) const {
  context.out.add(std::string_view{label_});
  context.out.add(kind_);
  Widget::print(context);
}

void TextField::print(PrintContext &context) const {
  context.out.add(std::string_view{labelShown_});
  context.out.add(std::string_view{lineShown_});
  context.out.add(text_.empty());
  context.out.add(caretShown_);
  const bool focused = context.focused == id() && !id().empty();
  context.out.add(focused && std::fmod(context.now, 2.0 * caretSeconds) < caretSeconds);
  Widget::print(context);
}

void Item::print(PrintContext &context) const {
  for (const std::string *shown :
       {&titleShown_, &subtitleShown_, &subtitleRest_, &valueShown_, &chipShown_}) {
    context.out.add(std::string_view{*shown});
  }
  context.out.add(chipBox_);
  context.out.add(trailing_);
  for (const bool flag :
       {chipStrong_, opens_, marked_, button_, disabled_, static_cast<bool>(leading_)}) {
    context.out.add(flag);
  }
  context.out.add(leading_.identity);
  context.out.add(leading_.chip);
  Widget::print(context);
}

void Toggle::print(PrintContext &context) const {
  context.out.add(on_);
  Item::print(context);
}

void Choice::print(PrintContext &context) const {
  context.out.add(std::string_view{shown_});
  Item::print(context);
}

void Slider::print(PrintContext &context) const {
  context.out.add(level_);
  context.out.add(range_);
  context.out.add(std::string_view{shown()});
  context.out.add(adjusting_);
  Item::print(context);
}

void CardButton::print(PrintContext &context) const {
  context.out.add(marked_);
  Card::print(context);
}

void Progress::print(PrintContext &context) const {
  context.out.add(fraction_);
  // Without a measure the stretch sweeps on, so every frame differs.
  if (!fraction_) {
    context.out.add(context.now);
  }
  Widget::print(context);
}

void HintBar::print(PrintContext &context) const {
  context.out.add(touch_);
  for (const Placed &placed : placed_) {
    context.out.add(std::string_view{placed.hint.label});
    for (const Action key : placed.hint.keys) {
      context.out.add(key);
    }
    for (const Rect &glyph : placed.glyphs) {
      context.out.add(glyph);
    }
    context.out.add(placed.labelX);
    context.out.add(placed.arrows);
  }
  Widget::print(context);
}
} // namespace gpu2d::ui
