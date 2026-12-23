// gpu_window — an SDL window and the SDL GPU device (Metal on Apple systems, Vulkan elsewhere)
// that draws into it, made and claimed together. Where windows are X11's it is always X11 (overlay
// properties such as Gamescope's are X11 window properties), on a 32-bit visual where the server
// has one, so the window's premultiplied alpha is what a compositor blends with what lies below;
// on Apple systems the window and its Metal layer are not opaque, to the same end; elsewhere it is
// opaque (`window_platform`). Hidden is an unmapped window that presents without vsync.
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include "gpu2d/surface.hpp"

namespace gpu2d {

struct WindowOptions {
  std::string title;
  int width{};
  int height{};
  /// Never shown: `width` and `height` are then pixels, not the desktop's points.
  bool hidden{false};
  /// SDL's video drivers to try, in order (`SDL_HINT_VIDEO_DRIVER`, "wayland,x11"); empty for
  /// SDL's own order.
  std::string videoDrivers{};
  /// On Wayland the program gives the window's surface its role itself (an input method's panel,
  /// a layer shell surface); SDL makes no toplevel of it.
  bool customRole{false};
};

/// A size in pixels.
struct PixelSize {
  int width{};
  int height{};
};

/// A present seen coming on screen: its number (`GpuWindow::nextPresent`) and when, no earlier than
/// the display showed it.
struct ShownPresent {
  std::uint64_t number{};
  std::chrono::steady_clock::time_point at;
};

class PresentWatch;

class GpuWindow {
public:
  /// Opens the window and device; throws GpuError when either cannot be had.
  explicit GpuWindow(const WindowOptions &options);
  ~GpuWindow();
  GpuWindow(const GpuWindow &) = delete;
  GpuWindow &operator=(const GpuWindow &) = delete;
  GpuWindow(GpuWindow &&) = delete;
  GpuWindow &operator=(GpuWindow &&) = delete;

  [[nodiscard]] SDL_GPUDevice &device() const noexcept {
    return *device_;
  }
  [[nodiscard]] SDL_Window *window() const noexcept {
    return window_;
  }
  [[nodiscard]] PixelSize pixelSize() const;
  /// The GPU's name as the driver reports it.
  [[nodiscard]] std::string deviceName() const;
  /// SDL's GPU driver: "metal" on Apple systems, "vulkan" elsewhere.
  [[nodiscard]] std::string driver() const;
  /// Whether the window's alpha reaches the compositor: X11 with a 32-bit visual, Wayland where
  /// SDL's GPU API took a transparent window, or Apple systems; false where it is opaque, or on
  /// Android, where the Activity sets the surface's format.
  [[nodiscard]] bool translucent() const noexcept {
    return translucent_;
  }
  /// The X11 window id, for window properties such as Gamescope's overlay; 0 outside X11.
  [[nodiscard]] std::uint64_t x11Window() const;
  /// Whether the device wraps other memory as textures (`ImportedPicture`): DMA-BUFs on Linux's
  /// Vulkan, IOSurfaces on Metal, with an SDL and a driver that can.
  [[nodiscard]] bool importsPictures() const noexcept {
    return importsPictures_;
  }
  /// The present mode in use: immediate (or mailbox) when hidden, vsync when shown.
  [[nodiscard]] SDL_GPUPresentMode presentMode() const noexcept {
    return presentMode_;
  }

  /// The swapchain image to draw this frame into, acquired on `commands`; nothing when there is
  /// none to draw (a minimised window). Throws GpuError when acquiring fails.
  [[nodiscard]] std::optional<Surface> acquire(SDL_GPUCommandBuffer *commands);

  /// The number the next present gets, counting from 1; 0 where the driver cannot say when presents
  /// are shown (`VK_KHR_present_wait`) and before the first one.
  [[nodiscard]] std::uint64_t nextPresent() const;
  /// Watches when presents come on screen, on a thread of its own, or stops.
  void watchPresents(bool on);
  /// The last present seen coming on screen since the watch began.
  [[nodiscard]] std::optional<ShownPresent> lastShown() const;

private:
  void release() noexcept;

  bool videoUp_{false};
  SDL_Window *window_{};
  SDL_GPUDevice *device_{};
  bool claimed_{false};
  bool translucent_{false};
  bool importsPictures_{false};
  SDL_GPUPresentMode presentMode_{SDL_GPU_PRESENTMODE_VSYNC};
  std::unique_ptr<PresentWatch> watch_;
};

} // namespace gpu2d
