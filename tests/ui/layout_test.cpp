// Layout, text fitting and spatial focus through their public headers, with the fake face.
#include <cstdio>
#include <string>
#include <vector>

#include "../check.hpp"
#include "fakes.hpp"
#include "gpu2d/ui/focus.hpp"
#include "gpu2d/ui/ground.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/scroll_bar.hpp"
#include "gpu2d/ui/text_fit.hpp"
#include "gpu2d/ui/widgets.hpp"

namespace {

using namespace gpu2d;
using test::expect;
using test::near;

struct Layout {
  test::FakeText text;
  ui::Theme theme;
  ui::ViewState state;
  ui::LayoutContext context{theme, text, state, 0.0};
};

/// Whether `text` is whole UTF-8: no sequence cut short.
bool wholeUtf8(const std::string &text) {
  std::size_t i = 0;
  while (i < text.size()) {
    const auto lead = static_cast<unsigned char>(text[i]);
    std::size_t length = 1;
    if ((lead & 0xE0U) == 0xC0U) {
      length = 2;
    } else if ((lead & 0xF0U) == 0xE0U) {
      length = 3;
    } else if ((lead & 0xF8U) == 0xF0U) {
      length = 4;
    } else if ((lead & 0xC0U) == 0x80U) {
      return false;
    }
    if (i + length > text.size()) {
      return false;
    }
    for (std::size_t k = 1; k < length; ++k) {
      if ((static_cast<unsigned char>(text[i + k]) & 0xC0U) != 0x80U) {
        return false;
      }
    }
    i += length;
  }
  return true;
}

void fittingKeepsCharactersWhole() {
  test::FakeText text;
  // "é" and "✓" are two and three bytes; every cut point is tried.
  const std::string words = "Pok\xC3\xA9mon \xE2\x9C\x93 tr\xC3\xA8s long";
  expect(ui::fitted(text, words, 1000.0f, 10.0f) == words, "words that fit are left whole");
  for (int room = 0; room < 105; ++room) {
    const std::string cut = ui::fitted(text, words, static_cast<float>(room), 10.0f);
    expect(wholeUtf8(cut), "a cut never splits a character");
    expect(cut.ends_with("\xE2\x80\xA6"), "a cut ends in an ellipsis");
  }
  const std::string cut = ui::fitted(text, words, 50.0f, 10.0f);
  expect(text.measure(cut, 10.0f) <= 50.0f, "a cut fits its room");
  expect(ui::characterStart(words, 4) == 3, "the boundary before a continuation byte");

  const std::vector<std::string> lines = ui::wrapped(text, "one two three four", 50.0f, 10.0f);
  expect(lines.size() == 2 && lines[0] == "one two" && lines[1] == "three four",
         "wrapping breaks at spaces within the room");
  const std::vector<std::string> paragraphs = ui::wrapped(text, "one two\n\nthree", 50.0f, 10.0f);
  expect(paragraphs == std::vector<std::string>{"one two", "", "three"},
         "a line break starts a line, and an empty line between paragraphs is kept");
  // A stand-in measures bytes or characters; three characters fit here in either case.
  const std::string_view kana = "\u30BC\u30EB\u30C0\u306E\u4F1D\u8AAC";
  const float three = text.measure(kana.substr(0, 9), 10.0f);
  expect(ui::broken(text, kana, three, 10.0f) ==
             std::vector<std::string_view>{kana.substr(0, 9), kana.substr(9)},
         "Chinese and Japanese break between characters");
  const std::string_view comma = "\u30BC\u30EB\u30C0\u3001\u4F1D";
  expect(ui::broken(text, comma, three, 10.0f) ==
             std::vector<std::string_view>{comma.substr(0, 6), comma.substr(6)},
         "a closing mark starts no line");
}

void columnStacksAndSharesSpareRoom() {
  Layout layout;
  ui::Column column;
  column.pad(ui::Insets::all(10.0f)).space(4.0f);
  ui::Widget &top = column.add<ui::Spacer>(0.0f).fixHeight(30.0f);
  ui::Widget &one = column.add<ui::Spacer>(1.0f);
  ui::Widget &three = column.add<ui::Spacer>(3.0f);
  column.arrange(layout.context, Rect{0.0f, 0.0f, 200.0f, 158.0f});
  near(top.frame().y, 10.0f, "padding above the first child");
  near(top.frame().width, 180.0f, "children span the width inside the padding");
  near(one.frame().y, 44.0f, "spacing between children");
  // 138 inside, 30 fixed, two gaps of 4: 100 to share 1:3.
  near(one.frame().height, 25.0f, "one share of the spare room");
  near(three.frame().height, 75.0f, "three shares of the spare room");
  near(three.frame().bottom(), 148.0f, "the last child ends at the padding");
}

void groupedRowsMeet() {
  Layout layout;
  const auto heights = [&layout] {
    ui::List list{"list", 10.0f};
    list.rows().add<ui::Item>("a", ui::Item::Text{"A", ""});
    list.rows().add<ui::Item>("b", ui::Item::Text{"B", ""});
    list.rows().add<ui::SectionHeading>("More");
    list.rows().add<ui::Item>("c", ui::Item::Text{"C", ""});
    const float height = list.measure(layout.context, 400.0f).height;
    list.arrange(layout.context, Rect{0.0f, 0.0f, 400.0f, 800.0f});
    const auto rows = list.rows().children();
    return std::vector<float>{rows[1]->frame().y - rows[0]->frame().bottom(),
                              rows[2]->frame().y - rows[1]->frame().bottom(), height};
  };
  const std::vector<float> apart = heights();
  near(apart[0], 10.0f, "separate rows keep the list's gap");
  layout.theme.rows = ui::RowLook::Grouped;
  const std::vector<float> joined = heights();
  near(joined[0], 0.0f, "grouped rows meet");
  near(joined[1], 10.0f, "a heading keeps the gap");
  near(apart[2] - joined[2], 10.0f, "the list measures what it lays out");
  const ui::Item row{"row", ui::Item::Text{"A", ""}};
  expect(row.drawsFocus(layout.theme), "a grouped row fills its focus, with no ring");
  layout.theme.rows = ui::RowLook::Separate;
  expect(!row.drawsFocus(layout.theme), "a separate one takes the ring");
}

bool same(Colour a, Colour b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

void leftOutColoursFallBack() {
  ui::Theme theme;
  theme.colours.accent = Colour{10, 20, 30, 255};
  theme.colours.onAccent = Colour{250, 250, 250, 255};
  theme.colours.inkMuted = Colour{90, 90, 90, 255};
  const Rect box{0.0f, 0.0f, 10.0f, 10.0f};
  expect(same(theme.accentAcross(box).to, theme.colours.accent), "an accent alone is flat");
  expect(same(theme.focusAcross(box).from, theme.colours.accent) &&
             same(theme.onFocus(), theme.colours.onAccent),
         "words' fill is the accent");
  expect(same(theme.rowInk(true).value, theme.colours.inkMuted), "values stay muted");
  expect(same(theme.pill(false).fill, theme.colours.accent), "a row's button stays on the accent");
  theme.rows = ui::RowLook::Grouped;
  theme.colours.onFocus = Colour{255, 255, 255, 255};
  expect(same(theme.rowInk(true).detail, theme.colours.onFocus) &&
             same(theme.rowInk(false).detail, theme.colours.inkMuted),
         "a filled row's words are all in the colour for its fill");
}

void groundWashesFromItsCorners() {
  constexpr Colour white{255, 255, 255, 255};
  constexpr Colour violet{120, 80, 255, 255};
  constexpr Colour cyan{40, 200, 255, 255};
  const ui::Ground plain{white, white};
  expect(same(plain.at(0.0f, 0.0f), white), "a ground with no wash is its colour");
  const ui::Ground washed{white, white, violet, cyan};
  expect(same(washed.at(0.0f, 0.0f), violet) && same(washed.at(1.0f, 1.0f), cyan),
         "each corner is its wash's colour");
  expect(same(washed.at(1.0f, 0.0f), white), "the other corners are the ground's");
}

void rowGivesFixedNaturalThenGrowing() {
  Layout layout;
  ui::Row row;
  row.space(10.0f);
  ui::Widget &fixed = row.add<ui::Spacer>(0.0f).fixWidth(100.0f);
  ui::Widget &grows = row.add<ui::Spacer>(1.0f);
  ui::Label &label = row.add<ui::Label>("abcd", ui::TextRole::Body);
  row.arrange(layout.context, Rect{0.0f, 0.0f, 500.0f, 60.0f});
  // The label at 19 px measures 4 * 9.5 = 38.
  near(label.frame().width, 38.0f, "a label takes its natural width");
  near(fixed.frame().width, 100.0f, "a fixed child keeps its width");
  near(grows.frame().width, 500.0f - 100.0f - 38.0f - 20.0f, "a growing child takes the rest");
  near(label.frame().x, 462.0f, "children follow each other with spacing");
  near(label.frame().y, (60.0f - label.frame().height) * 0.5f, "children are centred across");
}

void narrowRowStacks() {
  Layout layout;
  ui::Row row;
  row.stackBelow(500.0f).space(10.0f);
  ui::Widget &first = row.add<ui::Spacer>(0.0f).fixWidth(200.0f).fixHeight(40.0f);
  ui::Widget &second = row.add<ui::Spacer>(1.0f).fixWidth(300.0f);
  row.arrange(layout.context, Rect{0.0f, 0.0f, 600.0f, 400.0f});
  near(second.frame().x, 210.0f, "a row as wide as its threshold keeps its children beside");
  row.arrange(layout.context, Rect{0.0f, 0.0f, 400.0f, 400.0f});
  near(first.frame().width, 400.0f, "a row under its threshold gives each child its width");
  near(second.frame().y, 50.0f, "the next child stands under it");
  near(second.frame().height, 350.0f, "a growing child takes the height left");
}

void shortStackShares() {
  Layout layout;
  ui::Row row;
  row.stackBelow(500.0f).space(10.0f);
  ui::Widget &first = row.add<ui::Spacer>(0.0f).fixHeight(300.0f);
  ui::ScrollView &second = row.add<ui::ScrollView>("second");
  second.grow();
  second.content<ui::Column>().add<ui::Spacer>(0.0f).fixHeight(100.0f);
  row.arrange(layout.context, Rect{0.0f, 0.0f, 400.0f, 210.0f});
  near(first.frame().height, 150.0f, "a child taller than a short row gives up its share");
  near(second.frame().y, 160.0f, "the next child still stands under it");
  near(second.frame().height, 50.0f, "a growing child keeps the same share of its own height");
}

void gridAndCentre() {
  Layout layout;
  ui::Grid grid{"grid", 3};
  grid.space(10.0f);
  for (int i = 0; i < 5; ++i) {
    grid.add<ui::Spacer>(0.0f).fixHeight(40.0f);
  }
  grid.arrange(layout.context, Rect{0.0f, 0.0f, 320.0f, 200.0f});
  const auto cells = grid.children();
  near(cells[1]->frame().x, 110.0f, "equal columns with gaps");
  near(cells[1]->frame().width, 100.0f, "each column a third less the gaps");
  near(cells[4]->frame().y, 50.0f, "the fourth cell starts the second line");

  ui::Centre centre{300.0f};
  ui::Widget &child = centre.add<ui::Spacer>(0.0f).fixHeight(100.0f);
  centre.arrange(layout.context, Rect{0.0f, 0.0f, 1000.0f, 500.0f});
  near(child.frame().x, 350.0f, "centred across, at its widest");
  near(child.frame().y, 200.0f, "centred down");

  ui::Centre tall{300.0f};
  ui::Widget &filling = tall.add<ui::Spacer>();
  tall.pad(ui::Insets::all(10.0f));
  tall.arrange(layout.context, Rect{0.0f, 0.0f, 1000.0f, 500.0f});
  near(filling.frame().y, 10.0f, "a growing child starts at the top");
  near(filling.frame().height, 480.0f, "and takes the whole height");
}

void scrollViewClampsItsOffset() {
  Layout layout;
  ui::ScrollView view{"scroll"};
  auto &column = view.content<ui::Column>();
  for (int i = 0; i < 10; ++i) {
    column.add<ui::Spacer>(0.0f).fixHeight(50.0f);
  }
  layout.state.scroll("scroll").offset.snap(1000.0f);
  layout.state.scroll("scroll").offset.aim(1000.0f);
  view.arrange(layout.context, Rect{0.0f, 100.0f, 300.0f, 200.0f});
  const ui::ViewState::Scroll *scroll = layout.state.findScroll("scroll");
  expect(scroll != nullptr, "the offset is kept by the view's id");
  near(scroll->limit, 300.0f, "it scrolls as far as the content overhangs");
  near(column.children().back()->frame().bottom(), 300.0f,
       "an offset past the end is held at the end");
  expect(view.clip().has_value() && view.clip()->y == 100.0f, "it clips to its frame");
}

void aConversationStaysAtItsNewest() {
  Layout layout;
  const auto shown = [&layout](int messages, float height) {
    ui::ScrollView view{"scroll"};
    view.followEnd();
    auto &column = view.content<ui::Column>();
    for (int i = 0; i < messages; ++i) {
      column.add<ui::Spacer>(0.0f).fixHeight(50.0f);
    }
    view.arrange(layout.context, Rect{0.0f, 0.0f, 300.0f, height});
    return layout.state.scroll("scroll").offset.target();
  };
  near(shown(10, 200.0f), 300.0f, "it opens at the end");
  near(shown(11, 200.0f), 350.0f, "what comes keeps it there");
  near(shown(11, 100.0f), 450.0f, "a keyboard under it does too");
  layout.state.scroll("scroll").offset.snap(120.0f);
  near(shown(12, 100.0f), 120.0f, "scrolled back, what comes leaves it be");
}

void scrollViewLeavesShadowsTheirRoom() {
  Layout layout;
  layout.theme.rows = ui::RowLook::Grouped;
  ui::ScrollView view{"scroll"};
  auto &column = view.content<ui::Column>();
  for (int i = 0; i < 10; ++i) {
    column.add<ui::Spacer>(0.0f).fixHeight(50.0f);
  }
  const Rect frame{0.0f, 100.0f, 300.0f, 200.0f};
  const auto clipAt = [&](float offset) {
    layout.state.scroll("scroll").offset.snap(offset);
    layout.state.scroll("scroll").offset.aim(offset);
    view.arrange(layout.context, frame);
    return view.clip().value_or(Rect{});
  };
  const Rect top = clipAt(0.0f);
  expect(top.y < frame.y && top.bottom() == frame.bottom(), "the first group's shadow is whole");
  const Rect end = clipAt(300.0f);
  expect(end.y == frame.y && end.bottom() > frame.bottom(), "the last group's shadow is whole");
  const Rect middle = clipAt(150.0f);
  expect(middle.y == frame.y && middle.bottom() == frame.bottom(),
         "between them it cuts at its frame");
}

void scrollViewKeepsTheRingInsideAndOffTheBar() {
  Layout layout;
  const ui::Theme &theme = layout.context.theme;
  const float ring = theme.px(theme.shape.focusGap + theme.shape.focusRing);
  const float bar = theme.px(4.0f);
  ui::ScrollView view{"scroll"};
  auto &column = view.content<ui::Column>();
  for (int i = 0; i < 10; ++i) {
    column.add<ui::Spacer>(0.0f).fixHeight(50.0f);
  }
  const Rect frame{20.0f, 0.0f, 300.0f, 200.0f};
  view.arrange(layout.context, frame);
  near(column.frame().x - ring, frame.x, "a ring on the content starts inside the view");
  near(column.frame().right() + ring, frame.right() - bar * 3.0f,
       "content that scrolls ends a bar's width either side of the bar short of the view");
  ui::ScrollView shortView{"short"};
  auto &shortColumn = shortView.content<ui::Column>();
  shortColumn.add<ui::Spacer>(0.0f).fixHeight(50.0f);
  shortView.arrange(layout.context, frame);
  near(shortColumn.frame().right() + ring, frame.right(), "content that fits leaves no room");
}

void scrollThumbFollowsTheOffset() {
  const Rect down{0.0f, 0.0f, 4.0f, 200.0f};
  const Rect top = ui::scrollThumb(down, {100.0f, 0.0f, 300.0f}, 32.0f);
  near(top.y, 0.0f, "a view at its start has the thumb at the track's start");
  near(top.height, 50.0f, "the thumb is as long as the shown part of the whole");
  const Rect end = ui::scrollThumb(down, {100.0f, 300.0f, 300.0f}, 32.0f);
  near(end.y + end.height, 200.0f, "at its end, at the track's end");
  const Rect across{0.0f, 10.0f, 400.0f, 4.0f};
  const Rect many = ui::scrollThumb(across, {1.0f, 50.0f, 100.0f}, 32.0f);
  near(many.width, 32.0f, "a long list keeps the shortest thumb");
  near(many.x, (400.0f - 32.0f) * 0.5f, "and runs along a wide track");
  const Rect none = ui::scrollThumb(down, {200.0f, 0.0f, 0.0f}, 32.0f);
  expect(none.height == 0.0f, "nothing that scrolls has no thumb");
}

void spatialFocusPrefersStraightAhead() {
  const std::vector<Rect> boxes{
      {0.0f, 100.0f, 300.0f, 50.0f},  // straight below, wide
      {320.0f, 60.0f, 50.0f, 50.0f},  // nearer but off to the side
      {0.0f, -100.0f, 300.0f, 50.0f}, // above
  };
  const Rect from{100.0f, 0.0f, 100.0f, 50.0f};
  expect(ui::nearestInDirection(boxes, from, ui::Direction::Down) == 0u,
         "down reaches the box it overlaps across before a nearer diagonal one");
  expect(ui::nearestInDirection(boxes, from, ui::Direction::Up) == 2u, "up reaches the box above");
  expect(!ui::nearestInDirection(boxes, from, ui::Direction::Left).has_value(),
         "nothing to the left");
  expect(ui::nearestTo(boxes, Rect{330.0f, 70.0f, 10.0f, 10.0f}) == 1u,
         "the nearest box by centre");
}

void spatialFocusTouchingIsNotOverlapping() {
  const std::vector<Rect> boxes{
      {0.0f, -80.0f, 40.0f, 40.0f},  // straight above, two steps
      {40.0f, -40.0f, 40.0f, 40.0f}, // up-right, its corner touching
      {60.0f, -10.0f, 40.0f, 40.0f}, // right, a little higher
  };
  const Rect from{0.0f, 0.0f, 40.0f, 40.0f};
  expect(ui::nearestInDirection(boxes, from, ui::Direction::Up) == 0u,
         "a box whose edge only touches is diagonal, not straight ahead");
  expect(ui::nearestInDirection(boxes, from, ui::Direction::Right) == 2u,
         "a box mostly level is straight ahead");
}

void groundReachesTheGlass() {
  const Rect window{0.0f, 0.0f, 1920.0f, 1080.0f};
  const ui::Insets safe{96.0f, 54.0f, 96.0f, 54.0f};
  const Rect page = ui::bled({96.0f, 54.0f, 1728.0f, 972.0f}, window, safe);
  expect(page.x == 0.0f && page.y == 0.0f && page.width == 1920.0f && page.height == 1080.0f,
         "a page's ground fills the window");
  const Rect side = ui::bled({96.0f, 54.0f, 600.0f, 972.0f}, window, safe);
  expect(side.x == 0.0f && side.right() == 696.0f && side.bottom() == 1080.0f,
         "a side panel's keeps the edge that stands inside");
  const Rect card = ui::bled({500.0f, 300.0f, 400.0f, 200.0f}, window, safe);
  expect(card.x == 500.0f && card.y == 300.0f && card.width == 400.0f && card.height == 200.0f,
         "one that touches no edge stays");
}

} // namespace

void rowAtItsThresholdStaysBeside() {
  Layout layout;
  layout.theme.scale = 1.45f;
  ui::Column root;
  root.pad(ui::Insets{21.0f, 21.0f, 21.0f, 0.0f});
  ui::Row &row = root.add<ui::Row>();
  row.stackBelow(574.0f).space(14.0f);
  row.grow();
  row.add<ui::Spacer>(0.0f).fixWidth(220.0f).fixHeight(40.0f);
  ui::Widget &second = row.add<ui::Spacer>(1.0f).fixWidth(340.0f);
  root.arrange(layout.context, Rect{0.0f, 0.0f, 1.45f * 616.0f, 400.0f});
  expect(second.frame().x > 300.0f,
         "a row its threshold wide after scaling keeps its children beside");
}

int main() {
  fittingKeepsCharactersWhole();
  columnStacksAndSharesSpareRoom();
  groupedRowsMeet();
  leftOutColoursFallBack();
  groundWashesFromItsCorners();
  groundReachesTheGlass();
  rowGivesFixedNaturalThenGrowing();
  narrowRowStacks();
  rowAtItsThresholdStaysBeside();
  shortStackShares();
  gridAndCentre();
  scrollViewClampsItsOffset();
  aConversationStaysAtItsNewest();
  scrollViewLeavesShadowsTheirRoom();
  scrollViewKeepsTheRingInsideAndOffTheBar();
  scrollThumbFollowsTheOffset();
  spatialFocusPrefersStraightAhead();
  spatialFocusTouchingIsNotOverlapping();
  std::printf("ui layout: all checks passed\n");
  return 0;
}
