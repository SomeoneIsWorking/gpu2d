// The screen stack, focus and motion through the navigator, as an app drives them: actions,
// pointer events and the clock.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../check.hpp"
#include "fakes.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

namespace {

using namespace gpu2d;
using test::expect;
using ui::Action;

/// Tabs down the left; the chosen tab's rows in a list on the right; a hint bar under both.
class Pages final : public ui::Screen {
public:
  explicit Pages(int rows = 30) : Screen{"pages", "Pages"}, rows_{rows} {
  }

  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme &theme) override {
    auto root = std::make_unique<ui::Column>();
    auto &panes = root->add<ui::Row>();
    panes.space(theme.spacing.pad);
    panes.align(ui::Align::Stretch).grow();
    std::vector<ui::Tabs::Tab> tabs{{"one", "One"}, {"two", "Two"}, {"three", "Three"}};
    auto &side = panes.add<ui::Tabs>(
        "tabs", tabs, chosen,
        [this](std::size_t index) {
          chosen = index;
        },
        ui::Orientation::Vertical);
    side.fixWidth(theme.spacing.sidebarWidth);
    auto &list = panes.add<ui::List>("rows", theme.spacing.gap);
    list.grow();
    if (heading) {
      list.rows().add<ui::SectionHeading>("Top");
    }
    for (int i = first; i < rows_; ++i) {
      const std::string id = "row" + std::to_string(i);
      list.rows()
          .add<ui::Item>(
              id, ui::Item::Text{"Row " + std::to_string(i), "page " + std::to_string(chosen)})
          .onPress([this, id] {
            pressed.push_back(id);
            if (onPress) {
              onPress();
            }
          });
    }
    bar = &root->add<ui::HintBar>();
    return root;
  }

  BackReply back(ui::ActContext &context) override {
    if (refuseBack) {
      context.sound(ui::Sound::Back);
      ++refused;
      return BackReply::Stay;
    }
    return BackReply::Pop;
  }

  std::size_t chosen{0};
  int first{0};
  bool heading{false};
  bool refuseBack{false};
  int refused{0};
  std::vector<std::string> pressed;
  std::function<void()> onPress;
  /// The bar of the tree last built.
  ui::HintBar *bar{nullptr};

private:
  int rows_;
};

void opensOnTheFirstFocusableAndMovesSpatially() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  expect(rig.navigator.focused() == "tabs/one", "focus opens on the first focusable");
  rig.navigator.act(Action::Down);
  expect(rig.navigator.focused() == "tabs/two" && pages.chosen == 1,
         "moving onto a tab chooses it");
  rig.navigator.act(Action::Right);
  expect(rig.navigator.focused() == "row0", "right enters the rows");
  rig.navigator.act(Action::Down);
  rig.navigator.act(Action::Down);
  expect(rig.navigator.focused() == "row2", "down walks the rows");
  rig.navigator.act(Action::Left);
  expect(rig.navigator.focused() == "tabs/two", "left lands on the chosen tab, not the nearest");
  rig.navigator.act(Action::Right);
  expect(rig.navigator.focused() == "row2", "back into the rows lands where it left them");
  rig.navigator.act(Action::Accept);
  expect(pages.pressed == std::vector<std::string>{"row2"} && rig.activations == 1,
         "A presses the focused row with the activate sound");
  expect(rig.moves >= 5, "each focus move sounds");
}

void focusIsKeptByIdAcrossRebuilds() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  expect(rig.navigator.focus("row5"), "focus moves to a row by id");
  pages.heading = true;
  rig.frame();
  expect(rig.navigator.focused() == "row5", "rows added above keep the focus on its row");
  const float before = rig.navigator.find("row5")->frame().y;
  pages.first = 6;
  rig.frame();
  const std::string landed = rig.navigator.focused();
  expect(landed != "row5" && rig.navigator.find(landed) != nullptr,
         "a focused row that goes away hands the focus on");
  expect(std::abs(rig.navigator.find(landed)->frame().y - before) < 40.0f,
         "to the row now where it was");
}

