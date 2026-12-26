// Images through SDL3_image and libpng: the PNG encoder's bytes decode to the same pixels, JPEG and
// WebP decode, garbage does not, and resizing keeps the picture.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>
#include <png.h>
#include <webp/encode.h>

#include "gpu2d/image/decode.hpp"
#include "gpu2d/image/png_encoder.hpp"
#include "gpu2d/image/resize.hpp"
#include "gpu2d/image/swatch.hpp"
#include "scratch_dir.hpp"
#include "check.hpp"

namespace {

using gpu2d::image::Bitmap;
using gpu2d::test::expect;
using gpu2d::test::need;

constexpr int side = 8;

/// Left half red, right half blue, the bottom row half transparent.
std::vector<std::uint8_t> picture() {
  std::vector<std::uint8_t> rgba;
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      const bool left = x < side / 2;
      rgba.insert(rgba.end(), {static_cast<std::uint8_t>(left ? 255 : 0), 0,
                               static_cast<std::uint8_t>(left ? 0 : 255),
                               static_cast<std::uint8_t>(y == side - 1 ? 128 : 255)});
    }
  }
  return rgba;
}

std::span<const std::byte> bytes(const std::string &data) {
  return std::as_bytes(std::span{data});
}

bool within(std::uint8_t a, std::uint8_t b, int tolerance) {
  return a - b <= tolerance && b - a <= tolerance;
}

void pngRoundTrip() {
  const std::vector<std::uint8_t> rgba = picture();
  std::string error;
  const std::string png = gpu2d::image::encodePng(rgba, side, side, error);
  expect(png.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0, "the encoder writes a PNG signature");
  const Bitmap decoded = need(gpu2d::image::decode(bytes(png), error), "the PNG decodes");
  expect(decoded.width == side && decoded.height == side, "the PNG keeps its size");
  expect(decoded.rgba == rgba, "the PNG keeps every pixel, alpha included");
  expect(gpu2d::image::encodePng(rgba, side, side + 1, error).empty(),
         "too few pixels for the size encode nothing");
  expect(!error.empty(), "a refused encode says why");
}

/// One way a PNG stores its pixels.
struct PngKind {
  unsigned depth;
  int colour;
  bool interlaced;
  /// One colour is see-through (tRNS), for the kinds without an alpha of their own.
  bool keyed;
};

/// How many entries a palette of `kind` has.
unsigned entriesOf(const PngKind &kind) {
  return 1U << std::min(kind.depth, 4U);
}

/// The sample of channel `channel` at (x, y), in 16 bits whose low byte is far from the high one.
unsigned deepSample(unsigned x, unsigned y, unsigned channel) {
  return ((x * 30U + y * 7U + channel * 60U) % 256U) << 8U | (channel * 90U + 20U);
}

unsigned channelsOf(int colour) {
  switch (colour) {
  case PNG_COLOR_TYPE_RGB:
    return 3;
  case PNG_COLOR_TYPE_RGB_ALPHA:
    return 4;
  case PNG_COLOR_TYPE_GRAY_ALPHA:
    return 2;
  default:
    return 1;
  }
}

/// What a file of `kind` holds at (x, y) for `channel`: an entry's index, or a sample.
unsigned storedSample(const PngKind &kind, unsigned x, unsigned y, unsigned channel) {
  if (kind.colour == PNG_COLOR_TYPE_PALETTE) {
    return (x + y) % entriesOf(kind);
  }
  return deepSample(x, y, channel) >> (16U - kind.depth);
}

