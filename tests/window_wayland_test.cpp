// A window on Wayland: transparent where the SDL it runs on lets the GPU API claim a transparent
// window, opened opaque where it refuses, and saying which through translucent(). Skipped (77)
// outside a Wayland session.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include "check.hpp"
#include "gpu2d/gpu_window.hpp"

namespace {

using gpu2d::test::expect;

void waylandWindow() {
  gpu2d::GpuWindow window{gpu2d::WindowOptions{.title = "gpu2d wayland test",
                                               .width = 64,
                                               .height = 64,
                                               .hidden = true,
                                               .videoDrivers = "wayland"}};
  const char *driver = SDL_GetCurrentVideoDriver();
  expect(driver != nullptr && std::strcmp(driver, "wayland") == 0, "the window is a Wayland one");
  const bool transparent = (SDL_GetWindowFlags(window.window()) & SDL_WINDOW_TRANSPARENT) != 0;
  expect(window.translucent() == transparent,
         "the window is called translucent exactly when it is a transparent one");
  SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(&window.device());
  static_cast<void>(window.acquire(commands));
  expect(SDL_SubmitGPUCommandBuffer(commands), "a frame submits");
  std::printf("window_wayland: the window is %s\n", transparent ? "transparent" : "opaque");
}

} // namespace

int main() {
  if (std::getenv("WAYLAND_DISPLAY") == nullptr) {
    std::printf("window_wayland: skipped, no Wayland session\n");
    return 77;
  }
  waylandWindow();
  std::printf("window_wayland: all checks passed\n");
  return 0;
}