void scrollEasesTheFocusIntoView() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Pages>(40));
  rig.frame();
  rig.navigator.focus("row0");
  for (int i = 0; i < 20; ++i) {
    rig.navigator.act(Action::Down);
  }
  rig.frame();
  const Rect half = rig.navigator.find("row20")->frame();
  for (int i = 0; i < 60; ++i) {
    rig.frame(1.0 / 60.0);
  }
  const Rect settled = rig.navigator.find("row20")->frame();
  expect(settled.y < half.y, "the list scrolls towards the focus over time");
  expect(settled.bottom() <= rig.viewport.bottom() - 60.0f + 1.0f,
         "the focused row ends up inside the list's frame");
  expect(!rig.navigator.animating(), "and settles");
}

void aViewGettingShorterKeepsTheFocusInIt() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Pages>(40));
  rig.frame();
  rig.navigator.focus("row0");
  for (int i = 0; i < 20; ++i) {
    rig.navigator.act(Action::Down);
  }
  for (int i = 0; i < 60; ++i) {
    rig.frame(1.0 / 60.0);
  }
  rig.viewport.height -= 200.0f;
  for (int i = 0; i < 60; ++i) {
    rig.frame(1.0 / 60.0);
  }
  expect(rig.navigator.find("row20")->frame().bottom() <= rig.viewport.bottom() - 60.0f + 1.0f,
         "the focused row comes back inside the shorter list");
}

void contentAddedAboveKeepsTheFocusInView() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>(40);
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  rig.navigator.focus("row0");
  for (int i = 0; i < 20; ++i) {
    rig.navigator.act(Action::Down);
  }
  const auto settle = [&rig] {
    for (int i = 0; i < 60; ++i) {
      rig.frame(1.0 / 60.0);
    }
    return rig.navigator.find("row20")->frame().y;
  };
  const float before = settle();
  pages.heading = true;
  expect(rig.navigator.focused() == "row20" && std::abs(settle() - before) < 1.0f,
         "a row added above scrolls the list with the focused one");
  pages.heading = false;
  const float after = settle();
  expect(after < before && after > 0.0f, "one gone above scrolls nothing while the focus shows");
}

void backPopsUnlessTheScreenKeepsIt() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  pages.refuseBack = true;
  rig.navigator.act(Action::Back);
  expect(rig.navigator.active() && pages.refused == 1, "a screen may keep itself open on Back");
  pages.refuseBack = false;
  rig.navigator.act(Action::Back);
  expect(!rig.navigator.active() && rig.backs == 2, "Back pops the screen with the back sound");
  expect(rig.navigator.visible(), "a popped screen still fades out");
  rig.frame(1.0);
  expect(!rig.navigator.visible(), "and is gone once faded");
}

void inputGoesToTheTopScreenOnly() {
  test::Rig rig;
  auto lower = std::make_unique<Pages>();
  Pages &bottom = *lower;
  rig.navigator.push(std::move(lower));
  rig.frame();
  auto upper = std::make_unique<Pages>();
  Pages &top = *upper;
  rig.navigator.push(std::move(upper));
  rig.frame();
  rig.navigator.act(Action::Down);
  expect(top.chosen == 1 && bottom.chosen == 0, "only the top screen moves");
  rig.navigator.act(Action::Back);
  expect(rig.navigator.top() == &bottom, "popping shows the one under it");
  expect(rig.navigator.focused() == "tabs/one", "with its own focus as it was");
}

void shouldersStepTheTabsFromAnywhere() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  rig.navigator.act(Action::NextTab);
  expect(pages.chosen == 1 && rig.navigator.focused() == "tabs/two",
         "RB chooses the next tab, the focus going with it from a tab");
  rig.navigator.focus("row3");
  rig.navigator.act(Action::NextTab);
  expect(pages.chosen == 2 && rig.navigator.focused() == "row3",
         "RB from the rows chooses the next tab and leaves the focus in the rows");
  expect(!rig.navigator.act(Action::NextTab), "RB stops at the last tab");
}

