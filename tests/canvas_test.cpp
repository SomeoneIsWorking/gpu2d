// The canvas through the shipping pipelines on a real device: each primitive drawn offscreen and
// read back, checked pixel by pixel. Values read back are premultiplied.
#include "gpu2d/canvas.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>

#include "gpu_fixture.hpp"
#include "gpu2d/texture.hpp"

namespace {

using gpu2d::BlendMode;
using gpu2d::Canvas;
using gpu2d::Colour;
using gpu2d::Point;
using gpu2d::Rect;
using gpu2d::Transform;
using gpu2d::test::expect;
using gpu2d::test::expectPixel;
using gpu2d::test::GpuFixture;
using gpu2d::test::Pixel;

constexpr Colour red{255, 0, 0, 255};
constexpr Pixel clear{0, 0, 0, 0};
constexpr Pixel opaqueRed{255, 0, 0, 255};

void roundedRect(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.fillRoundRect(Rect{10.5f, 10.0f, 40.0f, 30.0f}, 10.0f, red);
  });
  expectPixel(frame, 30, 25, opaqueRed, "a rounded rectangle's inside is filled");
  expectPixel(frame, 30, 45, clear, "below it is untouched");
  expectPixel(frame, 11, 11, clear, "its cut corner is untouched");
  // Pixel 10 spans 10 to 11 and the edge is at 10.5: half covered.
  expectPixel(frame, 10, 25, Pixel{128, 0, 0, 128}, "its edge is antialiased", 3);
}

void strokedRect(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.strokeRoundRect(Rect{8.0f, 8.0f, 48.0f, 48.0f}, 8.0f, 4.0f, red);
  });
  expectPixel(frame, 32, 9, opaqueRed, "the stroke lies inside the edge");
  expectPixel(frame, 32, 32, clear, "the middle stays empty");
  expectPixel(frame, 32, 13, clear, "the stroke is four pixels wide");
}

void gradientRunsAcross(GpuFixture &gpu) {
  constexpr Colour blue{0, 0, 255, 255};
  const auto frame = gpu.draw([&](Canvas &canvas) {
    // Drawn at twice the size: the gradient follows the transform.
    canvas.pushTransform(Transform{2.0f, Point{}});
    const Rect box{2.0f, 2.0f, 28.0f, 8.0f};
    canvas.fillRoundRect(box, 0.0f, gpu2d::Gradient::across(box, red, blue));
    canvas.popTransform();
  });
  expectPixel(frame, 5, 12, Pixel{252, 0, 3, 255}, "a gradient starts in its first colour", 6);
  expectPixel(frame, 32, 12, Pixel{126, 0, 129, 255}, "its middle is half of each", 6);
  expectPixel(frame, 58, 12, Pixel{5, 0, 250, 255}, "it ends in its second", 6);
}

void softRectFades(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.fillSoftRect(Rect{20.0f, 20.0f, 24.0f, 24.0f}, 4.0f, 12.0f, red);
  });
  expectPixel(frame, 32, 32, opaqueRed, "a soft rectangle's middle is whole");
  expectPixel(frame, 19, 32, Pixel{118, 0, 0, 118}, "its edge is half there", 14);
  expectPixel(frame, 10, 32, clear, "it ends half its softness outside the edge");
}

void circleAndRingGap(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    // Clockwise on screen from +x: right, down, left, up; the up-right quarter is left open.
    canvas.ring(gpu2d::Ring{.centre = Point{32.0f, 32.0f},
                            .inner = 10.0f,
                            .outer = 16.0f,
                            .startDegrees = 0.0f,
                            .endDegrees = 270.0f},
                red);
    canvas.fillCircle(Point{32.0f, 32.0f}, 4.0f, red);
  });
  expectPixel(frame, 22, 41, opaqueRed, "the ring covers the lower left");
  expectPixel(frame, 45, 32, opaqueRed, "the ring starts at +x");
  expectPixel(frame, 41, 22, clear, "the ring's gap is in the upper right");
  expectPixel(frame, 32, 26, clear, "the ring's hole is empty");
  expectPixel(frame, 32, 32, opaqueRed, "the circle fills the centre");
}

