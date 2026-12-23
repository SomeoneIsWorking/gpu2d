#include "gpu2d/ui/text_fit.hpp"

#include <algorithm>
#include <utility>

namespace gpu2d::ui {
namespace {

constexpr std::string_view ellipsis = "\xE2\x80\xA6";

bool continuation(char byte) noexcept {
  return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

/// The character at byte `at`, a boundary of UTF-8 `text`.
char32_t characterAt(std::string_view text, std::size_t at) noexcept {
  const auto lead = static_cast<unsigned char>(text[at]);
  if (lead < 0x80U) {
    return lead;
  }
  char32_t value = lead < 0xE0U ? lead & 0x1FU : lead < 0xF0U ? lead & 0x0FU : lead & 0x07U;
  for (std::size_t i = at + 1; i < text.size() && continuation(text[i]); ++i) {
    value = (value << 6U) | (static_cast<unsigned char>(text[i]) & 0x3FU);
  }
  return value;
}

/// Chinese and Japanese write no spaces: a line may end after any of their characters.
bool standsAlone(char32_t character) noexcept {
  return (character >= 0x2E80 && character <= 0x9FFF) ||
         (character >= 0xF900 && character <= 0xFAFF) ||
         (character >= 0xFF00 && character <= 0xFF9F) ||
         (character >= 0x20000 && character <= 0x3FFFF);
}

/// Closing marks and small kana, which start no line.
bool endsWord(char32_t character) noexcept {
  constexpr std::u32string_view closing =
      U"\u3001\u3002\u3005\u3009\u300B\u300D\u300F\u3011\u3015\u3041\u3043\u3045\u3047\u3049\u3063"
      U"\u3083\u3085\u3087\u309D\u30A1\u30A3\u30A5\u30A7\u30A9\u30C3\u30E3\u30E5\u30E7\u30FB\u30FC"
      U"\uFF01\uFF09\uFF0C\uFF0E\uFF1A\uFF1B\uFF1F";
  return closing.find(character) != std::u32string_view::npos;
}

/// Opening marks, which end no line.
bool startsWord(char32_t character) noexcept {
  constexpr std::u32string_view opening = U"\u3008\u300A\u300C\u300E\u3010\u3014\uFF08";
  return opening.find(character) != std::u32string_view::npos;
}

/// Where the word at byte `at` ends, the first place after it where a line may.
std::size_t wordEnd(std::string_view text, std::size_t at) noexcept {
  bool breaks = false;
  while (at < text.size() && text[at] != ' ') {
    const char32_t character = characterAt(text, at);
    if (breaks && !endsWord(character)) {
      break;
    }
    at = nextCharacter(text, at);
    breaks = standsAlone(character) && !startsWord(character);
    breaks = breaks || (at < text.size() && text[at] != ' ' && !startsWord(character) &&
                        standsAlone(characterAt(text, at)));
  }
  return at;
}

std::size_t pastSpaces(std::string_view text, std::size_t at) noexcept {
  return std::min(text.find_first_not_of(' ', at), text.size());
}

} // namespace

std::size_t characterStart(std::string_view text, std::size_t at) noexcept {
  if (at >= text.size()) {
    return text.size();
  }
  while (at > 0 && continuation(text[at])) {
    --at;
  }
  return at;
}

std::string fitted(Typesetter &typesetter, std::string_view text, float room, float size) {
  if (typesetter.measure(text, size) <= room) {
    return std::string{text};
  }
  // The longest start, cut at a character boundary, that fits with the ellipsis.
  std::vector<std::size_t> cuts;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (!continuation(text[i])) {
      cuts.push_back(i);
    }
  }
  const auto fits = [&](std::size_t cut) {
    std::string candidate{text.substr(0, cut)};
    candidate += ellipsis;
    return typesetter.measure(candidate, size) <= room;
  };
  std::size_t low = 0;
  std::size_t high = cuts.empty() ? 0 : cuts.size() - 1;
  while (low < high) {
    const std::size_t middle = (low + high + 1) / 2;
    if (fits(cuts[middle])) {
      low = middle;
    } else {
      high = middle - 1;
    }
  }
  std::string kept{text.substr(0, cuts.empty() ? 0 : cuts[low])};
  while (!kept.empty() && kept.back() == ' ') {
    kept.pop_back();
  }
  return kept + std::string{ellipsis};
}

std::string fittedEnd(Typesetter &typesetter, std::string_view text, float room, float size) {
  if (typesetter.measure(text, size) <= room) {
    return std::string{text};
  }
  // The longest end, from a character boundary, that fits after the ellipsis.
  std::vector<std::size_t> cuts;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (!continuation(text[i])) {
      cuts.push_back(i);
    }
  }
  const auto fits = [&](std::size_t cut) {
    std::string candidate{ellipsis};
    candidate += text.substr(cut);
    return typesetter.measure(candidate, size) <= room;
  };
  std::size_t low = 0;
  std::size_t high = cuts.empty() ? 0 : cuts.size() - 1;
  while (low < high) {
    const std::size_t middle = (low + high) / 2;
    if (fits(cuts[middle])) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }
  return std::string{ellipsis} + std::string{text.substr(cuts.empty() ? text.size() : cuts[low])};
}

