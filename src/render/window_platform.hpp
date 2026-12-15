// window_platform — what the platform's window system is asked for around opening a window. One
// source file per platform, chosen in CMakeLists.txt: X11's ARGB visual or a transparent Wayland
// window, Cocoa's non-opaque window and Metal layer, or nothing elsewhere.
#pragma once

#include <SDL3/SDL_video.h>

namespace gpu2d::window_platform {

/// Sets SDL's hints for the window `GpuWindow` opens next; true when its alpha will reach the
/// compositor.
[[nodiscard]] bool prepareWindow();

/// The flags the window is created with once SDL's video has started: SDL_WINDOW_TRANSPARENT
/// where the swapchain's alpha decides the surface's (Wayland), none elsewhere.
[[nodiscard]] SDL_WindowFlags windowFlags();

/// Asks `window`, which the GPU device has claimed, for what SDL GPU would refuse beforehand;
/// `prepared` is what prepareWindow said. True when its alpha will reach the compositor.
[[nodiscard]] bool finishWindow(SDL_Window *window, bool prepared);

} // namespace gpu2d::window_platform