void pointerHoversPressesAndScrolls() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>(40);
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  const Rect row = rig.navigator.find("row1")->frame();
  const Point middle{row.x + row.width * 0.5f, row.y + row.height * 0.5f};
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, middle, 0.0f});
  expect(rig.navigator.focused() == "row1", "hovering focuses what is under the pointer");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Press, middle, 0.0f});
  expect(pages.pressed == std::vector<std::string>{"row1"}, "a press presses it");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Wheel, middle, -3.0f});
  for (int i = 0; i < 60; ++i) {
    rig.frame(1.0 / 60.0);
  }
  expect(rig.navigator.find("row1")->frame().y < row.y - 100.0f,
         "the wheel scrolls the list under the pointer");
  expect(rig.navigator.focused() == "row1", "without moving the focus");
  const Rect hidden = rig.navigator.find("row0")->frame();
  rig.navigator.pointer(
      ui::PointerEvent{ui::PointerKind::Press, Point{hidden.x + 10.0f, hidden.y + 10.0f}, 0.0f});
  expect(pages.pressed.size() == 1, "a row scrolled out of its list's frame cannot be pressed");
}

void hintsComeFromTheFocusedWidget() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  rig.navigator.push(std::move(owned));
  rig.frame();
  rig.navigator.focus("row0");
  const std::vector<ui::Hint> hints = rig.navigator.hints();
  expect(hints.size() == 2 && hints[0].keys.front() == Action::Accept &&
             hints[0].label == "Select" && hints[1].keys.front() == Action::Back,
         "the row's A prompt, then the screen's Back");
}

void hintsWithoutAControlAreKeptApart() {
  test::Rig rig;
  rig.prompts.more = ui::Hint{{Action::Accept}, "Hold for more"};
  rig.navigator.push(std::make_unique<Pages>());
  rig.frame();
  rig.navigator.focus("row0");
  expect(rig.navigator.hints().size() == 2 && rig.navigator.unboundHints().empty(),
         "with a control for each there is nothing more to lead to");
  rig.prompts.unbound = {Action::Back};
  const std::vector<ui::Hint> shown = rig.navigator.hints();
  expect(shown.size() == 2 && shown[0].label == "Select" && shown[1].label == "Hold for more",
         "one without a control gives way to the hint that leads to it");
  const std::vector<ui::Hint> left = rig.navigator.unboundHints();
  expect(left.size() == 1 && left[0].keys.front() == Action::Back, "and is told apart");
}

void dialogsConfirmAndCallbacksPushSafely() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  int removed = 0;
  rig.navigator.push(ui::confirm("Remove it?", "It cannot be undone.", "Remove", [&] {
    ++removed;
    // A callback that opens another screen runs before the stack changes under it.
    rig.navigator.push(std::make_unique<Pages>());
  }));
  rig.frame();
  expect(rig.navigator.focused() == "dialog/1", "a confirmation opens on its action");
  rig.navigator.act(Action::Accept);
  expect(removed == 1, "the confirming button does its one thing");
  const std::vector<const ui::Screen *> screens = rig.navigator.screens();
  expect(screens.size() == 2 && screens[0] == &pages && screens[1]->id() == "pages",
         "the dialog closed and the screen its callback pushed is on top");
  rig.navigator.act(Action::Back);
  rig.navigator.push(ui::confirm("Remove it?", "", "Remove", [&] {
    ++removed;
  }));
  rig.frame();
  rig.navigator.act(Action::Back);
  expect(removed == 1 && rig.navigator.top() == &pages, "Back cancels a confirmation");

  int declined = 0;
  rig.navigator.push(std::make_unique<ui::Dialog>(
      "Accept the licence?", "",
      std::vector<ui::Dialog::Choice>{ui::Dialog::Choice{"Accept",
                                                         [&] {
                                                           ++removed;
                                                         }},
                                      ui::Dialog::Choice{"Decline",
                                                         [&] {
                                                           ++declined;
                                                         },
                                                         ui::ButtonKind::Normal, true}}));
  rig.frame();
  const auto *licence = dynamic_cast<const ui::Dialog *>(rig.navigator.top());
  expect(licence != nullptr && licence->title() == "Accept the licence?" && licence->body().empty(),
         "a dialog says its title and body");
  const std::vector<ui::Hint> hints = rig.navigator.hints();
  expect(!hints.empty() && hints.back().label == "Decline", "Back is named for the way out");
  rig.navigator.act(Action::Back);
  expect(declined == 1 && removed == 1 && rig.navigator.top() == &pages,
         "Back does what the way out does and closes the dialog");
}

