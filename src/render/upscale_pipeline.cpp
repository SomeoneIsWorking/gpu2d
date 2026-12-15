#include "gpu2d/upscale_pipeline.hpp"

#include <cstdint>
#include <string_view>

namespace gpu2d {
namespace {

constexpr std::uint32_t vertexCode[] = {
#include "blur.vert.inc"
};

constexpr std::string_view vertexMsl{
#ifdef GPU2D_SHADER_MSL
#include "blur.vert.msl.inc"
#endif
};

constexpr std::uint32_t upscaleCode[] = {
#include "upscale.frag.inc"
};

constexpr std::string_view upscaleMsl{
#ifdef GPU2D_SHADER_MSL
#include "upscale.frag.msl.inc"
#endif
};

constexpr std::uint32_t sharpenCode[] = {
#include "sharpen.frag.inc"
};

constexpr std::string_view sharpenMsl{
#ifdef GPU2D_SHADER_MSL
#include "sharpen.frag.msl.inc"
#endif
};

constexpr ShaderStage vertexStage{.spirv = vertexCode,
                                  .msl = vertexMsl,
                                  .stage = SDL_GPU_SHADERSTAGE_VERTEX,
                                  .uniformBuffers = 1};

constexpr ShaderStage upscaleStage{
    .spirv = upscaleCode, .msl = upscaleMsl, .stage = SDL_GPU_SHADERSTAGE_FRAGMENT, .samplers = 1};

constexpr ShaderStage sharpenStage{.spirv = sharpenCode,
                                   .msl = sharpenMsl,
                                   .stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
                                   .samplers = 1,
                                   .uniformBuffers = 1};

constexpr VertexInput quad{
    .primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, .buffers = {}, .attributes = {}};

} // namespace

UpscalePipeline::UpscalePipeline(SDL_GPUDevice &device)
    : upscale_{device, vertexStage, upscaleStage, quad},
      sharpen_{device, vertexStage, sharpenStage, quad} {
}

} // namespace gpu2d
