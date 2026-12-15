// upscale_pipeline — FSR 1's two passes: the edge-adaptive upscale (EASU) from a texture onto the
// target, and the contrast-adaptive sharpening (RCAS) of a finished upscale.
#pragma once

#include <SDL3/SDL_gpu.h>

#include "gpu2d/pipeline.hpp"

namespace gpu2d {

/// The sharpening pass's fragment uniform (std140): RCAS's strength, 1 strongest, as
/// 2^-stops.
struct Sharpening {
  float amount{};
  float padding[3]{};
};

class UpscalePipeline {
public:
  explicit UpscalePipeline(SDL_GPUDevice &device);

  /// Draws 4 vertices with a sampler at fragment slot 0 and a BlurPlacement at vertex slot 0.
  [[nodiscard]] SDL_GPUGraphicsPipeline *get(SDL_GPUTextureFormat format) {
    return upscale_.get(format, BlendMode::Replace);
  }
  /// As `get`, with a Sharpening at fragment slot 0.
  [[nodiscard]] SDL_GPUGraphicsPipeline *sharpen(SDL_GPUTextureFormat format) {
    return sharpen_.get(format, BlendMode::Replace);
  }

private:
  PipelineSet upscale_;
  PipelineSet sharpen_;
};

} // namespace gpu2d
