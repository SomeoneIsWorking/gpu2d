#include "gpu2d/text.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

#include <hb-ot.h>

#include "gpu2d/gpu_error.hpp"

namespace gpu2d {
namespace {

std::size_t codepointsIn(std::string_view text) {
  return static_cast<std::size_t>(std::ranges::count_if(text, [](char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0U) != 0x80U;
  }));
}

int quarterPixels(float size) {
  return std::max(static_cast<int>(std::lround(size * 4.0f)), 1);
}

int outlinePixels(float outline) {
  return std::max(static_cast<int>(std::lround(outline)), 0);
}

/// The character at `next`, stepped over; a zero byte is one, which SDL_StepUTF8 stays on.
char32_t stepCharacter(const char *&next, std::size_t &left) {
  if (*next == '\0') {
    ++next;
    --left;
    return U'\0';
  }
  return static_cast<char32_t>(SDL_StepUTF8(&next, &left));
}

/// Whether `codepoint` belongs with the character before it: a combining mark, a joiner or a
/// variation selector.
bool continuesCharacter(char32_t codepoint) {
  switch (hb_unicode_general_category(hb_unicode_funcs_get_default(), codepoint)) {
  case HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK:
  case HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK:
  case HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK:
  case HB_UNICODE_GENERAL_CATEGORY_FORMAT:
    return true;
  default:
    return false;
  }
}

/// A variable face's named instance whose weight is nearest to bold, counted from 1; 0 for a face
/// without any. A variable file opened as it is stands at its lightest.
int boldInstance(hb_face_t *face) {
  constexpr float bold = 700.0f;
  hb_ot_var_axis_info_t weight;
  if (hb_ot_var_find_axis_info(face, HB_OT_TAG_VAR_AXIS_WEIGHT, &weight) == 0) {
    return 0;
  }
  int nearest = 0;
  float distance = std::numeric_limits<float>::max();
  const unsigned int instances = hb_ot_var_get_named_instance_count(face);
  for (unsigned int i = 0; i < instances; ++i) {
    std::vector<float> coordinates(hb_ot_var_get_axis_count(face));
    auto count = static_cast<unsigned int>(coordinates.size());
    hb_ot_var_named_instance_get_design_coords(face, i, &count, coordinates.data());
    const float off = std::abs(coordinates.at(weight.axis_index) - bold);
    if (off < distance) {
      distance = off;
      nearest = static_cast<int>(i) + 1;
    }
  }
  return nearest;
}

/// FreeType names an instance in the upper half of a face number.
constexpr int instanceStep = 0x10000;

} // namespace

void Text::FontClose::operator()(TTF_Font *font) const noexcept {
  TTF_CloseFont(font);
}

void Text::TextDestroy::operator()(TTF_Text *text) const noexcept {
  TTF_DestroyText(text);
}

void Text::ShaperFaceDestroy::operator()(hb_face_t *face) const noexcept {
  hb_face_destroy(face);
}

void Text::ShaperFontDestroy::operator()(hb_font_t *font) const noexcept {
  hb_font_destroy(font);
}

Text::Text(SDL_GPUDevice &device, const std::filesystem::path &face, FaceOptions options,
           Fallbacks fallbacks)
    : options_{options}, fallbacks_{std::move(fallbacks)} {
  if (!TTF_Init()) {
    throw GpuError{"cannot start SDL_ttf"};
  }
  ttfUp_ = true;
  engine_ = TTF_CreateGPUTextEngine(&device);
  if (engine_ == nullptr) {
    TTF_Quit();
    throw GpuError{"cannot start the GPU text engine"};
  }
  if (std::optional<Face> opened = open(face)) {
    faces_.push_back(std::move(*opened));
  }
  // Opening one size checks the file now rather than at the first label.
  if (faces_.empty() || font(faces_.front(), 16.0f) == nullptr) {
    faces_.clear();
    TTF_DestroyGPUTextEngine(engine_);
    TTF_Quit();
    throw GpuError{"cannot read the face " + face.string()};
  }
}

