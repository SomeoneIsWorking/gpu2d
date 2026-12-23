// present_watch — a thread that waits for a window's presents one after another and keeps when the
// last of them came on screen (SDL_WaitForGPUPresent, in an SDL that has it). The time is the
// wait's return, so it is late by the thread's wake but never early.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include "gpu2d/gpu_window.hpp"

namespace gpu2d {

class PresentWatch {
public:
  /// Waits for the presents of `window`, claimed by `device`, from number `first` on.
  PresentWatch(SDL_GPUDevice *device, SDL_Window *window, std::uint64_t first);
  ~PresentWatch();
  PresentWatch(const PresentWatch &) = delete;
  PresentWatch &operator=(const PresentWatch &) = delete;
  PresentWatch(PresentWatch &&) = delete;
  PresentWatch &operator=(PresentWatch &&) = delete;

  /// The number of the last present submitted to `window`; 0 where presents cannot be waited for.
  [[nodiscard]] static std::uint64_t submitted(SDL_GPUDevice *device, SDL_Window *window);
  [[nodiscard]] std::optional<ShownPresent> last() const;

private:
  void watch(std::uint64_t number);

  SDL_GPUDevice *device_;
  SDL_Window *window_;
  mutable std::mutex mutex_;
  std::optional<ShownPresent> last_;
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

} // namespace gpu2d
