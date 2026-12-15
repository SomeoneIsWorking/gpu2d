#include "window_platform.hpp"

namespace gpu2d::window_platform {

// SDL GPU refuses SDL_WINDOW_TRANSPARENT; an Android surface's format is its Activity's to set.
bool prepareWindow() {
  return false;
}

SDL_WindowFlags windowFlags() {
  return 0;
}

bool finishWindow(SDL_Window * /*window*/, bool prepared) {
  return prepared;
}

} // namespace gpu2d::window_platform