Text::~Text() {
  runs_.clear();
  faces_.clear();
  TTF_DestroyGPUTextEngine(engine_);
  if (ttfUp_) {
    TTF_Quit();
  }
}

std::optional<Text::Face> Text::open(const std::filesystem::path &file) {
  hb_blob_t *blob = hb_blob_create_from_file_or_fail(file.string().c_str());
  if (blob == nullptr) {
    return std::nullopt;
  }
  Face out;
  out.file = file;
  out.shaperFace.reset(hb_face_create(blob, 0));
  hb_blob_destroy(blob);
  if (hb_face_get_glyph_count(out.shaperFace.get()) == 0) {
    return std::nullopt;
  }
  out.instance = boldInstance(out.shaperFace.get());
  return out;
}

std::size_t Text::faceOf(char32_t codepoint) {
  constexpr float anySize = 16.0f;
  for (std::size_t i = 0;; ++i) {
    if (i == faces_.size()) {
      if (!fallbacks_) {
        return 0;
      }
      for (const std::filesystem::path &file : std::exchange(fallbacks_, {})()) {
        std::optional<Face> opened = open(file);
        if (opened && font(*opened, anySize) != nullptr) {
          faces_.push_back(std::move(*opened));
        }
      }
      if (i == faces_.size()) {
        return 0;
      }
    }
    hb_codepoint_t glyph = 0;
    if (hb_font_get_nominal_glyph(shaper(faces_[i], anySize), codepoint, &glyph) != 0) {
      return i;
    }
  }
}

TTF_Font *Text::font(Face &face, float size, int outline) const {
  const std::pair<int, int> key{quarterPixels(size), outline};
  const auto found = face.fonts.find(key);
  if (found != face.fonts.end()) {
    return found->second.get();
  }
  const SDL_PropertiesID how = SDL_CreateProperties();
  SDL_SetStringProperty(how, TTF_PROP_FONT_CREATE_FILENAME_STRING, face.file.string().c_str());
  SDL_SetFloatProperty(how, TTF_PROP_FONT_CREATE_SIZE_FLOAT, static_cast<float>(key.first) / 4.0f);
  SDL_SetNumberProperty(how, TTF_PROP_FONT_CREATE_FACE_NUMBER,
                        static_cast<Sint64>(face.instance) * instanceStep);
  Font opened{TTF_OpenFontWithProperties(how)};
  SDL_DestroyProperties(how);
  if (opened == nullptr) {
    return nullptr;
  }
  TTF_SetFontHinting(opened.get(), options_.hinted ? TTF_HINTING_LIGHT : TTF_HINTING_NONE);
  TTF_SetFontKerning(opened.get(), options_.kerned);
  if (outline > 0 && !TTF_SetFontOutline(opened.get(), outline)) {
    return nullptr;
  }
  return face.fonts.emplace(key, std::move(opened)).first->second.get();
}

LineMetrics Text::metrics(float size) {
  TTF_Font *face = font(faces_.front(), size);
  if (face == nullptr) {
    return {};
  }
  return LineMetrics{static_cast<float>(TTF_GetFontAscent(face)),
                     static_cast<float>(-TTF_GetFontDescent(face))};
}

GlyphInk Text::ink(char32_t codepoint, const TextStyle &style) {
  TTF_Font *face = font(faces_.at(faceOf(codepoint)), style.size);
  int minX = 0;
  int maxX = 0;
  int minY = 0;
  int maxY = 0;
  int advance = 0;
  if (face == nullptr || !TTF_GetGlyphMetrics(face, static_cast<Uint32>(codepoint), &minX, &maxX,
                                              &minY, &maxY, &advance)) {
    return {};
  }
  return GlyphInk{static_cast<float>(minX), static_cast<float>(maxX), static_cast<float>(minY),
                  static_cast<float>(maxY)};
}

float Text::measure(std::string_view text, const TextStyle &style) {
  if (text.empty()) {
    return 0.0f;
  }
  return layout(text, style).advance;
}

