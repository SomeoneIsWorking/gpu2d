// Stand-ins for the app's face and glyphs: every byte half an em wide, a line 1.25 ems, nothing
// drawn. Layout, focus and the stack need no GPU.
#pragma once

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "gpu2d/ui/typesetter.hpp"

namespace gpu2d::test {

class FakeText final : public ui::Typesetter {
public:
  [[nodiscard]] float measure(std::string_view text, float size) override {
    return static_cast<float>(text.size()) * size * 0.5f;
  }
  [[nodiscard]] float lineHeight(float size) override {
    return size * 1.25f;
  }
  void draw(Canvas & /*canvas*/, std::string_view /*text*/, Point /*topLeft*/, float /*size*/,
            Colour /*colour*/) override {
  }
  void drawOutline(Canvas & /*canvas*/, std::string_view /*text*/, Point /*topLeft*/,
                   float /*size*/, float /*outline*/, Colour /*colour*/) override {
  }
  void print(Fingerprint & /*out*/) const override {
  }
};

class FakePrompts final : public ui::Prompts {
public:
  [[nodiscard]] float width(ui::Action /*action*/, float height) override {
    return height;
  }
  void draw(Canvas & /*canvas*/, ui::Action /*action*/, const Rect & /*box*/,
            Colour /*ink*/) override {
  }
  [[nodiscard]] bool bound(ui::Action action, bool typing) override {
    return std::ranges::find(unbound, action) == unbound.end() &&
           (!typing || std::ranges::find(unboundWhileTyping, action) == unboundWhileTyping.end());
  }
  [[nodiscard]] std::optional<ui::Hint> rest() const override {
    return more;
  }
  void print(Fingerprint & /*out*/) const override {
  }

  /// The actions a device has no control for while a field is typed into, as a keyboard's.
  std::vector<ui::Action> unboundWhileTyping;
  /// Those it never has a control for, as a remote's, and what leads to them.
  std::vector<ui::Action> unbound;
  std::optional<ui::Hint> more;
};

/// A navigator over the fakes at 1 px per dp in a 1280 x 800 viewport, counting its sounds.
struct Rig {
  FakeText text;
  FakePrompts prompts;
  int moves{0};
  int activations{0};
  int backs{0};
  ui::Navigator navigator{text, prompts,
                          ui::Navigator::Sounds{[this] {
                                                  ++moves;
                                                },
                                                [this] {
                                                  ++activations;
                                                },
                                                [this] {
                                                  ++backs;
                                                }}};
  double now{0.0};
  gpu2d::Rect viewport{0.0f, 0.0f, 1280.0f, 800.0f};

  /// Lays the stack out after `seconds` more on the clock.
  void frame(double seconds = 0.0) {
    now += seconds;
    navigator.setTime(now);
    navigator.layout(viewport);
  }
};

} // namespace gpu2d::test
