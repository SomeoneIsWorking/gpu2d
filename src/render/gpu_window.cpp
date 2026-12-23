#include "gpu2d/gpu_window.hpp"

#include <array>
#include <string>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>

#include "gpu2d/gpu_error.hpp"
#include "gpu2d/pipeline.hpp"
#include "present_watch.hpp"
#include "window_platform.hpp"

namespace gpu2d {
namespace {

// SDL GPU's backend on Apple systems is Metal; everywhere else gpu2d draws through Vulkan.
#ifdef __APPLE__
constexpr const char *gpuDriver = "metal";
#else
constexpr const char *gpuDriver = "vulkan";
#endif

#if defined(__linux__) && defined(SDL_PROP_GPU_TEXTURE_CREATE_VULKAN_DMABUF_FD_NUMBER)
#define GPU2D_DMABUF_IMPORT
/// VK_API_VERSION_1_2: external memory, dedicated allocations and image format lists are core.
constexpr Uint32 vulkan12 = (1U << 22U) | (2U << 12U);
/// What SDL needs opted into to wrap a DMA-BUF plane as a texture.
constexpr std::array<const char *, 4> dmabufExtensions{
    "VK_KHR_external_memory_fd", "VK_EXT_external_memory_dma_buf",
    "VK_EXT_image_drm_format_modifier", "VK_EXT_queue_family_foreign"};
#endif

/// A device of gpuDriver taking gpu2d's shader formats; with `importing`, one that can also import
/// pictures, or none where SDL or the driver cannot.
SDL_GPUDevice *openDevice([[maybe_unused]] bool importing) {
  const SDL_PropertiesID props = SDL_CreateProperties();
  const SDL_GPUShaderFormat formats = builtShaderFormats();
  SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, gpuDriver);
  // SDL defaults to debug mode, which loads the Vulkan validation layer wherever it is installed.
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
                         (formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN,
                         (formats & SDL_GPU_SHADERFORMAT_MSL) != 0);
#ifdef SDL_PROP_GPU_DEVICE_CREATE_VULKAN_PRESENT_WAIT_BOOLEAN
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_VULKAN_PRESENT_WAIT_BOOLEAN, true);
#endif
  // Device features SDL asks for by default and gpu2d draws without; some Android GPUs lack one.
  for (const char *feature :
       {SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN,
        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN,
        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN,
        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN}) {
    SDL_SetBooleanProperty(props, feature, false);
  }
#ifdef GPU2D_DMABUF_IMPORT
  std::array<const char *, dmabufExtensions.size()> names = dmabufExtensions;
  SDL_GPUVulkanOptions options{};
  options.vulkan_api_version = vulkan12;
  options.device_extension_count = static_cast<Uint32>(names.size());
  options.device_extension_names = names.data();
  if (importing) {
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_VULKAN_OPTIONS_POINTER, &options);
  }
#elif !defined(__APPLE__) || !defined(SDL_PROP_GPU_TEXTURE_CREATE_METAL_IOSURFACE_POINTER)
  // Metal wraps an IOSurface on any device, given an SDL that asks it to.
  if (importing) {
    SDL_DestroyProperties(props);
    return nullptr;
  }
#endif
  SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(props);
  SDL_DestroyProperties(props);
  return device;
}

/// Without vsync when hidden: nothing is seen, and a frame should not wait for a display.
SDL_GPUPresentMode choosePresentMode(SDL_GPUDevice *device, SDL_Window *window, bool hidden) {
  if (!hidden) {
    return SDL_GPU_PRESENTMODE_VSYNC;
  }
  for (const SDL_GPUPresentMode mode :
       std::array{SDL_GPU_PRESENTMODE_IMMEDIATE, SDL_GPU_PRESENTMODE_MAILBOX}) {
    if (SDL_WindowSupportsGPUPresentMode(device, window, mode)) {
      return mode;
    }
  }
  return SDL_GPU_PRESENTMODE_VSYNC;
}

/// The window `options` describe, with `flags`.
SDL_Window *openWindow(const WindowOptions &options, SDL_WindowFlags flags) {
  // Full pixels on a high-density screen (Retina, a scaled Wayland output), not a back buffer the
  // size of the window in points that the system then stretches. `pixelSize` is what is drawn.
  // A hidden one is on no screen: its size is in pixels, whatever the desktop's scale.
  flags |= SDL_WINDOW_RESIZABLE;
  flags |= options.hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_HIGH_PIXEL_DENSITY;
  const SDL_PropertiesID properties = SDL_CreateProperties();
  SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, options.title.c_str());
  SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, options.width);
  SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, options.height);
  SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
                        static_cast<Sint64>(flags));
  SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN,
                         options.customRole);
  SDL_Window *window = SDL_CreateWindowWithProperties(properties);
  SDL_DestroyProperties(properties);
  if (window == nullptr) {
    throw GpuError{"cannot open a window"};
  }
  return window;
}

} // namespace

