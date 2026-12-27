// Text through SDL3_ttf's GPU engine and the canvas: a face measures, draws its coverage where
// the line box says, letter spacing widens a label by one spacing per character, and characters
// stand at their exact (fractional) pens, so a narrow space keeps its width.
#include "gpu2d/text.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <vector>

#include "gpu2d/system_faces.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "gpu_fixture.hpp"
#include "scratch_dir.hpp"

namespace {

using gpu2d::Canvas;
using gpu2d::Colour;
using gpu2d::Point;
using gpu2d::Text;
using gpu2d::TextStyle;
using gpu2d::test::at;
using gpu2d::test::expect;
using gpu2d::test::GpuFixture;
using gpu2d::test::near;

/// Pixels from left to right (exclusive) and top to bottom (exclusive).
struct Area {
  int left{};
  int top{};
  int right{};
  int bottom{};
};

int coverage(const gpu2d::image::Bitmap &frame, const Area &area) {
  int covered = 0;
  for (int y = area.top; y < area.bottom; ++y) {
    for (int x = area.left; x < area.right; ++x) {
      covered += at(frame, x, y).a > 64 ? 1 : 0;
    }
  }
  return covered;
}

/// The box of every pixel more than a quarter covered.
Area inked(const gpu2d::image::Bitmap &frame) {
  Area box{64, 64, 0, 0};
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      if (at(frame, x, y).a > 64) {
        box.left = std::min(box.left, x);
        box.right = std::max(box.right, x + 1);
        box.top = std::min(box.top, y);
        box.bottom = std::max(box.bottom, y + 1);
      }
    }
  }
  return box;
}

void measures(Text &text) {
  const TextStyle plain{.size = 24.0f, .tracking = 0.0f};
  const float width = text.measure("Hi", plain);
  expect(width > 10.0f && width < 40.0f, "a short label has a plausible width");
  expect(text.measure("", plain) == 0.0f, "an empty label has no width");
  const TextStyle spaced{.size = 24.0f, .tracking = 0.1f};
  near(text.measure("Hi", spaced), width + 2.0f * 2.4f, "spacing adds per character", 0.01);
  const auto metrics = text.metrics(24.0f);
  expect(metrics.ascent > 0.0f && metrics.descent > 0.0f, "the face has an ascent and descent");
}

void draws(GpuFixture &gpu, Text &text) {
  const TextStyle style{.size = 24.0f, .tracking = 0.0f};
  const float width = text.measure("Hi", style);
  const auto box = text.metrics(24.0f).lineBox();
  const Point origin{8.0f, 10.0f};
  const auto frame = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "Hi", origin, style, Colour{255, 255, 255, 255}), "the label shapes");
  });
  text.retire();
  const int left = 8;
  const int top = 10;
  const int right = left + static_cast<int>(width) + 1;
  const int bottom = top + static_cast<int>(box) + 1;
  expect(coverage(frame, Area{left, top, right, bottom}) > 40, "the label covers its line box");
  expect(coverage(frame, Area{right + 1, 0, 64, 64}) == 0, "nothing is drawn right of its width");
  expect(coverage(frame, Area{0, 0, 64, top}) == 0, "nothing is drawn above its line box");
  expect(coverage(frame, Area{0, 0, left, 64}) == 0, "nothing is drawn left of its origin");
  const auto ink = at(frame, left + 2, top + static_cast<int>(box * 0.5f));
  expect(ink.r == ink.a, "white text reads back premultiplied white");
}

void spacingMovesGlyphs(GpuFixture &gpu, Text &text) {
  const TextStyle spaced{.size = 24.0f, .tracking = 0.5f};
  const float width = text.measure("II", spaced);
  const auto frame = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "II", Point{0.0f, 0.0f}, spaced, Colour{255, 255, 255, 255}),
           "the spaced label shapes");
  });
  text.retire();
  // Half a spacing (6 px) before the first glyph.
  expect(coverage(frame, Area{0, 0, 5, 64}) == 0, "spacing opens before the first character");
  expect(coverage(frame, Area{static_cast<int>(width * 0.5f) - 4, 0,
                              static_cast<int>(width * 0.5f) + 4, 64}) == 0,
         "spacing opens between the characters");
}

