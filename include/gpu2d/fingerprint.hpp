// fingerprint — FNV-1a folded over what a picture is drawn from, so two inputs that draw alike
// give the same number and the picture is drawn again only when it changes.
#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <string_view>

namespace gpu2d {

class Fingerprint {
public:
  template <typename Value> void add(const Value &value) noexcept {
    const auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(Value)>>(value);
    for (const std::uint8_t byte : bytes) {
      step(byte);
    }
  }
  void add(std::string_view text) noexcept {
    add(text.size());
    for (const char letter : text) {
      step(static_cast<std::uint8_t>(letter));
    }
  }
  template <typename Value> void add(const std::optional<Value> &value) noexcept {
    add(value.has_value());
    if (value) {
      add(*value);
    }
  }
  [[nodiscard]] std::uint64_t value() const noexcept {
    return hash_;
  }

private:
  void step(std::uint8_t byte) noexcept {
    hash_ = (hash_ ^ byte) * 0x100000001b3ULL;
  }
  std::uint64_t hash_{0xcbf29ce484222325ULL};
};

} // namespace gpu2d