void lineAndTriangle(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.line(Point{8.0f, 10.0f}, Point{56.0f, 10.0f}, 4.0f, red);
    canvas.triangle(Point{0.0f, 64.0f}, Point{64.0f, 64.0f}, Point{0.0f, 20.0f}, red);
  });
  expectPixel(frame, 32, 10, opaqueRed, "the line is drawn");
  expectPixel(frame, 32, 14, clear, "the line is four pixels thick");
  expectPixel(frame, 4, 60, opaqueRed, "the triangle covers its corner");
  expectPixel(frame, 60, 24, clear, "the triangle stops at its hypotenuse");
}

void scissor(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.pushClip(Rect{0.0f, 0.0f, 32.0f, 64.0f});
    canvas.pushClip(Rect{16.0f, 0.0f, 48.0f, 64.0f});
    canvas.fillRect(Rect{0.0f, 0.0f, 64.0f, 32.0f}, red);
    canvas.popClip();
    canvas.fillRect(Rect{0.0f, 32.0f, 64.0f, 32.0f}, red);
    canvas.popClip();
  });
  expectPixel(frame, 20, 10, opaqueRed, "inside both clips is drawn");
  expectPixel(frame, 10, 10, clear, "the inner clip cuts the left");
  expectPixel(frame, 40, 10, clear, "the outer clip still cuts the right");
  expectPixel(frame, 10, 40, opaqueRed, "popping restores the outer clip");
  expectPixel(frame, 40, 40, clear, "the outer clip holds after the pop");
}

void blend(GpuFixture &gpu) {
  const auto frame = gpu.draw(
      [](Canvas &canvas) {
        canvas.fillRect(Rect{0.0f, 0.0f, 32.0f, 64.0f}, Colour{255, 0, 0, 128});
        canvas.setBlend(BlendMode::Replace);
        canvas.fillRect(Rect{32.0f, 0.0f, 32.0f, 64.0f}, Colour{255, 0, 0, 128});
      },
      Colour{0, 0, 255, 255});
  expectPixel(frame, 16, 32, Pixel{128, 0, 127, 255}, "over blends with what is below");
  expectPixel(frame, 48, 32, Pixel{128, 0, 0, 128}, "replace writes the source alone");
}

void transform(GpuFixture &gpu) {
  const auto frame = gpu.draw([](Canvas &canvas) {
    canvas.pushTransform(Transform::translate(Point{20.0f, 20.0f}));
    canvas.pushTransform(Transform::scaleAbout(Point{0.0f, 0.0f}, 2.0f));
    canvas.fillRect(Rect{0.0f, 0.0f, 10.0f, 10.0f}, red);
    canvas.popTransform();
    canvas.popTransform();
    canvas.fillRect(Rect{0.0f, 0.0f, 4.0f, 4.0f}, red);
  });
  expectPixel(frame, 21, 21, opaqueRed, "the shape moves by the outer translation");
  expectPixel(frame, 38, 38, opaqueRed, "and grows by the inner scale");
  expectPixel(frame, 41, 41, clear, "and stops at twice its size");
  expectPixel(frame, 18, 30, clear, "nothing is left at the untransformed place");
  expectPixel(frame, 2, 2, opaqueRed, "popping restores the identity");
}