hb_font_t *Text::shaper(Face &face, float size) {
  const int key = quarterPixels(size);
  const auto found = face.shapers.find(key);
  if (found != face.shapers.end()) {
    return found->second.get();
  }
  ShaperFont made{hb_font_create(face.shaperFace.get())};
  // 26.6 fixed point, at the quarter pixel SDL3_ttf opened the face at.
  const int scale = key * 16;
  hb_font_set_scale(made.get(), scale, scale);
  if (face.instance > 0) {
    hb_font_set_var_named_instance(made.get(), static_cast<unsigned int>(face.instance) - 1);
  }
  return face.shapers.emplace(key, std::move(made)).first->second.get();
}

const Text::Layout &Text::layout(std::string_view text, const TextStyle &style) {
  LayoutKey key{quarterPixels(style.size), std::bit_cast<std::uint32_t>(style.tracking),
                std::string{text}};
  auto found = layouts_.find(key);
  if (found == layouts_.end()) {
    found = layouts_.emplace(std::move(key), Laid{}).first;
    // The characters view the label the map keeps, which stays put while the entry lives.
    found->second.layout = shape(std::get<2>(found->first), style);
  }
  found->second.used = true;
  return found->second.layout;
}

Text::Layout Text::shape(std::string_view text, const TextStyle &style) {
  Layout out;
  const char *next = text.data();
  std::size_t left = text.size();
  std::size_t start = 0;
  std::size_t face = 0;
  while (left > 0) {
    const std::size_t at = text.size() - left;
    const char32_t codepoint = stepCharacter(next, left);
    if (at > 0 && continuesCharacter(codepoint)) {
      continue;
    }
    const std::size_t has = faceOf(codepoint);
    if (has != face) {
      shapeSpan(text, start, at, face, style, out);
      start = at;
      face = has;
    }
  }
  shapeSpan(text, start, text.size(), face, style, out);
  out.advance += style.tracking * style.size * static_cast<float>(codepointsIn(text));
  return out;
}

void Text::shapeSpan(std::string_view text, std::size_t start, std::size_t end, std::size_t face,
                     const TextStyle &style, Layout &out) {
  if (start == end) {
    return;
  }
  std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)> buffer{hb_buffer_create(),
                                                                    &hb_buffer_destroy};
  hb_buffer_add_utf8(buffer.get(), text.data(), static_cast<int>(text.size()),
                     static_cast<unsigned int>(start), static_cast<int>(end - start));
  hb_buffer_guess_segment_properties(buffer.get());
  const hb_feature_t kerning{HB_TAG('k', 'e', 'r', 'n'), options_.kerned ? 1U : 0U,
                             HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END};
  hb_shape(shaper(faces_.at(face), style.size), buffer.get(), &kerning, 1);
  unsigned int count = 0;
  const hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(buffer.get(), &count);
  const hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer.get(), &count);

  // A cluster runs from its byte offset to the next cluster's, in logical order.
  std::vector<std::size_t> starts;
  starts.reserve(count);
  for (unsigned int i = 0; i < count; ++i) {
    starts.push_back(infos[i].cluster);
  }
  std::ranges::sort(starts);
  const auto clusterEnd = [&](std::size_t cluster) {
    const auto next = std::ranges::upper_bound(starts, cluster);
    return next == starts.end() ? end : *next;
  };

  constexpr float unitsPerPixel = 64.0f;
  const float tracking = style.tracking * style.size;
  float pen = out.advance;
  for (unsigned int i = 0; i < count; ++i) {
    const std::size_t cluster = infos[i].cluster;
    if (i == 0 || infos[i - 1].cluster != infos[i].cluster) {
      const auto before = static_cast<float>(codepointsIn(text.substr(0, cluster)));
      out.characters.push_back(
          Placed{text.substr(cluster, clusterEnd(cluster) - cluster), face,
                 pen + static_cast<float>(positions[i].x_offset) / unitsPerPixel +
                     tracking * (before + 0.5f)});
    }
    pen += static_cast<float>(positions[i].x_advance) / unitsPerPixel;
  }
  out.advance = pen;
}

