#include "present_watch.hpp"

#include <chrono>

namespace gpu2d {

using Clock = std::chrono::steady_clock;

PresentWatch::PresentWatch(SDL_GPUDevice *device, SDL_Window *window, std::uint64_t first)
    : device_{device}, window_{window}, thread_{[this, first] {
        watch(first);
      }} {
}

PresentWatch::~PresentWatch() {
  stop_ = true;
  thread_.join();
}

std::optional<ShownPresent> PresentWatch::last() const {
  const std::scoped_lock lock{mutex_};
  return last_;
}

#ifdef SDL_PROP_GPU_DEVICE_CREATE_VULKAN_PRESENT_WAIT_BOOLEAN

std::uint64_t PresentWatch::submitted(SDL_GPUDevice *device, SDL_Window *window) {
  return SDL_GetGPULastPresent(device, window);
}

void PresentWatch::watch(std::uint64_t number) {
  // A resize waits for the wait under way, so each is short.
  constexpr std::chrono::nanoseconds longestWait = std::chrono::milliseconds{20};
  // A wait over sooner found the present shown already, at a time nobody saw.
  constexpr std::chrono::nanoseconds shortestWait = std::chrono::microseconds{100};
  while (!stop_) {
    const Clock::time_point began = Clock::now();
    const bool shown =
        SDL_WaitForGPUPresent(device_, window_, number, static_cast<Uint64>(longestWait.count()));
    const Clock::time_point ended = Clock::now();
    if (shown) {
      if (ended - began >= shortestWait) {
        const std::scoped_lock lock{mutex_};
        last_ = ShownPresent{.number = number, .at = ended};
      }
      ++number;
    } else if (ended - began < longestWait / 2) {
      // Refused, not timed out: a lost surface, until the window makes another.
      std::this_thread::sleep_for(longestWait);
    }
  }
}

#else

std::uint64_t PresentWatch::submitted(SDL_GPUDevice * /*device*/, SDL_Window * /*window*/) {
  return 0;
}

void PresentWatch::watch(std::uint64_t /*number*/) {
  // Never started: `submitted` is 0.
  static_cast<void>(device_);
  static_cast<void>(window_);
}

#endif

} // namespace gpu2d