void closeFromTakesTheScreensAbove() {
  test::Rig rig;
  auto base = std::make_unique<Pages>();
  const Pages &bottom = *base;
  rig.navigator.push(std::move(base));
  auto middle = std::make_unique<Pages>();
  const Pages &menu = *middle;
  rig.navigator.push(std::move(middle));
  rig.frame();
  // A confirmation whose button closes the menu under it, as a menu entry that asks first does.
  rig.navigator.push(ui::confirm("Close it?", "", "Close", [&] {
    rig.navigator.closeFrom(menu);
    rig.navigator.focus("row1");
  }));
  rig.frame();
  rig.navigator.act(Action::Right);
  rig.navigator.act(Action::Accept);
  const std::vector<const ui::Screen *> screens = rig.navigator.screens();
  expect(screens.size() == 1 && screens[0] == &bottom,
         "closing from a screen while handling input takes it and all above, nothing below");
  expect(rig.navigator.focused() == "row1", "a focus asked for with it goes to what stays");
  rig.navigator.push(std::make_unique<Pages>());
  rig.navigator.closeFrom(bottom);
  expect(!rig.navigator.active(), "outside input it closes at once");
}

/// Facts with one button above them: nothing below the button takes focus.
class Facts final : public ui::Screen {
public:
  Facts() : Screen{"facts", "Facts"} {
  }
  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme &theme) override {
    auto root = std::make_unique<ui::Column>();
    auto &list = root->add<ui::List>("facts", theme.spacing.gap);
    list.grow();
    list.rows().add<ui::Button>("top", "Top", [] {
    });
    for (int i = 0; i < 40; ++i) {
      list.rows().add<ui::Item>("fact" + std::to_string(i), ui::Item::Text{"Fact", ""});
    }
    return root;
  }
};

void downPastTheLastFocusableScrolls() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Facts>());
  rig.frame(1.0);
  const float before = rig.navigator.find("fact20")->frame().y;
  expect(rig.navigator.act(Action::Down), "Down with nothing below to focus is still taken");
  rig.frame(1.0);
  rig.frame(1.0);
  const float after = rig.navigator.find("fact20")->frame().y;
  expect(after < before && rig.navigator.focused() == "top",
         "it scrolls the list a row, the focus staying where it is");
  rig.navigator.act(Action::Up);
  rig.frame(1.0);
  rig.frame(1.0);
  expect(rig.navigator.find("fact20")->frame().y == before, "Up scrolls back");
}

/// Tabs across the top over a list whose second half stands far below its first.
class TopTabs final : public ui::Screen {
public:
  TopTabs() : Screen{"top-tabs", "Top tabs"} {
  }
  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme &theme) override {
    auto root = std::make_unique<ui::Column>();
    root->add<ui::Tabs>(
        "tabs", std::vector<ui::Tabs::Tab>{{"one", "One"}, {"two", "Two"}}, 0,
        [](std::size_t) {
        },
        ui::Orientation::Horizontal);
    auto &list = root->add<ui::List>("rows", theme.spacing.gap);
    list.grow();
    for (int i = 0; i < 30; ++i) {
      if (i == 6) {
        list.rows().add<ui::Spacer>(0.0f).fixHeight(300.0f);
      }
      list.rows().add<ui::Item>("row" + std::to_string(i), ui::Item::Text{"Row", ""}).onPress([] {
      });
    }
    return root;
  }
};