std::string madePng(const PngKind &kind) {
  std::string out;
  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct(png);
  png_set_write_fn(
      png, &out,
      [](png_structp to, png_bytep data, std::size_t size) {
        static_cast<std::string *>(png_get_io_ptr(to))
            ->append(reinterpret_cast<const char *>(data), size);
      },
      [](png_structp) {
      });
  png_set_IHDR(png, info, side, side, static_cast<int>(kind.depth), kind.colour,
               kind.interlaced ? PNG_INTERLACE_ADAM7 : PNG_INTERLACE_NONE,
               PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
  if (kind.colour == PNG_COLOR_TYPE_PALETTE) {
    std::vector<png_color> entries;
    entries.reserve(entriesOf(kind));
    for (unsigned entry = 0; entry < entriesOf(kind); ++entry) {
      entries.push_back({static_cast<png_byte>(entry * 16), static_cast<png_byte>(255 - entry * 16),
                         static_cast<png_byte>(entry * 5)});
    }
    png_set_PLTE(png, info, entries.data(), static_cast<int>(entries.size()));
  }
  if (kind.keyed) {
    const png_byte clear = 0;
    const auto stored = [&kind](unsigned channel) {
      return static_cast<png_uint_16>(storedSample(kind, 0, 0, channel));
    };
    png_color_16 key{};
    key.red = stored(0);
    key.green = stored(1);
    key.blue = stored(2);
    key.gray = stored(0);
    png_set_tRNS(png, info, &clear, 1, kind.colour == PNG_COLOR_TYPE_PALETTE ? nullptr : &key);
  }
  png_write_info(png, info);
  const unsigned channels = channelsOf(kind.colour);
  const unsigned bits = kind.depth * channels;
  std::vector<std::vector<png_byte>> rows(side, std::vector<png_byte>((side * bits + 7U) / 8U));
  std::vector<png_bytep> starts;
  for (unsigned y = 0; y < side; ++y) {
    std::vector<png_byte> &row = rows[y];
    for (unsigned at = 0; at < side * channels; ++at) {
      const unsigned sample = storedSample(kind, at / channels, y, at % channels);
      for (unsigned bit = 0; bit < kind.depth; ++bit) {
        const unsigned to = at * kind.depth + bit;
        const unsigned set = (sample >> (kind.depth - 1U - bit)) & 1U;
        row[to / 8U] = static_cast<png_byte>(row[to / 8U] | (set << (7U - to % 8U)));
      }
    }
    starts.push_back(row.data());
  }
  png_write_image(png, starts.data());
  png_write_end(png, info);
  png_destroy_write_struct(&png, &info);
  return out;
}

/// What (x, y) of a file of `kind` looks like.
std::array<int, 4> shown(const PngKind &kind, unsigned x, unsigned y) {
  const bool clear = kind.keyed && [&] {
    for (unsigned channel = 0; channel < channelsOf(kind.colour); ++channel) {
      if (storedSample(kind, x, y, channel) != storedSample(kind, 0, 0, channel)) {
        return false;
      }
    }
    return true;
  }();
  const int alpha = clear ? 0 : 255;
  if (kind.colour == PNG_COLOR_TYPE_PALETTE) {
    const int entry = static_cast<int>(storedSample(kind, x, y, 0));
    return {entry * 16, 255 - entry * 16, entry * 5, alpha};
  }
  const auto level = [&](unsigned channel) {
    const unsigned most = (1U << kind.depth) - 1U;
    return static_cast<int>((storedSample(kind, x, y, channel) * 255U + most / 2U) / most);
  };
  switch (kind.colour) {
  case PNG_COLOR_TYPE_RGB:
    return {level(0), level(1), level(2), alpha};
  case PNG_COLOR_TYPE_RGB_ALPHA:
    return {level(0), level(1), level(2), level(3)};
  case PNG_COLOR_TYPE_GRAY_ALPHA:
    return {level(0), level(0), level(0), level(1)};
  default:
    return {level(0), level(0), level(0), alpha};
  }
}

/// Every form a PNG comes in shows the picture it holds, whatever SDL3_image is linked.
void everyPngKindDecodes() {
  const auto holds = [](const PngKind &kind) {
    const std::string what = std::to_string(kind.depth) + " bits, colour type " +
                             std::to_string(kind.colour) + (kind.interlaced ? ", interlaced" : "") +
                             (kind.keyed ? ", keyed" : "");
    std::string error;
    const Bitmap decoded = need(gpu2d::image::decode(bytes(madePng(kind)), error), what.c_str());
    expect(decoded.width == side && decoded.height == side, what.c_str());
    for (unsigned y = 0; y < side; ++y) {
      for (unsigned x = 0; x < side; ++x) {
        const std::array<int, 4> right = shown(kind, x, y);
        for (std::size_t channel = 0; channel < right.size(); ++channel) {
          const int got =
              decoded.rgba[decoded.offset(static_cast<int>(x), static_cast<int>(y)) + channel];
          expect(std::abs(got - right[channel]) <= 1, what.c_str());
        }
      }
    }
  };
  for (const bool interlaced : {false, true}) {
    for (const bool keyed : {false, true}) {
      for (const unsigned depth : {1, 2, 4, 8, 16}) {
        holds({depth, PNG_COLOR_TYPE_GRAY, interlaced, keyed});
        if (depth <= 8) {
          holds({depth, PNG_COLOR_TYPE_PALETTE, interlaced, keyed});
        }
        if (depth >= 8) {
          holds({depth, PNG_COLOR_TYPE_RGB, interlaced, keyed});
        }
      }
    }
    for (const unsigned depth : {8, 16}) {
      holds({depth, PNG_COLOR_TYPE_GRAY_ALPHA, interlaced, false});
      holds({depth, PNG_COLOR_TYPE_RGB_ALPHA, interlaced, false});
    }
  }
}

void aCutPngIsRefused() {
  const std::string png = madePng({8, PNG_COLOR_TYPE_RGB, false, false});
  std::string error;
  expect(!gpu2d::image::decode(bytes(png.substr(0, 40)), error), "a PNG cut short is refused");
  expect(error.starts_with("cannot decode"), "and says why");
}

void webpDecodes() {
  const std::vector<std::uint8_t> rgba = picture();
  std::uint8_t *encoded = nullptr;
  const std::size_t size = WebPEncodeLosslessRGBA(rgba.data(), side, side, side * 4, &encoded);
  expect(size > 0, "libwebp encodes the fixture");
  const std::string webp{reinterpret_cast<const char *>(encoded), size};
  WebPFree(encoded);
  std::string error;
  const Bitmap decoded = need(gpu2d::image::decode(bytes(webp), error), "the WebP decodes");
  expect(decoded.width == side && decoded.rgba == rgba, "a lossless WebP keeps every pixel");
}

void jpegDecodesFromFile(const std::filesystem::path &dir) {
  const std::vector<std::uint8_t> rgba = picture();
  SDL_Surface *surface = SDL_CreateSurfaceFrom(side, side, SDL_PIXELFORMAT_RGBA32,
                                               const_cast<std::uint8_t *>(rgba.data()), side * 4);
  expect(surface != nullptr, "the fixture wraps as a surface");
  const std::filesystem::path file = dir / "cover.jpg";
  const bool saved = IMG_SaveJPG(surface, file.string().c_str(), 95);
  SDL_DestroySurface(surface);
  expect(saved, "SDL3_image writes the JPEG fixture");
  std::string error;
  const Bitmap decoded = need(gpu2d::image::decodeFile(file, error), "the JPEG decodes");
  expect(decoded.width == side && decoded.height == side, "the JPEG keeps its size");
  const std::size_t red = decoded.offset(1, 1);
  const std::size_t blue = decoded.offset(side - 2, 1);
  expect(within(decoded.rgba[red], 255, 24) && within(decoded.rgba[red + 2], 0, 24),
         "the JPEG's left is red");
  expect(within(decoded.rgba[blue], 0, 24) && within(decoded.rgba[blue + 2], 255, 24),
         "the JPEG's right is blue");
  expect(decoded.rgba[red + 3] == 255, "a JPEG decodes opaque");
}

void refusesGarbage(const std::filesystem::path &dir) {
  std::string error;
  expect(!gpu2d::image::decode(bytes("not an image"), error), "garbage decodes to nothing");
  expect(error.starts_with("cannot decode"), "a garbage decode says why");
  error.clear();
  expect(!gpu2d::image::decodeFile(dir / "missing.png", error),
         "a missing file decodes to nothing");
  expect(error.starts_with("cannot open"), "a missing file says why");
}

void resizes() {
  const Bitmap source{.width = side, .height = side, .rgba = picture()};
  const Bitmap half = gpu2d::image::resized(source, side / 2, side / 4);
  expect(half.width == side / 2 && half.height == side / 4, "resizing gives the asked size");
  expect(half.rgba[0] > 200 && half.rgba[2] < 50, "the left stays red");
  const std::size_t right = half.offset(side / 2 - 1, 0);
  expect(half.rgba[right] < 50 && half.rgba[right + 2] > 200, "the right stays blue");
  expect(gpu2d::image::resized(source, 0, 4).empty(), "a zero size gives nothing");

  // One white column on black, between the pixels a two-tap filter would read at an eighth.
  Bitmap line{.width = 16, .height = 1, .rgba = std::vector<std::uint8_t>(64, 0)};
  line.rgba[line.offset(7, 0)] = 255;
  const Bitmap eighth = gpu2d::image::resized(line, 2, 1);
  const int kept = eighth.rgba[0] + eighth.rgba[eighth.offset(1, 0)];
  expect(kept > 24 && kept < 40, "a reduction averages every pixel it covers");

  const Bitmap wide{.width = 40, .height = 10, .rgba = std::vector<std::uint8_t>(1600, 255)};
  const Bitmap fitted = gpu2d::image::fittedWithin(wide, 20);
  expect(fitted.width == 20 && fitted.height == 5, "fitting scales the longest side down");
  expect(gpu2d::image::fittedWithin(wide, 64).width == 40, "a fitting image is unchanged");
}

void swatchNamesTheColours() {
  const gpu2d::image::Swatch two =
      need(gpu2d::image::swatchOf(Bitmap{.width = side, .height = side, .rgba = picture()}),
           "a coloured picture has a swatch");
  const bool redFirst = two.first.r > 200;
  const gpu2d::Colour red = redFirst ? two.first : two.second;
  const gpu2d::Colour blue = redFirst ? two.second : two.first;
  expect(red.r > 200 && red.b < 50 && blue.b > 200 && blue.r < 50,
         "its two colours are the picture's two");

  // Mostly gray, one green corner: the gray never counts.
  Bitmap gray{.width = side, .height = side, .rgba = std::vector<std::uint8_t>(256, 120)};
  expect(!gpu2d::image::swatchOf(gray), "a gray picture has none");
  for (int x = 0; x < 3; ++x) {
    gray.rgba[gray.offset(x, 0) + 1] = 220;
    gray.rgba[gray.offset(x, 0) + 3] = 255;
  }
  for (std::size_t at = 3; at < gray.rgba.size(); at += 4) {
    gray.rgba[at] = 255;
  }
  const auto one = gpu2d::image::swatchOf(gray);
  expect(one && one->first.g > one->first.r && one->second.g == one->first.g,
         "a picture of one colour repeats it");
  expect(!gpu2d::image::swatchOf(Bitmap{}), "no pixels, no swatch");
}

} // namespace

int main() {
  const gpu2d::test::ScratchDir scratch{GPU2D_TEST_SCRATCH, "image"};
  pngRoundTrip();
  everyPngKindDecodes();
  aCutPngIsRefused();
  webpDecodes();
  jpegDecodesFromFile(scratch.path());
  refusesGarbage(scratch.path());
  resizes();
  swatchNamesTheColours();
  std::printf("image: all checks passed\n");
  return 0;
}