std::size_t nextCharacter(std::string_view text, std::size_t at) noexcept {
  if (at >= text.size()) {
    return text.size();
  }
  ++at;
  while (at < text.size() && continuation(text[at])) {
    ++at;
  }
  return at;
}

FittedAt fittedAround(Typesetter &typesetter, std::string_view text, std::size_t at, float room,
                      float size) {
  at = characterStart(text, at);
  if (typesetter.measure(text, size) <= room) {
    return FittedAt{std::string{text}, at};
  }
  std::string tail = fittedEnd(typesetter, text, room, size);
  const std::size_t tailFrom = text.size() - (tail.size() - ellipsis.size());
  if (at >= tailFrom) {
    return FittedAt{std::move(tail), ellipsis.size() + at - tailFrom};
  }
  std::string head = fitted(typesetter, text, room, size);
  if (at <= head.size() - ellipsis.size()) {
    return FittedAt{std::move(head), at};
  }
  const float mark = typesetter.measure(ellipsis, size);
  std::string middle = fittedEnd(typesetter, text.substr(0, at), std::max(0.0f, room - mark), size);
  const std::size_t shownAt = middle.size();
  middle += ellipsis;
  return FittedAt{std::move(middle), shownAt};
}

std::vector<std::string_view> broken(Typesetter &typesetter, std::string_view text, float room,
                                     float size) {
  std::vector<std::string_view> lines;
  std::size_t start = pastSpaces(text, 0);
  do {
    std::size_t end = wordEnd(text, start);
    for (std::size_t next = pastSpaces(text, end); next < text.size();
         next = pastSpaces(text, end)) {
      const std::size_t longer = wordEnd(text, next);
      if (typesetter.measure(text.substr(start, longer - start), size) > room) {
        break;
      }
      end = longer;
    }
    lines.push_back(text.substr(start, end - start));
    start = pastSpaces(text, end);
  } while (start < text.size());
  return lines;
}

std::vector<std::string> wrapped(Typesetter &typesetter, std::string_view text, float room,
                                 float size) {
  std::vector<std::string> lines;
  std::size_t from = 0;
  while (from <= text.size()) {
    const std::size_t stop = std::min(text.find('\n', from), text.size());
    const std::string_view paragraph = text.substr(from, stop - from);
    if (!paragraph.empty() || stop < text.size()) {
      for (const std::string_view line : broken(typesetter, paragraph, room, size)) {
        lines.push_back(fitted(typesetter, line, room, size));
      }
    }
    from = stop + 1;
  }
  return lines;
}

} // namespace gpu2d::ui
