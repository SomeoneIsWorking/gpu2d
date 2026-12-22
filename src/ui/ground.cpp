#include "gpu2d/ui/ground.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace gpu2d::ui {
namespace {

/// The mesh's cells across and down: enough that a wash's curve shows no corners.
constexpr std::size_t cellsAcross = 16;
constexpr std::size_t cellsDown = 10;
/// How far a wash reaches from its corner, as shares of the area.
constexpr float reachAcross = 0.75f;
constexpr float reachDown = 0.85f;

/// A wash's strength `across` and `down` from its corner, both 0 to 1.
float washAt(float across, float down) noexcept {
  const float far = std::hypot(across / reachAcross, down / reachDown);
  const float left = std::clamp(1.0f - far, 0.0f, 1.0f);
  return left * left * (3.0f - 2.0f * left);
}

Colour over(Colour under, Colour wash, float strength) noexcept {
  const float alpha = static_cast<float>(wash.a) / 255.0f * strength;
  wash.a = under.a;
  return mix(under, wash, alpha);
}

} // namespace

Ground Ground::of(const Palette &colours) noexcept {
  return Ground{colours.ground, colours.ground, colours.washStart, colours.washEnd};
}

Colour Ground::at(float x, float y) const noexcept {
  const Colour base = mix(top, bottom, y);
  return over(over(base, washStart, washAt(x, y)), washEnd, washAt(1.0f - x, 1.0f - y));
}

void paintGround(Canvas &canvas, const Rect &area, const Ground &ground, float alpha) {
  std::array<Vertex, (cellsAcross + 1) * (cellsDown + 1)> vertices{};
  for (std::size_t row = 0; row <= cellsDown; ++row) {
    for (std::size_t column = 0; column <= cellsAcross; ++column) {
      const float x = static_cast<float>(column) / static_cast<float>(cellsAcross);
      const float y = static_cast<float>(row) / static_cast<float>(cellsDown);
      const Colour colour = faded(ground.at(x, y), alpha);
      vertices[row * (cellsAcross + 1) + column] = Vertex{area.x + area.width * x,
                                                          area.y + area.height * y,
                                                          0.0f,
                                                          0.0f,
                                                          colour.r,
                                                          colour.g,
                                                          colour.b,
                                                          colour.a};
    }
  }
  std::array<std::uint32_t, cellsAcross * cellsDown * 6> indices{};
  std::size_t next = 0;
  for (std::size_t row = 0; row < cellsDown; ++row) {
    for (std::size_t column = 0; column < cellsAcross; ++column) {
      const auto corner = static_cast<std::uint32_t>(row * (cellsAcross + 1) + column);
      const auto below = corner + static_cast<std::uint32_t>(cellsAcross + 1);
      for (const std::uint32_t index : {corner, corner + 1, below + 1, corner, below + 1, below}) {
        indices[next++] = index;
      }
    }
  }
  canvas.mesh(TextureView{}, vertices, indices);
}

} // namespace gpu2d::ui
