// system_faces — the typefaces the system has for scripts an app's own face lacks (Greek, Cyrillic,
// Chinese, Japanese, Korean, Arabic, Hebrew, Thai, Indic), best first.
#pragma once

#include <filesystem>
#include <vector>

namespace gpu2d {

/// The directories this platform keeps its fonts in, the player's own included.
[[nodiscard]] std::vector<std::filesystem::path> systemFaceDirectories();

/// The files under `directories` that serve as fallbacks, one for each family known here, in the
/// order they are to be asked. A bold file comes before its family's others.
[[nodiscard]] std::vector<std::filesystem::path>
fallbackFaces(const std::vector<std::filesystem::path> &directories);

} // namespace gpu2d