void textureTint(GpuFixture &gpu) {
  // Top left red, top right green, bottom left blue, bottom right half-transparent white.
  constexpr std::array<std::uint8_t, 16> checker{255, 0, 0,   255, 0,   255, 0,   255,
                                                 0,   0, 255, 255, 255, 255, 255, 128};
  const gpu2d::Texture texture{gpu.device(), checker, 2, 2, gpu2d::Filter::Nearest};
  const auto frame = gpu.draw([&texture](Canvas &canvas) {
    canvas.image(texture.view(), Rect{0.0f, 0.0f, 2.0f, 2.0f}, Rect{0.0f, 0.0f, 64.0f, 64.0f},
                 Colour{255, 255, 255, 255});
    canvas.image(texture.view(), Rect{0.0f, 0.0f, 1.0f, 1.0f}, Rect{0.0f, 0.0f, 16.0f, 16.0f},
                 Colour{0, 255, 255, 128});
  });
  expectPixel(frame, 40, 10, Pixel{0, 255, 0, 255}, "the source's top right lands top right");
  expectPixel(frame, 10, 40, Pixel{0, 0, 255, 255}, "its bottom left lands bottom left");
  expectPixel(frame, 50, 50, Pixel{128, 128, 128, 128}, "straight alpha is premultiplied");
  // Red tinted cyan is black; at half alpha over red it halves the red.
  expectPixel(frame, 8, 8, Pixel{127, 0, 0, 255}, "the tint multiplies the texture");
}

void renderTargetReadBack(GpuFixture &gpu) {
  const gpu2d::RenderTarget other{gpu.device(), 8, 4};
  gpu.canvas().begin(other.surface(), Colour{10, 20, 30, 255});
  const auto frame = gpu.submit(other);
  expect(frame.width == 8 && frame.height == 4, "the read back has the target's size");
  expectPixel(frame, 7, 3, Pixel{10, 20, 30, 255}, "the read back has the cleared colour", 0);
}

void blurSpreads(GpuFixture &gpu) {
  const gpu2d::RenderTarget scene{gpu.device(), GpuFixture::size, GpuFixture::size};
  gpu.canvas().begin(scene.surface(), Colour{0, 0, 0, 255});
  gpu.canvas().fillRect(Rect{30.0f, 0.0f, 4.0f, 64.0f}, Colour{255, 255, 255, 255});
  const auto frame = gpu.draw([&scene](Canvas &canvas) {
    canvas.image(scene.view(), Rect{0.0f, 0.0f, 64.0f, 64.0f}, Rect{0.0f, 0.0f, 64.0f, 64.0f},
                 Colour{255, 255, 255, 255});
    canvas.blurBehind(gpu2d::Backdrop{.scene = &scene,
                                      .body = Rect{8.0f, 16.0f, 48.0f, 32.0f},
                                      .radius = 16.0f,
                                      .sigma = 4.0f,
                                      .opacity = 1.0f});
  });
  const Pixel beside = gpu2d::test::at(frame, 26, 32);
  expect(beside.r > 20 && beside.r < 200, "the blur spreads the stripe sideways");
  expect(beside.a == 255, "the blur keeps an opaque scene opaque");
  expect(gpu2d::test::at(frame, 31, 32).r < 250, "the blur softens the stripe itself");
  expectPixel(frame, 26, 8, Pixel{0, 0, 0, 255}, "above the body the scene is sharp", 0);
  expectPixel(frame, 31, 8, Pixel{255, 255, 255, 255}, "the stripe is sharp outside the body", 0);
  expectPixel(frame, 9, 17, Pixel{0, 0, 0, 255}, "the mask's corner shows the scene", 0);
}