void upInAListReachesTheRowOutOfSightBeforeTheTabs() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<TopTabs>());
  rig.frame(1.0);
  expect(rig.navigator.focus("row29"), "focus starts on the last row");
  for (int i = 0; i < 23; ++i) {
    rig.navigator.act(Action::Up);
    rig.frame(1.0);
    rig.frame(1.0);
  }
  expect(rig.navigator.focused() == "row6", "Up walks the rows of the scrolled list");
  rig.navigator.act(Action::Up);
  expect(rig.navigator.focused() == "row5",
         "the row above the gap, out of sight, comes before the tab past the list's edge");
}

void anOverlayNamesItsPromptsOnTheBarBelow() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  rig.navigator.push(ui::confirm("Remove it?", "", "Remove", [] {
  }));
  rig.frame();
  const std::vector<ui::Hint> shown = pages.bar->shown();
  // Back stands first on a bar.
  expect(shown.size() == 2 && shown[0].keys.front() == Action::Back &&
             shown[1].keys.front() == Action::Accept && shown[1].label == "Remove",
         "the bar under a dialog names what the dialog's focus does");
}

void overlaysStandAboveACoveredStrip() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.navigator.push(ui::confirm("Remove it?", "", "Remove", [] {
  }));
  rig.navigator.layout(rig.viewport, 300.0f);
  const ui::Widget *button = rig.navigator.find("dialog/1");
  expect(button != nullptr && button->frame().y + button->frame().height <= 500.0f,
         "the dialog stands above the covered strip");
  expect(pages.bar->frame().y + pages.bar->frame().height > 700.0f,
         "the page under it keeps the whole viewport");
}

/// A page written on at its bottom.
class Writing final : public ui::Screen {
public:
  Writing() : Screen{"writing", "Writing"} {
  }
  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme & /*theme*/) override {
    auto root = std::make_unique<ui::Column>();
    root->add<ui::Spacer>();
    root->add<ui::Button>("line", "Line", [] {
    });
    return root;
  }
  [[nodiscard]] bool clearsKeyboard() const override {
    return true;
  }
};

void aPageWrittenOnAtItsBottomStandsAboveTheKeyboard() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Writing>());
  rig.navigator.layout(rig.viewport, 300.0f);
  const ui::Widget *line = rig.navigator.find("line");
  expect(line != nullptr && line->frame().y + line->frame().height <= 500.0f,
         "its bottom line shows above the keyboard");
}

void focusAskedWhileHandlingInputWaits() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame();
  rig.navigator.focus("row0");
  pages.onPress = [&rig] {
    // The row pressed is still running; the focus moves once it is done.
    rig.navigator.focus("row4");
  };
  rig.navigator.act(Action::Accept);
  expect(rig.navigator.focused() == "row4", "the focus asked for during the press lands after it");
}

void ringFollowsTheFocus() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Pages>());
  rig.frame(1.0);
  rig.navigator.act(Action::Right);
  rig.frame(0.01);
  expect(rig.navigator.animating(), "the ring is on its way to the new focus");
  rig.frame(1.0);
  rig.frame(1.0);
  expect(!rig.navigator.animating(), "and arrives");
}

/// A screen of one pressable label-sized button standing at `frame`, counting presses and hovers.
class Strip final : public ui::Screen {
public:
  explicit Strip(Rect frame) : Screen{"strip", "Strip"}, frame_{frame} {
  }