void inkMatchesWhatIsDrawn(GpuFixture &gpu, Text &text) {
  const TextStyle style{.size = 24.0f, .tracking = 0.0f};
  const gpu2d::GlyphInk ink = text.ink(U'o', style);
  expect(ink.right > ink.left && ink.top > ink.bottom && ink.bottom >= -1.0f,
         "a lowercase o inks a box sitting on the baseline");
  const gpu2d::GlyphInk dash = text.ink(U'-', style);
  expect(dash.bottom > ink.bottom && dash.top < text.ink(U'H', style).top,
         "a dash inks between the baseline and the capital height");
  const float ascent = text.metrics(24.0f).ascent;
  const auto frame = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "o", Point{10.0f, 10.0f}, style, Colour{255, 255, 255, 255}),
           "the glyph shapes");
  });
  text.retire();
  int left = 64;
  int right = 0;
  int top = 64;
  int bottom = 0;
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      if (at(frame, x, y).a > 64) {
        left = std::min(left, x);
        right = std::max(right, x + 1);
        top = std::min(top, y);
        bottom = std::max(bottom, y + 1);
      }
    }
  }
  const float baseline = 10.0f + ascent;
  near(static_cast<float>(left), 10.0f + ink.left, "the ink starts where its box says", 1.5);
  near(static_cast<float>(right), 10.0f + ink.right, "and ends there", 1.5);
  near(static_cast<float>(top), baseline - ink.top, "its top is the box's", 1.5);
  near(static_cast<float>(bottom), baseline - ink.bottom, "and its bottom", 1.5);
}

void spacesKeepTheirWidth(Text &text) {
  // Cal Sans's space is 164 of 1000 units.
  const TextStyle small{.size = 10.0f, .tracking = 0.0f};
  near(text.measure(" ", small), 1.64f, "a space advances its exact width", 0.02);
  near(text.measure("l l", small), 2.0f * text.measure("l", small) + text.measure(" ", small),
       "a label advances the sum of its characters", 0.01);
}

void glyphsStandAtTheirPens(GpuFixture &gpu, Text &text) {
  // "l " advances 4.548 px at 12 px: whole-pixel glyphs would step 4 or 5.
  const TextStyle style{.size = 12.0f, .tracking = 0.0f};
  const float step = text.measure("l ", style);
  near(step, 4.548f, "an l and a space advance their exact widths", 0.02);
  const auto frame = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "l l l l l", Point{4.0f, 4.0f}, style, Colour{255, 255, 255, 255}),
           "the label shapes");
  });
  text.retire();
  // Each stem's ink-weighted centre, from the columns between its pen and the next stem's.
  std::vector<float> centres;
  for (int stem = 0; stem < 5; ++stem) {
    const float from = 4.0f + static_cast<float>(stem) * step - 1.0f;
    float weight = 0.0f;
    float moment = 0.0f;
    for (int x = 0; x < 64; ++x) {
      const float centre = static_cast<float>(x) + 0.5f;
      if (centre < from || centre >= from + step) {
        continue;
      }
      for (int y = 0; y < 64; ++y) {
        weight += static_cast<float>(at(frame, x, y).a);
        moment += static_cast<float>(at(frame, x, y).a) * centre;
      }
    }
    if (weight > 0.0f) {
      centres.push_back(moment / weight);
    }
  }
  expect(centres.size() == 5, "five stems are drawn");
  for (std::size_t i = 1; i < centres.size(); ++i) {
    near(centres[i] - centres[i - 1], step, "each stem stands one exact step from the last", 0.25);
  }
}

void outlineGrowsTheGlyph(GpuFixture &gpu, Text &text) {
  const TextStyle plain{.size = 24.0f, .tracking = 0.0f};
  const TextStyle outlined{.size = 24.0f, .tracking = 0.0f, .outline = 3.0f};
  const Colour white{255, 255, 255, 255};
  const auto glyph = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "o", Point{20.0f, 10.0f}, plain, white), "the glyph shapes");
  });
  const auto grown = gpu.draw([&](Canvas &canvas) {
    expect(text.draw(canvas, "o", Point{20.0f, 10.0f}, outlined, white), "the outline shapes");
  });
  text.retire();
  const Area inner = inked(glyph);
  const Area outer = inked(grown);
  near(static_cast<float>(inner.left - outer.left), 3.0f, "the outline reaches left of the ink",
       1.0);
  near(static_cast<float>(outer.right - inner.right), 3.0f, "and right of it", 1.0);
  near(static_cast<float>(inner.top - outer.top), 3.0f, "above it", 1.0);
  near(static_cast<float>(outer.bottom - inner.bottom), 3.0f, "and below it", 1.0);
  expect(text.measure("o", outlined) == text.measure("o", plain),
         "an outline does not change the advance");
}

/// The app's side of the toolkit's face, over the face under test.
class Face final : public gpu2d::ui::Typesetter {
public:
  explicit Face(Text &text) : text_{text} {
  }
  [[nodiscard]] float measure(std::string_view label, float size) override {
    return text_.measure(label, TextStyle{.size = size});
  }
  [[nodiscard]] float lineHeight(float size) override {
    return text_.metrics(size).lineBox();
  }
  void draw(Canvas &canvas, std::string_view label, Point topLeft, float size,
            Colour colour) override {
    text_.draw(canvas, label, topLeft, TextStyle{.size = size}, colour);
  }
  void drawOutline(Canvas &canvas, std::string_view label, Point topLeft, float size, float outline,
                   Colour colour) override {
    text_.draw(canvas, label, topLeft, TextStyle{.size = size, .outline = outline}, colour);
  }
  void print(gpu2d::Fingerprint & /*out*/) const override {
  }

private:
  Text &text_;
};