GpuWindow::GpuWindow(const WindowOptions &options) {
  try {
    translucent_ = window_platform::prepareWindow();
    if (!options.videoDrivers.empty()) {
      SDL_SetHint(SDL_HINT_VIDEO_DRIVER, options.videoDrivers.c_str());
    }
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
      throw GpuError{"cannot start SDL video"};
    }
    videoUp_ = true;
    const SDL_WindowFlags platformFlags = window_platform::windowFlags();
    window_ = openWindow(options, platformFlags);
    device_ = openDevice(true);
    importsPictures_ = device_ != nullptr;
    if (device_ == nullptr) {
      device_ = openDevice(false);
    }
    if (device_ == nullptr) {
      throw GpuError{std::string{"cannot open a "} + gpuDriver + " GPU device"};
    }
    bool claimedNow = SDL_ClaimWindowForGPUDevice(device_, window_);
    if (!claimedNow && (platformFlags & SDL_WINDOW_TRANSPARENT) != 0) {
      // An SDL without transparent GPU windows refuses the claim; the window is opened opaque.
      SDL_DestroyWindow(window_);
      window_ = nullptr;
      window_ = openWindow(options, platformFlags & ~SDL_WINDOW_TRANSPARENT);
      claimedNow = SDL_ClaimWindowForGPUDevice(device_, window_);
    }
    if (!claimedNow) {
      throw GpuError{"cannot draw into the window"};
    }
    claimed_ = true;
    translucent_ = window_platform::finishWindow(window_, translucent_);
    presentMode_ = choosePresentMode(device_, window_, options.hidden);
    if (!SDL_SetGPUSwapchainParameters(device_, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                       presentMode_)) {
      throw GpuError{"cannot set the present mode"};
    }
  } catch (...) {
    release();
    throw;
  }
}

GpuWindow::~GpuWindow() {
  release();
}

void GpuWindow::release() noexcept {
  watch_.reset();
  if (device_ != nullptr) {
    SDL_WaitForGPUIdle(device_);
    if (claimed_) {
      SDL_ReleaseWindowFromGPUDevice(device_, window_);
      claimed_ = false;
    }
    SDL_DestroyGPUDevice(device_);
    device_ = nullptr;
  }
  if (window_ != nullptr) {
    SDL_DestroyWindow(window_);
    window_ = nullptr;
  }
  if (videoUp_) {
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    videoUp_ = false;
  }
}

PixelSize GpuWindow::pixelSize() const {
  PixelSize size;
  if (!SDL_GetWindowSizeInPixels(window_, &size.width, &size.height)) {
    throw GpuError{"cannot read the window's size"};
  }
  return size;
}

std::string GpuWindow::deviceName() const {
  return SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device_), SDL_PROP_GPU_DEVICE_NAME_STRING,
                               "unnamed GPU");
}

std::string GpuWindow::driver() const {
  return SDL_GetGPUDeviceDriver(device_);
}

std::uint64_t GpuWindow::x11Window() const {
  return static_cast<std::uint64_t>(SDL_GetNumberProperty(SDL_GetWindowProperties(window_),
                                                          SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
}

std::optional<Surface> GpuWindow::acquire(SDL_GPUCommandBuffer *commands) {
  SDL_GPUTexture *texture = nullptr;
  Uint32 width = 0;
  Uint32 height = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window_, &texture, &width, &height)) {
    throw GpuError{"cannot acquire the window's image"};
  }
  if (texture == nullptr) {
    return std::nullopt;
  }
  return Surface{texture, static_cast<int>(width), static_cast<int>(height),
                 SDL_GetGPUSwapchainTextureFormat(device_, window_)};
}

std::uint64_t GpuWindow::nextPresent() const {
  const std::uint64_t last = PresentWatch::submitted(device_, window_);
  return last == 0 ? 0 : last + 1;
}

void GpuWindow::watchPresents(bool on) {
  if (on == (watch_ != nullptr)) {
    return;
  }
  watch_.reset();
  if (const std::uint64_t next = on ? nextPresent() : 0; next != 0) {
    watch_ = std::make_unique<PresentWatch>(device_, window_, next);
  }
}

std::optional<ShownPresent> GpuWindow::lastShown() const {
  return watch_ ? watch_->last() : std::nullopt;
}

} // namespace gpu2d