  class Hit final : public ui::Widget {
  public:
    Hit(Strip &owner, Rect place) : Widget{"strip/hit"}, owner_{owner}, place_{place} {
    }
    [[nodiscard]] bool pressable() const override {
      return true;
    }
    bool press(Point /*at*/, ui::ActContext & /*context*/) override {
      ++owner_.presses;
      return true;
    }
    void hover(Point /*at*/, ui::ActContext & /*context*/) override {
      ++owner_.hovers;
    }
    [[nodiscard]] bool takesDrag(Point /*by*/) const override {
      return true;
    }
    void drag(Point /*at*/, Point by, ui::ActContext & /*context*/) override {
      owner_.dragged += by.y;
    }
    void release(Point /*velocity*/, ui::ActContext & /*context*/) override {
      ++owner_.releases;
    }
    bool wheel(float turned, ui::ActContext & /*context*/) override {
      owner_.turned += turned;
      return true;
    }
    void arrange(ui::LayoutContext & /*context*/, const Rect & /*frame*/) override {
      frame_ = place_;
    }

  private:
    Strip &owner_;
    Rect place_;
  };

  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme & /*theme*/) override {
    auto root = std::make_unique<ui::Stack>();
    root->add(std::make_unique<Hit>(*this, frame_));
    return root;
  }

  int presses{0};
  int releases{0};
  float dragged{0.0f};
  float turned{0.0f};
  int hovers{0};

private:
  Rect frame_;
};

void theRootStaysUnderEveryScreen() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &home = *owned;
  rig.navigator.setRoot(std::move(owned));
  rig.frame();
  expect(rig.navigator.atRoot() && !rig.navigator.active() && !rig.navigator.visible(),
         "the root alone is not a screen open above it");
  rig.navigator.act(Action::Back);
  rig.frame(1.0);
  expect(rig.navigator.atRoot() && rig.backs == 0, "Back on the root pops nothing");
  rig.navigator.push(std::make_unique<Pages>());
  rig.frame();
  expect(rig.navigator.active() && !rig.navigator.atRoot() && rig.navigator.pagesVisible(),
         "a page over it is open");
  rig.navigator.clear();
  rig.frame(1.0);
  expect(rig.navigator.atRoot() && !rig.navigator.visible(), "clear leaves the root");
  rig.navigator.pop();
  rig.frame(1.0);
  expect(rig.navigator.atRoot() && rig.navigator.top() == &home, "and so does pop");
  rig.navigator.focus("row0");
  rig.navigator.act(Action::Accept);
  expect(home.pressed == std::vector<std::string>{"row0"},
         "the root takes input while it is on top");
  rig.navigator.closeFrom(home);
  rig.frame(1.0);
  expect(rig.navigator.top() == &home, "closing from the root keeps it");
}

void chromeTakesThePointerFirst() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Pages>());
  Strip bar{Rect{0.0f, 0.0f, 1280.0f, 40.0f}};
  rig.navigator.addChrome(bar);
  rig.frame();
  const std::string focused = rig.navigator.focused();
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, Point{100.0f, 20.0f}, 0.0f});
  expect(bar.hovers == 1 && bar.view().hovered == "strip/hit",
         "the pointer on a chrome widget hovers it");
  expect(rig.navigator.focused() == focused, "and leaves the screen's focus where it was");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Press, Point{100.0f, 20.0f}, 0.0f});
  expect(bar.presses == 1, "a press on it presses it");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, Point{100.0f, 400.0f}, 0.0f});
  expect(bar.view().hovered.empty(), "the pointer moving off it lets it go");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, Point{100.0f, 20.0f}, 0.0f});
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Leave, Point{}, 0.0f});
  expect(bar.view().hovered.empty() && rig.navigator.top()->view().hovered.empty(),
         "the pointer leaving lets everything go");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Down, Point{100.0f, 5.0f}, 0.0f});
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, Point{100.0f, 60.0f}, 0.0f});
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Move, Point{100.0f, 90.0f}, 0.0f});
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Up, Point{100.0f, 90.0f}, 0.0f});
  expect(bar.dragged == 85.0f && bar.releases == 1 && bar.presses == 1,
         "a drag that went down on it is its own to the end, and no press");
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Wheel, Point{100.0f, 20.0f}, 0.5f});
  expect(bar.turned == 0.5f, "and the wheel over it, a part of a notch too");
}

