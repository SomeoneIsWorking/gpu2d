// theme — the tokens every widget paints with: colours, corner radii, outline and focus ring
// widths, spacing, type sizes and motion lengths. Lengths are in dp; `scale` is the pixels per dp
// the interface size sets. The app supplies every value.
#pragma once

#include <cstdint>

#include "gpu2d/geometry.hpp"

namespace gpu2d::ui {

/// A colour the app leaves out; its token says what stands in for it.
inline constexpr Colour none{0, 0, 0, 0};

struct Palette {
  /// Behind a screen.
  Colour ground{};
  /// A pane or card that rows sit on.
  Colour surface{};
  /// A row, button or tab at rest.
  Colour control{};
  /// A focused row, button or tab.
  Colour controlFocused{};
  /// A tab that is chosen but not focused.
  Colour selected{};
  Colour ink{};
  /// Subtitles and values.
  Colour inkMuted{};
  /// Section headings and what cannot be pressed.
  Colour inkFaint{};
  /// A switch that is on, a slider's fill, a primary button.
  Colour accent{};
  /// Text and knobs on `accent`.
  Colour onAccent{};
  /// A switch that is off, a slider's track.
  Colour track{};
  Colour focusRing{};
  /// Over the screens under a dialog.
  Colour scrim{};
  Colour toast{};
  Colour toastError{};
  Colour onToast{};
  /// A button that throws something away.
  Colour danger{};
  /// Where `accent` runs to from left to right; none keeps it flat.
  Colour accentEnd{none};
  /// The fill words stand on: a primary button, a tick's badge, a focused row that is filled. It
  /// runs from `focusFill` to `focusFillEnd`, with `onFocus` on it; none is `accent` and
  /// `onAccent`.
  Colour focusFill{none};
  Colour focusFillEnd{none};
  Colour onFocus{none};
  /// The accent as words: values, ticks, buttons in a row. None leaves values `inkMuted` and
  /// the rest on `accent`.
  Colour accentInk{none};
  /// The line between rows on a card.
  Colour divider{none};
  /// Under a card.
  Colour cardShadow{none};
  /// Over `ground` from its top left and bottom right corners.
  Colour washStart{none};
  Colour washEnd{none};
};

struct Spacing {
  /// Between rows of a list.
  float gap{6.0f};
  /// Inside a row or card, and around a pane.
  float pad{18.0f};
  /// Above a section heading.
  float section{22.0f};
  float rowHeight{68.0f};
  float compactRowHeight{52.0f};
  float sidebarWidth{280.0f};
  /// The widest a column of rows grows.
  float contentWidth{900.0f};
  float hintBarHeight{60.0f};
  float dialogWidth{560.0f};
  /// The least a control a finger presses measures across.
  float touchTarget{48.0f};
  /// How far a press moves before it is a drag.
  float touchSlop{8.0f};
};

struct Shape {
  float radius{16.0f};
  float smallRadius{10.0f};
  float outline{1.5f};
  float focusRing{3.0f};
  /// Between a widget's edge and its focus ring.
  float focusGap{3.0f};
};

/// Ems in dp.
struct TypeScale {
  float title{30.0f};
  float heading{14.0f};
  float body{19.0f};
  float caption{15.0f};
  float value{17.0f};
  float hint{16.0f};
  float toast{18.0f};
};

/// How rows show their edges and their focus.
enum class RowLook : std::uint32_t {
  /// Each on a fill of its own; the focused one lighter, in the ring.
  Separate,
  /// Flat on their card with lines between; the focused one filled with `focusFill`.
  Grouped,
};

/// What a row's words are drawn in.
struct RowInk {
  Colour words;
  Colour detail;
  Colour value;
};

/// A small filled shape with a word on it.
struct PillLook {
  Colour fill;
  Colour words;
};

/// Lengths in milliseconds.
struct Motion {
  float screen{220.0f};
  float scroll{110.0f};
  float focus{70.0f};
  float toast{200.0f};
  /// How long a still press is held before it asks for the menu of what it is on.
  float longPress{400.0f};
  /// How long a released drag carries a scroll on at the speed it was let go.
  float fling{250.0f};
};

struct Theme {
  Palette colours;
  Spacing spacing;
  Shape shape;
  TypeScale type;
  Motion motion;
  RowLook rows{RowLook::Separate};
  /// Pixels per dp.
  float scale{1.0f};

  [[nodiscard]] float px(float dp) const noexcept {
    return dp * scale;
  }
  /// Whether a focused row is filled with `focusFill` rather than ringed.
  [[nodiscard]] bool fillsFocus() const noexcept {
    return rows == RowLook::Grouped;
  }
  /// `accent` and the focus fill across `area`.
  [[nodiscard]] Gradient accentAcross(const Rect &area) const noexcept;
  [[nodiscard]] Gradient focusAcross(const Rect &area) const noexcept;
  /// What is drawn on the focus fill.
  [[nodiscard]] Colour onFocus() const noexcept;
  /// The accent where it is words or a thin mark.
  [[nodiscard]] Colour accentInk() const noexcept;
  [[nodiscard]] RowInk rowInk(bool focused) const noexcept;
  /// A word on a fill in a row, as a button's; `focused` when that row is filled.
  [[nodiscard]] PillLook pill(bool focused) const noexcept;
};

/// `colour` with its alpha multiplied by `alpha`.
[[nodiscard]] Colour faded(Colour colour, float alpha) noexcept;
[[nodiscard]] Gradient faded(Gradient gradient, float alpha) noexcept;

/// The colour `t` of the way from `from` to `to`.
[[nodiscard]] Colour mix(Colour from, Colour to, float t) noexcept;

} // namespace gpu2d::ui