Text::Run &Text::run(const Placed &character, float size, int outline) {
  const std::string_view cluster = character.cluster;
  RunKey key{character.face, quarterPixels(size), outline, std::string{cluster}};
  const auto found = runs_.find(key);
  if (found != runs_.end()) {
    return found->second;
  }
  Run made;
  Face &source = faces_.at(character.face);
  TTF_Font *face = font(source, size, outline);
  if (face != nullptr) {
    made.text.reset(TTF_CreateText(engine_, face, cluster.data(), cluster.size()));
  }
  if (made.text == nullptr) {
    return runs_.emplace(std::move(key), std::move(made)).first->second;
  }
  // SDL3_ttf moves a glyph whose ink starts left of its pen right by that much; undo it so the
  // vertices are relative to the pen.
  int inkLeft = 0;
  int unused = 0;
  const char *bytes = cluster.data();
  std::size_t left = cluster.size();
  const Uint32 first = SDL_StepUTF8(&bytes, &left);
  if (!TTF_GetGlyphMetrics(face, first, &inkLeft, &unused, &unused, &unused, &unused)) {
    inkLeft = 0;
  }
  const auto penShift = static_cast<float>(std::min(inkLeft, 0));
  // SDL3_ttf places an outlined glyph twice its outline right of and below the plain one; move it
  // back so the outline is centred on the glyph.
  const auto grown = 2.0f * static_cast<float>(outline);
  // A fallback's line box stands with its baseline on the app's own.
  const float drop =
      character.face == 0
          ? 0.0f
          : metrics(size).ascent - static_cast<float>(TTF_GetFontAscent(font(source, size)));
  for (const TTF_GPUAtlasDrawSequence *sequence = TTF_GetGPUTextDrawData(made.text.get());
       sequence != nullptr; sequence = sequence->next) {
    Sequence out;
    out.atlas = sequence->atlas_texture;
    out.vertices.reserve(static_cast<std::size_t>(sequence->num_vertices));
    // SDL3_ttf's positions are y up from the line box's top-left.
    for (int i = 0; i < sequence->num_vertices; ++i) {
      out.vertices.push_back(Vertex{sequence->xy[i].x + penShift - grown,
                                    -sequence->xy[i].y - grown + drop, sequence->uv[i].x,
                                    sequence->uv[i].y});
    }
    out.indices.assign(sequence->indices, sequence->indices + sequence->num_indices);
    made.sequences.push_back(std::move(out));
  }
  made.shaped = true;
  return runs_.emplace(std::move(key), std::move(made)).first->second;
}

bool Text::draw(Canvas &canvas, std::string_view text, Point topLeft, const TextStyle &style,
                Colour colour) {
  if (text.empty() || colour.a == 0) {
    return true;
  }
  bool shaped = true;
  std::vector<Vertex> placed;
  for (const Placed &character : layout(text, style).characters) {
    Run &glyphs = run(character, style.size, outlinePixels(style.outline));
    glyphs.drawn = true;
    if (!glyphs.shaped) {
      shaped = false;
      continue;
    }
    for (const Sequence &sequence : glyphs.sequences) {
      placed.assign(sequence.vertices.begin(), sequence.vertices.end());
      for (Vertex &vertex : placed) {
        vertex.x += topLeft.x + character.pen;
        vertex.y += topLeft.y;
        vertex.r = colour.r;
        vertex.g = colour.g;
        vertex.b = colour.b;
        vertex.a = colour.a;
      }
      canvas.mesh(TextureView{sequence.atlas, 0, 0, Filter::Linear, Alpha::Straight}, placed,
                  sequence.indices);
    }
  }
  return shaped;
}

void Text::retire() {
  std::erase_if(runs_, [](const auto &entry) {
    return !entry.second.drawn;
  });
  for (auto &[key, shaped] : runs_) {
    shaped.drawn = false;
  }
  std::erase_if(layouts_, [](const auto &entry) {
    return !entry.second.used;
  });
  for (auto &[key, laid] : layouts_) {
    laid.used = false;
  }
}

} // namespace gpu2d