void contextAndWheelReachTheFocusedWidget() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  rig.navigator.push(std::move(owned));
  rig.frame();
  const Rect row = rig.navigator.find("row2")->frame();
  const Point middle{row.x + row.width * 0.5f, row.y + row.height * 0.5f};
  rig.navigator.pointer(ui::PointerEvent{ui::PointerKind::Context, middle, 0.0f});
  expect(rig.navigator.focused() == "row2" && rig.navigator.top()->view().hovered == "row2",
         "a secondary press focuses and hovers what it is on");
}
} // namespace

void upAndDownGoRoundAListsEnds() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<Pages>(3));
  rig.frame(1.0);
  rig.navigator.act(Action::Up);
  expect(rig.navigator.focused() == "tabs/three", "Up from the first tab goes round to the last");
  rig.navigator.act(Action::Down);
  expect(rig.navigator.focused() == "tabs/one", "and Down from the last back to the first");
  rig.navigator.act(Action::Right);
  rig.navigator.act(Action::Up);
  expect(rig.navigator.focused() == "row2", "Up from the first row goes to the last");
  rig.navigator.act(Action::Down);
  expect(rig.navigator.focused() == "row0", "Down from the last row to the first");
  rig.navigator.act(Action::Left);
  expect(rig.navigator.focused() == "tabs/one", "Left still leaves the list");
}

void downPastAListBesideTabsStaysInIt() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>(3);
  Pages &pages = *owned;
  pages.first = 0;
  rig.navigator.push(std::move(owned));
  rig.frame(1.0);
  rig.navigator.focus("tabs/three");
  rig.frame(1.0);
  rig.navigator.focus("row2");
  rig.navigator.act(Action::Down);
  expect(rig.navigator.focused() == "row0",
         "Down from the last row goes round, not to the tab below and beside it");
}

void downPastAScrolledListsEndScrollsBeforeItGoesRound() {
  test::Rig rig;
  rig.navigator.push(std::make_unique<TopTabs>());
  rig.frame(1.0);
  expect(rig.navigator.focus("row29"), "focus starts on the last row");
  rig.frame(1.0);
  rig.frame(1.0);
  rig.navigator.act(Action::Down);
  rig.frame(1.0);
  rig.frame(1.0);
  expect(rig.navigator.focused() == "row0", "Down from the last row goes round to the first");
  rig.navigator.act(Action::Up);
  expect(rig.navigator.focused() == "tabs/one", "Up from the first row reaches the tabs above");
}

std::uint64_t printOf(const ui::Navigator &navigator) {
  Fingerprint out;
  navigator.print(out);
  return out.value();
}

void aFramePrintsAlikeUntilItWouldDrawDifferently() {
  test::Rig rig;
  auto owned = std::make_unique<Pages>();
  Pages &pages = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame(0.05);
  const std::uint64_t coming = printOf(rig.navigator);
  rig.frame(0.05);
  expect(printOf(rig.navigator) != coming, "a screen sliding in prints anew each frame");
  rig.frame(2.0);
  const std::uint64_t still = printOf(rig.navigator);
  rig.frame(2.0);
  expect(printOf(rig.navigator) == still, "nothing moving or changed prints alike");
  rig.navigator.act(Action::Down);
  rig.frame(2.0);
  const std::uint64_t moved = printOf(rig.navigator);
  expect(moved != still, "the focus moving prints anew");
  pages.first = 1;
  rig.frame(2.0);
  expect(printOf(rig.navigator) != moved, "what a screen shows changing prints anew");
}