void outlinedLabelReadsOnItsOwnGround(GpuFixture &gpu, Text &text) {
  Face face{text};
  const Colour white{255, 255, 255, 255};
  const Colour black{0, 0, 0, 255};
  const auto frame = gpu.draw([&](Canvas &canvas) {
    face.drawCentredOutlined(canvas, "I", Point{30.0f, 32.0f}, 24.0f, white, 2.0f, black);
  });
  text.retire();
  const Area box = inked(frame);
  const int middle = (box.top + box.bottom) / 2;
  int whites = 0;
  for (int x = box.left; x < box.right; ++x) {
    const auto pixel = at(frame, x, middle);
    whites += pixel.a > 200 && pixel.r > 200 ? 1 : 0;
  }
  const auto edge = at(frame, box.left, middle);
  expect(whites > 0, "the label is drawn in its colour");
  expect(edge.a > 64 && edge.r < 64, "a dark edge stands outside it");
}

void zeroByteIsSteppedOver(GpuFixture &gpu, Text &text) {
  const TextStyle style{.size = 20.0f};
  const std::string_view label{"H\0I", 3};
  expect(text.measure(label, style) >= text.measure("HI", style),
         "the letters on both sides of a zero byte are laid out");
  static_cast<void>(gpu.draw([&](Canvas &canvas) {
    text.draw(canvas, label, Point{10.0f, 10.0f}, style, Colour{255, 255, 255, 255});
  }));
  text.retire();
}

void missingCharacterComesFromAFallback(GpuFixture &gpu, const std::filesystem::path &face,
                                        const std::filesystem::path &block) {
  // Block.ttf has one letter, a square from the baseline to 0.8 em, 1 em wide, in a taller line
  // box.
  const TextStyle style{.size = 20.0f};
  int asked = 0;
  Text text{gpu.device(), face, {}, [&] {
              ++asked;
              return std::vector<std::filesystem::path>{block.parent_path() / "absent.ttf", block};
            }};
  const float own = text.measure("HI", style);
  expect(asked == 0, "no fallback is asked for while the face has every character");
  const std::string_view mixed = "H\xE4\xB8\xADI";
  near(text.measure(mixed, style), own + 20.0f, "a fallback's character advances as its face says",
       0.05);
  const auto frame = gpu.draw([&](Canvas &canvas) {
    expect(
        text.draw(canvas, "\xE4\xB8\xAD", Point{10.0f, 10.0f}, style, Colour{255, 255, 255, 255}),
        "the fallback's character shapes");
  });
  text.retire();
  const Area box = inked(frame);
  const float baseline = 10.0f + text.metrics(20.0f).ascent;
  near(static_cast<float>(box.bottom), baseline, "it stands on the face's baseline", 1.0);
  near(static_cast<float>(box.bottom - box.top), 16.0f, "at its own height", 1.0);
  near(static_cast<float>(box.left), 12.0f, "at its pen", 1.0);
  expect(text.measure("\xD0\x96", style) > 0.0f, "a character no face has still takes room");
  expect(asked == 1, "the fallbacks are named once");
}

void fallbackFilesAreChosen() {
  const gpu2d::test::ScratchDir scratch{GPU2D_TEST_SCRATCH, "faces"};
  const std::filesystem::path root = scratch.path();
  std::filesystem::create_directories(root / "cjk");
  for (const char *name :
       {"cjk/NotoSansCJK-Regular.ttc", "cjk/NotoSansCJK-Bold.ttc", "NotoSansMono-Bold.ttf",
        "NotoSans-Italic.ttf", "NotoSans-Bold.ttf", "CalSans-Regular.ttf", "NotoSans-Bold.txt"}) {
    std::ofstream{root / name} << "x";
  }
  const auto faces = gpu2d::fallbackFaces({root / "absent", root});
  expect(faces == std::vector<std::filesystem::path>{root / "NotoSans-Bold.ttf",
                                                     root / "cjk/NotoSansCJK-Bold.ttc"},
         "each family's bold file, in the families' order");
}

} // namespace

int main(int argc, char **argv) {
  if (argc != 3) {
    std::fprintf(stderr, "usage: render_text_test FACE.ttf BLOCK.ttf\n");
    return 2;
  }
  GpuFixture gpu;
  Text text{gpu.device(), std::filesystem::path{argv[1]},
            gpu2d::FaceOptions{.hinted = false, .kerned = false}};
  measures(text);
  draws(gpu, text);
  spacingMovesGlyphs(gpu, text);
  inkMatchesWhatIsDrawn(gpu, text);
  spacesKeepTheirWidth(text);
  glyphsStandAtTheirPens(gpu, text);
  outlineGrowsTheGlyph(gpu, text);
  outlinedLabelReadsOnItsOwnGround(gpu, text);
  zeroByteIsSteppedOver(gpu, text);
  missingCharacterComesFromAFallback(gpu, argv[1], argv[2]);
  fallbackFilesAreChosen();
  std::printf("text: all checks passed\n");
  return 0;
}