void layerReplays(GpuFixture &gpu) {
  const gpu2d::RenderTarget layer{gpu.device(), GpuFixture::size, GpuFixture::size};
  const Colour blue{0, 0, 255, 255};
  const Colour halfRed{255, 0, 0, 128};
  const auto first = gpu.draw([&](Canvas &canvas) {
    canvas.fillRect(Rect{0.0f, 0.0f, 64.0f, 64.0f}, blue);
    canvas.pushTransform(Transform::translate(Point{8.0f, 0.0f}));
    canvas.drawLayer(layer.surface(), [&canvas, halfRed] {
      canvas.fillRect(Rect{0.0f, 0.0f, 16.0f, 16.0f}, halfRed);
    });
    canvas.popTransform();
    canvas.cover(layer.view());
    canvas.fillRect(Rect{40.0f, 40.0f, 8.0f, 8.0f}, red);
  });
  const Pixel over = gpu2d::test::at(first, 12, 8);
  expect(over.r > 120 && over.r < 136 && over.b > 120 && over.b < 136 && over.a == 255,
         "the layer's half red lies over the blue under it");
  expectPixel(first, 4, 8, Pixel{0, 0, 255, 255}, "the layer took the transform", 0);
  expectPixel(first, 44, 44, opaqueRed, "draws after the layer reach the target", 0);
  const auto second = gpu.draw([&](Canvas &canvas) {
    canvas.fillRect(Rect{0.0f, 0.0f, 64.0f, 64.0f}, blue);
    canvas.cover(layer.view());
  });
  expectPixel(second, 12, 8, over, "a later frame replays the layer as drawn", 1);
}

void layerRedrawsWhenAsked(GpuFixture &gpu) {
  gpu2d::Layer layer;
  int drawn = 0;
  Colour colour = red;
  const auto paint = [&drawn, &colour](Canvas &canvas) {
    ++drawn;
    canvas.fillRect(Rect{0.0f, 0.0f, 16.0f, 16.0f}, colour);
  };
  static_cast<void>(gpu.draw([&](Canvas &canvas) {
    canvas.layer(layer, false, [&] {
      paint(canvas);
    });
  }));
  const auto kept = gpu.draw([&](Canvas &canvas) {
    canvas.layer(layer, false, [&] {
      paint(canvas);
    });
  });
  expect(drawn == 1, "an unchanged layer is drawn once");
  expectPixel(kept, 8, 8, opaqueRed, "and replayed", 0);
  colour = Colour{0, 255, 0, 255};
  const auto changed = gpu.draw([&](Canvas &canvas) {
    canvas.layer(layer, true, [&] {
      paint(canvas);
    });
  });
  expect(drawn == 2, "a changed layer is drawn again");
  expectPixel(changed, 8, 8, Pixel{0, 255, 0, 255}, "with what changed", 0);
  const auto moved = gpu.draw([&](Canvas &canvas) {
    canvas.pushTransform(Transform::translate(Point{20.0f, 0.0f}));
    canvas.layer(layer, false, [&] {
      paint(canvas);
    });
    canvas.popTransform();
  });
  expect(drawn == 3, "a moved layer is drawn again");
  expectPixel(moved, 28, 8, Pixel{0, 255, 0, 255}, "where it moved to", 0);
}

void layerKeepsItsArea(GpuFixture &gpu) {
  gpu2d::Layer layer;
  int drawn = 0;
  const auto paint = [&drawn](Canvas &canvas) {
    ++drawn;
    canvas.fillRect(Rect{8.0f, 8.0f, 16.0f, 16.0f}, red);
    canvas.fillRect(Rect{40.0f, 40.0f, 8.0f, 8.0f}, red);
  };
  const Rect area{7.5f, 8.0f, 16.0f, 16.0f};
  static_cast<void>(gpu.draw([&](Canvas &canvas) {
    canvas.layer(layer, area, false, [&] {
      paint(canvas);
    });
  }));
  const auto kept = gpu.draw([&](Canvas &canvas) {
    canvas.layer(layer, area, false, [&] {
      paint(canvas);
    });
  });
  expect(drawn == 1, "an unchanged area layer is drawn once");
  expectPixel(kept, 8, 8, opaqueRed, "its area is replayed where it was drawn", 0);
  expectPixel(kept, 23, 23, opaqueRed, "to the area's far corner", 0);
  expectPixel(kept, 44, 44, clear, "what was drawn outside the area is not kept", 0);
  const auto moved = gpu.draw([&](Canvas &canvas) {
    canvas.pushClip(Rect{0.0f, 0.0f, 32.0f, 64.0f});
    canvas.pushTransform(Transform::translate(Point{20.0f, 0.0f}));
    canvas.layer(layer, area, false, [&] {
      paint(canvas);
    });
    canvas.popTransform();
    canvas.popClip();
  });
  expect(drawn == 2, "a moved area layer is drawn again");
  expectPixel(moved, 30, 12, opaqueRed, "where it moved to", 0);
  expectPixel(moved, 36, 12, clear, "and the clip cuts its cover", 0);
}

} // namespace

