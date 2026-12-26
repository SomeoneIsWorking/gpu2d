#include "png_decoder.hpp"

#include <algorithm>
#include <array>
#include <csetjmp>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

#include <png.h>

namespace gpu2d::image {
namespace {

constexpr std::array<std::uint8_t, 8> signature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

/// libpng reading one picture. It leaves a failed call by a jump, so nothing with a destructor
/// lives in the functions that call it. Its simplified reader is not used: libpng 1.6.59's
/// repeats rows of an interlaced picture of 16 bits.
class PngReader {
public:
  explicit PngReader(std::span<const std::byte> bytes)
      : left_{bytes}, png_{png_create_read_struct(PNG_LIBPNG_VER_STRING, this, &PngReader::failed,
                                                  &PngReader::warned)},
        info_{png_ == nullptr ? nullptr : png_create_info_struct(png_)} {
  }
  PngReader(const PngReader &) = delete;
  PngReader &operator=(const PngReader &) = delete;
  ~PngReader() {
    png_destroy_read_struct(&png_, &info_, nullptr);
  }

  /// Reads up to the pixels, which will come as 8-bit RGBA; false when the file is damaged.
  bool readHeader() {
    if (info_ == nullptr) {
      return false;
    }
    if (setjmp(png_jmpbuf(png_)) != 0) {
      return false;
    }
    png_set_read_fn(png_, this, &PngReader::take);
    png_read_info(png_, info_);
    png_set_expand(png_);
    png_set_scale_16(png_);
    png_set_gray_to_rgb(png_);
    png_set_add_alpha(png_, 0xff, PNG_FILLER_AFTER);
    png_set_interlace_handling(png_);
    png_read_update_info(png_, info_);
    return true;
  }

  /// Reads the picture into `rows`, one start a row.
  bool readRows(std::span<png_bytep> rows) {
    if (setjmp(png_jmpbuf(png_)) != 0) {
      return false;
    }
    png_read_image(png_, rows.data());
    png_read_end(png_, nullptr);
    return true;
  }

  [[nodiscard]] std::uint32_t width() const {
    return png_get_image_width(png_, info_);
  }
  [[nodiscard]] std::uint32_t height() const {
    return png_get_image_height(png_, info_);
  }
  [[nodiscard]] std::size_t rowBytes() const {
    return png_get_rowbytes(png_, info_);
  }
  [[nodiscard]] std::string reason() const {
    return reason_.data();
  }

private:
  static void failed(png_structp png, png_const_charp message) {
    auto &self = *static_cast<PngReader *>(png_get_error_ptr(png));
    std::strncpy(self.reason_.data(), message, self.reason_.size() - 1);
    png_longjmp(png, 1);
  }
  static void warned(png_structp /*png*/, png_const_charp /*message*/) {
  }
  static void take(png_structp png, png_bytep to, std::size_t size) {
    auto &self = *static_cast<PngReader *>(png_get_io_ptr(png));
    if (size > self.left_.size()) {
      png_error(png, "the file ends early");
    }
    std::memcpy(to, self.left_.data(), size);
    self.left_ = self.left_.subspan(size);
  }

  std::span<const std::byte> left_;
  std::array<char, 128> reason_{"libpng does not start"};
  png_structp png_;
  png_infop info_;
};

} // namespace

bool isPng(std::span<const std::byte> bytes) noexcept {
  return bytes.size() >= signature.size() &&
         std::ranges::equal(signature, bytes.first(signature.size()), {}, {}, [](std::byte each) {
           return std::to_integer<std::uint8_t>(each);
         });
}

std::optional<Bitmap> decodePng(std::span<const std::byte> bytes, std::string &error) {
  PngReader reader{bytes};
  if (!reader.readHeader()) {
    error = reader.reason();
    return std::nullopt;
  }
  const std::uint64_t row = std::uint64_t{reader.width()} * 4;
  const std::uint64_t size = row * reader.height();
  if (size > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max()) ||
      reader.rowBytes() != row) {
    error = "no room for " + std::to_string(reader.width()) + "x" + std::to_string(reader.height());
    return std::nullopt;
  }
  Bitmap bitmap{.width = static_cast<int>(reader.width()),
                .height = static_cast<int>(reader.height()),
                .rgba = std::vector<std::uint8_t>(static_cast<std::size_t>(size))};
  std::vector<png_bytep> rows;
  rows.reserve(reader.height());
  for (std::size_t at = 0; at < bitmap.rgba.size(); at += static_cast<std::size_t>(row)) {
    rows.push_back(bitmap.rgba.data() + at);
  }
  if (!reader.readRows(rows)) {
    error = reader.reason();
    return std::nullopt;
  }
  return bitmap;
}

} // namespace gpu2d::image