/// A screen that says what it builds from and counts its builds.
class Counted final : public ui::Screen {
public:
  Counted() : Screen{"counted", "Counted"} {
  }
  [[nodiscard]] std::unique_ptr<ui::Widget> build(const ui::Theme & /*theme*/) override {
    ++builds;
    auto root = std::make_unique<ui::Column>();
    root->add<ui::Item>("a", ui::Item::Text{"A " + std::to_string(model), ""}).onPress([] {
    });
    root->add<ui::Item>("b", ui::Item::Text{"B", ""}).onPress([] {
    });
    return root;
  }
  [[nodiscard]] std::optional<std::uint64_t> revision() const override {
    if (!says) {
      return std::nullopt;
    }
    return model;
  }
  [[nodiscard]] std::vector<ui::Hint> hints() const override {
    return {ui::Hint{{Action::Back}, back}};
  }
  int builds{0};
  std::uint64_t model{0};
  bool says{true};
  std::string back{"Close"};
};

void aModelRevisionCountsWhatChanged() {
  const ui::ModelRevision<std::string, std::vector<int>> seen;
  const std::uint64_t first = seen("a", {1, 2});
  expect(seen("a", {1, 2}) == first, "the same values keep the count");
  expect(seen("a", {1, 3}) == first + 1, "a changed part counts once");
  expect(seen("b", {1, 3}) == first + 2, "and so does another");
}

void aStillScreenIsBuiltOnce() {
  test::Rig rig;
  auto owned = std::make_unique<Counted>();
  Counted &screen = *owned;
  rig.navigator.push(std::move(owned));
  rig.frame(2.0);
  rig.frame(2.0);
  const int settled = screen.builds;
  rig.frame(0.1);
  rig.frame(0.1);
  expect(screen.builds == settled, "nothing changed, nothing moving: the tree is kept");
  screen.model = 1;
  rig.frame(0.1);
  expect(screen.builds == settled + 1, "its model changing builds it again");
  screen.back = "Resume";
  rig.frame(0.1);
  expect(screen.builds == settled + 2, "and so does a prompt it names changing");
  rig.navigator.act(Action::Down);
  const int moved = screen.builds;
  rig.frame(2.0);
  rig.frame(2.0);
  expect(moved > settled + 2, "input builds it again");
  expect(rig.navigator.focused() == "b", "and acts on what it shows");
  const int still = screen.builds;
  rig.frame(0.1);
  expect(screen.builds == still, "and once the focus settled it is kept again");
  screen.says = false;
  rig.frame(0.1);
  rig.frame(0.1);
  expect(screen.builds == still + 2, "a screen that cannot say is built every layout");
}

int main() {
  aModelRevisionCountsWhatChanged();
  aStillScreenIsBuiltOnce();
  aFramePrintsAlikeUntilItWouldDrawDifferently();
  opensOnTheFirstFocusableAndMovesSpatially();
  focusIsKeptByIdAcrossRebuilds();
  scrollEasesTheFocusIntoView();
  aViewGettingShorterKeepsTheFocusInIt();
  contentAddedAboveKeepsTheFocusInView();
  backPopsUnlessTheScreenKeepsIt();
  inputGoesToTheTopScreenOnly();
  shouldersStepTheTabsFromAnywhere();
  pointerHoversPressesAndScrolls();
  hintsComeFromTheFocusedWidget();
  hintsWithoutAControlAreKeptApart();
  dialogsConfirmAndCallbacksPushSafely();
  closeFromTakesTheScreensAbove();
  ringFollowsTheFocus();
  downPastTheLastFocusableScrolls();
  upInAListReachesTheRowOutOfSightBeforeTheTabs();
  upAndDownGoRoundAListsEnds();
  downPastAListBesideTabsStaysInIt();
  downPastAScrolledListsEndScrollsBeforeItGoesRound();
  anOverlayNamesItsPromptsOnTheBarBelow();
  overlaysStandAboveACoveredStrip();
  aPageWrittenOnAtItsBottomStandsAboveTheKeyboard();
  focusAskedWhileHandlingInputWaits();
  theRootStaysUnderEveryScreen();
  chromeTakesThePointerFirst();
  contextAndWheelReachTheFocusedWidget();
  std::printf("ui navigator: all checks passed\n");
  return 0;
}