void upscaledKeepsItsEdge(GpuFixture &gpu) {
  // Two black columns, then two white, four rows down.
  std::array<std::uint8_t, 64> halves{};
  for (std::size_t texel = 0; texel < 16; ++texel) {
    const std::uint8_t level = texel % 4 < 2 ? 0 : 255;
    halves[texel * 4] = level;
    halves[texel * 4 + 1] = level;
    halves[texel * 4 + 2] = level;
    halves[texel * 4 + 3] = 255;
  }
  const gpu2d::Texture texture{gpu.device(), halves, 4, 4, gpu2d::Filter::Nearest};
  const auto frame = gpu.draw([&texture](Canvas &canvas) {
    canvas.upscaled(texture.view(), Rect{0.0f, 0.0f, 64.0f, 64.0f}, std::nullopt);
  });
  expectPixel(frame, 4, 32, Pixel{0, 0, 0, 255}, "the dark side stays dark");
  expectPixel(frame, 60, 32, Pixel{255, 255, 255, 255}, "the light side stays light");
  expectPixel(frame, 22, 32, Pixel{0, 0, 0, 255}, "the edge does not ring below black");
  expectPixel(frame, 42, 32, Pixel{255, 255, 255, 255}, "nor above white");
}

void sharpenedUpscaleLiftsItsPeak(GpuFixture &gpu) {
  // A light texel on grey, enlarged by half.
  std::array<std::uint8_t, 64> dot{};
  for (std::size_t texel = 0; texel < 16; ++texel) {
    const std::uint8_t level = texel == 5 ? 192 : 64;
    dot[texel * 4] = level;
    dot[texel * 4 + 1] = level;
    dot[texel * 4 + 2] = level;
    dot[texel * 4 + 3] = 255;
  }
  const gpu2d::Texture texture{gpu.device(), dot, 4, 4, gpu2d::Filter::Nearest};
  const auto upscale = [&gpu, &texture](std::optional<float> stops) {
    return gpu.draw([&texture, stops](Canvas &canvas) {
      canvas.upscaled(texture.view(), Rect{0.0f, 0.0f, 6.0f, 6.0f}, stops);
    });
  };
  const auto plain = upscale(std::nullopt);
  const auto soft = upscale(2.0f);
  const auto sharp = upscale(0.0f);
  const int peak = gpu2d::test::at(plain, 2, 2).r;
  expect(gpu2d::test::at(soft, 2, 2).r > peak, "sharpening lifts the dot's peak");
  expect(gpu2d::test::at(sharp, 2, 2).r > gpu2d::test::at(soft, 2, 2).r,
         "0 stops sharpens more than 2");
  expectPixel(sharp, 5, 5, gpu2d::test::at(plain, 5, 5), "flat grey stays as it was", 1);
}

int main() {
  GpuFixture gpu;
  roundedRect(gpu);
  strokedRect(gpu);
  gradientRunsAcross(gpu);
  softRectFades(gpu);
  circleAndRingGap(gpu);
  lineAndTriangle(gpu);
  scissor(gpu);
  blend(gpu);
  transform(gpu);
  textureTint(gpu);
  renderTargetReadBack(gpu);
  blurSpreads(gpu);
  layerReplays(gpu);
  layerRedrawsWhenAsked(gpu);
  layerKeepsItsArea(gpu);
  upscaledKeepsItsEdge(gpu);
  sharpenedUpscaleLiftsItsPeak(gpu);
  std::printf("canvas: all checks passed\n");
  return 0;
}
