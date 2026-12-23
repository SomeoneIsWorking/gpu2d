#include "gpu2d/system_faces.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include <SDL3/SDL_filesystem.h>

namespace gpu2d {
namespace {

namespace fs = std::filesystem;

/// How file names of each family begin, lower case. A family of many scripts stands before those of
/// one, and those with the most letters of a script before the others.
constexpr std::array<std::string_view, 31> families{
    // Latin, Greek, Cyrillic
    "notosans-", "notosans[", "dejavusans-", "dejavusans.", "roboto-", "segoeui", "arial unicode",
    // Chinese, Japanese, Korean
    "notosanscjk", "sourcehansans", "notosansjp", "notosanssc", "notosanskr", "hiragino sans gb",
    "msyh", "yugoth", "malgun", "applesdgothicneo", "droidsansfallback", "wqy-",
    // Others
    "notosansarabic", "notonaskharabic", "notosanshebrew", "notosansthai", "notosansdevanagari",
    "notosansbengali", "notosanstamil", "notosansgeorgian", "notosansarmenian", "leelawui",
    "nirmala", "notosanssymbols"};

std::string lowered(std::string text) {
  std::ranges::transform(text, text.begin(), [](unsigned char letter) {
    return static_cast<char>(std::tolower(letter));
  });
  return text;
}

bool isFace(const fs::path &file) {
  const std::string extension = lowered(file.extension().string());
  return extension == ".ttf" || extension == ".ttc" || extension == ".otf" || extension == ".otc";
}

/// How well a file of a family serves among upright, bold interface text; lower is better.
int unfitness(const std::string &name) {
  const auto has = [&](std::string_view part) {
    return name.find(part) != std::string::npos;
  };
  if (has("italic") || has("oblique") || has("condensed") || has("mono")) {
    return 9;
  }
  // Windows shortens the weights: segoeuib, msyhbd.
  if (has("-bold.") || has("bd.") || has("segoeuib.") || has("yugothb.") || has("leelauib.")) {
    return 0;
  }
  if (has("[") || has("-vf.") || has("semibold") || has("-medium.")) {
    return 1;
  }
  return has("-regular.") || !has("-") ? 2 : 3;
}

std::optional<std::size_t> familyOf(const std::string &name) {
  const auto *const found = std::ranges::find_if(families, [&](std::string_view family) {
    return name.starts_with(family);
  });
  if (found == families.end()) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - families.begin());
}

} // namespace

std::vector<fs::path> systemFaceDirectories() {
  std::vector<fs::path> out;
#if defined(_WIN32)
  if (const char *windows = SDL_getenv("WINDIR"); windows != nullptr) {
    out.push_back(fs::path{windows} / "Fonts");
  }
#elif defined(__ANDROID__)
  out.emplace_back("/system/fonts");
#elif defined(__APPLE__)
  out.emplace_back("/System/Library/Fonts");
  out.emplace_back("/Library/Fonts");
#else
  out.emplace_back("/usr/share/fonts");
  out.emplace_back("/usr/local/share/fonts");
  // Inside a Flatpak, the host's.
  out.emplace_back("/run/host/fonts");
  if (const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME); home != nullptr) {
    out.push_back(fs::path{home} / ".local/share/fonts");
  }
#endif
  return out;
}

std::vector<fs::path> fallbackFaces(const std::vector<fs::path> &directories) {
  struct Candidate {
    fs::path file;
    int unfit{};
  };
  std::array<std::optional<Candidate>, families.size()> best;
  for (const fs::path &directory : directories) {
    std::error_code failed;
    for (fs::recursive_directory_iterator
             entry{directory, fs::directory_options::skip_permission_denied, failed},
         end;
         !failed && entry != end; entry.increment(failed)) {
      const std::string name = lowered(entry->path().filename().string());
      const std::optional<std::size_t> family = familyOf(name);
      if (!family || !isFace(entry->path())) {
        continue;
      }
      const int unfit = unfitness(name);
      std::optional<Candidate> &kept = best.at(*family);
      if (!kept || unfit < kept->unfit) {
        kept = Candidate{entry->path(), unfit};
      }
    }
  }
  std::vector<fs::path> out;
  for (const std::optional<Candidate> &kept : best) {
    if (kept) {
      out.push_back(kept->file);
    }
  }
  return out;
}

} // namespace gpu2d
