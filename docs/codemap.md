# Codemap

gpu2d is a C++20 2D drawing library on SDL3 GPU (Vulkan; Metal on Apple systems): rounded rectangles, circles, rings,
lines, triangles, textured quads, text and a backdrop blur, batched into few GPU passes. A second
target decodes, resizes and PNG-encodes images without a GPU. It is title-neutral: callers supply
fonts, pixels and policy, and get failures back as exceptions (`GpuError`) or error strings; the
library itself never logs.

| Owner | Where | What it owns |
|---|---|---|
| Image pixels | `include/gpu2d/image/bitmap.hpp` | `Bitmap`: RGBA rows, top first, unpadded |
| Image decoding | `include/gpu2d/image/decode.hpp`, `src/image/decode.cpp` | PNG, JPEG, WebP (anything SDL3_image reads) from a file or memory into a `Bitmap` |
| PNG decoding | `src/image/png_decoder.*` | PNG of every depth, colour type, transparency and interlacing as 8-bit RGBA through libpng, for `decode.cpp`; SDL3_image reads 16 bits without transparency in the wrong byte order |
| Image resizing | `include/gpu2d/image/resize.hpp`, `src/image/resize.cpp` | Cubic `resized` (Mitchell down, Catmull-Rom up) and aspect-keeping `fittedWithin` |
| PNG encoding | `include/gpu2d/image/png_encoder.hpp`, `src/image/png_encoder.cpp` | RGBA to PNG bytes in memory through libpng |
| Window and device | `include/gpu2d/gpu_window.hpp`, `src/render/gpu_window.cpp` | SDL window plus the `SDL_GPUDevice` claiming it (driver `metal` on Apple systems, `vulkan` elsewhere, asked for the formats `builtShaderFormats` names); on Linux with an SDL that defines `SDL_PROP_GPU_TEXTURE_CREATE_VULKAN_DMABUF_FD_NUMBER`, first a Vulkan 1.2 device opted into the DMA-BUF import extensions, else a plain one (`importsPictures`, also true of any Metal device with an SDL that defines `SDL_PROP_GPU_TEXTURE_CREATE_METAL_IOSURFACE_POINTER`); without the device features gpu2d draws without (clip distances, depth clamp, indirect first instance, anisotropy), which SDL would refuse a GPU for; hidden mode (unmapped, no vsync); swapchain acquire; X11 window id; when presents came on screen (`watchPresents`, `src/render/present_watch.*`), with an SDL that defines `SDL_PROP_GPU_DEVICE_CREATE_VULKAN_PRESENT_WAIT_BOOLEAN` and a driver with `VK_KHR_present_wait` |
| Window platform | `src/render/window_platform.hpp`, `window_platform_linux.cpp` (Linux: X11 and Wayland), `window_platform_cocoa.mm` (Apple systems), `window_platform_default.cpp` (elsewhere), picked in `CMakeLists.txt` | The window system around opening a window: X11 driver and 32-bit ARGB visual before video starts; on Wayland a transparent window, opened again opaque when SDL's GPU API refuses to claim it; the claimed window and Metal layer made non-opaque on Apple systems; else an opaque window |
| Canvas | `include/gpu2d/canvas.hpp`, `src/render/canvas.cpp` | Drawing API, transform and clip stacks, blend modes, passes per target, batching, blur strips, kept layers (`Layer`, `drawLayer`, `cover`), `submit` |
| Pipelines | `include/gpu2d/pipeline.hpp`, `src/render/pipeline.cpp` | Shaders from embedded SPIR-V, or MSL (entry `main0`) when the device takes no SPIR-V, chosen from `SDL_GetGPUShaderFormats`; one pipeline per (target format, blend mode) |
| Colours of a picture | `include/gpu2d/image/swatch.hpp`, `src/image/swatch.cpp` | `swatchOf`: the two colours a picture is remembered by, nothing for a gray one |
| SDF shapes | `include/gpu2d/shape_pipeline.hpp`, `src/render/shape_pipeline.cpp`, `src/shaders/shape.*` | Rounded boxes (filled or stroked, in one colour or a gradient, with a soft edge for a shadow) and arcs, one instanced quad each, records in a storage buffer |
| Meshes | `include/gpu2d/mesh_pipeline.hpp`, `src/render/mesh_pipeline.cpp`, `src/shaders/mesh.*` | Indexed triangles with per-vertex colour sampling a texture (straight or premultiplied) |
| Upscale | `include/gpu2d/upscale_pipeline.hpp`, `src/render/upscale_pipeline.cpp`, `src/shaders/upscale.frag`, `src/shaders/sharpen.frag` | FSR 1's EASU, and with a sharpness its RCAS in a second pass from a strip, `Canvas::upscaled`. |
| Backdrop blur | `include/gpu2d/blur_pipeline.hpp`, `src/render/blur_pipeline.cpp`, `src/shaders/blur*`, `src/shaders/gaussian.glsl` | Separable Gaussian: horizontal into a strip, vertical through a rounded-rect mask |
| Streaming buffers | `include/gpu2d/stream_buffer.hpp`, `src/render/stream_buffer.cpp` | Per-frame CPU-to-GPU buffers that grow and cycle |
| GPU object ownership | `include/gpu2d/gpu_handle.hpp`, `include/gpu2d/gpu_error.hpp`, `src/render/gpu_error.cpp` | RAII handles for SDL GPU objects; the exception carrying SDL's reason |
| Textures | `include/gpu2d/texture.hpp`, `src/render/texture.cpp` | Upload from RGBA (mipmapped when trilinear) and `TextureView` |
| Image loading | `include/gpu2d/image_loader.hpp`, `src/render/image_loader.cpp` ([image-loader.md](image-loader.md)) | `ImageLoader`: decodes on worker threads, lands textures on the render thread within a per-frame budget; handles that read pending until then, shared per key, cancelled when dropped, failures reported |
| Imported pictures | `include/gpu2d/imported_picture.hpp`, `src/render/imported_picture.cpp`, `src/shaders/ycbcr.*` | `ImportedPicture`: a two-plane 4:2:0 picture in DMA-BUFs or an IOSurface (`ImportedPlane`; a hardware decoder's) wrapped as R8 and RG8 textures for one draw, converted through the caller's `YcbcrToRgb` into an RGBA target (cycled, so the one drawn from stays intact), its owner kept until that draw's fence signals; or one RGBA plane (`ImportedRgba`, another device's, left in GENERAL and released to the foreign family) wrapped and blitted into the same target; `view`, `read` |
| Render targets | `include/gpu2d/render_target.hpp`, `include/gpu2d/surface.hpp`, `src/render/render_target.cpp` | Offscreen RGBA8 targets, sampled or read back into a `Bitmap` |
| Fingerprint | `include/gpu2d/fingerprint.hpp` | `Fingerprint`: FNV-1a folded over what a picture is drawn from |
| Text | `include/gpu2d/text.hpp`, `src/render/text.cpp` | The one text layout: HarfBuzz shapes a label (kerning per `FaceOptions`) and each character stands at its exact fractional pen, letter spacing included; SDL3_ttf rasterises each character into its GPU atlas; an outline (`TextStyle::outline`, FreeType's stroker, centred on the glyph) drawn under a label; metrics, glyph ink bounds, measuring (the exact advance), labels' layouts and characters cached while a frame uses them and retired after submit. A character the face lacks comes from the first of the faces its `Fallbacks` names, asked once at the first such character, on the face's own baseline; a variable one at its instance nearest to bold |
| System faces | `include/gpu2d/system_faces.hpp`, `src/render/system_faces.cpp` | `fallbackFaces(systemFaceDirectories())`: the system's font files for scripts a face lacks, by family name, each family's bold first |
| UI toolkit | `include/gpu2d/ui/`, `src/ui/` ([ui-toolkit.md](ui-toolkit.md)) | `gpu2d::ui`: theme tokens, layout containers, widgets, spatial focus, the screen stack (`Navigator`), the frame print that says whether a frame would differ, dialogs and choice lists, one motion clock, UTF-8 text fitting; app-supplied face, glyphs and sounds |
| Shader build | `cmake/Gpu2dShaders.cmake` | `gpu2d_compile_shaders(target ...)`: glslc to SPIR-V word lists included by the C++, and with `GPU2D_SHADER_MSL` (default on Apple) SDL_shadercross's MSL as raw string literals, the target getting `GPU2D_SHADER_MSL` defined; consumers may reuse it |
| shadercross provisioning | `cmake/ProvisionShadercross.cmake` | Builds the pinned, checksummed SDL_shadercross CLI and SPIRV-Cross (with its `spirv-cross` CLI) into a prefix: `cmake -DPREFIX=<dir> -P cmake/ProvisionShadercross.cmake` |
| Tests | `tests/` | `image_test` (PNG round trip, a made PNG of every kind, WebP/JPEG decode, refusals, resize), `canvas_test`, `text_test` and `image_loader_test` (on a device behind a hidden window; pixels drawn offscreen and read back; ctest label `gpu`), `window_x11_test` (the hidden window's X11 visual and map state, X11 only), `window_wayland_test` (a Wayland window is transparent exactly when `translucent()` says so; skipped outside a Wayland session), `ui_layout`, `ui_navigator`, `ui_widgets` (the toolkit with fake text, no GPU) |
| CI | `.github/workflows/ci.yml` | Fedora container, Clang and Ninja, CTest on Mesa's lavapipe; macOS arm64: pinned shadercross, Homebrew Clang build, Apple's `metal` compiles every MSL, CTest |

## Data flow

A frame: `Canvas::begin(surface, clear)` per target, draw calls (each appended to the current
pass, merged into the previous batch when the state matches), then `Canvas::submit(commands)`
uploads shape records, vertices and indices once and encodes every pass. The caller submits the
command buffer, then calls `Text::retire()` so labels not drawn that frame free their atlas cells.

A kept layer: `Canvas::layer(layer, changed, paint)` inserts a pass into the layer's own target
before the current pass, under the current transform, only when the caller says its draws changed
or the target's size or the transform moved; every frame it then covers the target with the layer,
cut by the current clip. `Canvas::layer(layer, area, changed, paint)` keeps only `area`, rounded
out to whole pixels: its target is that size and its cover draws only there. Draws that stand still
cost one textured quad a frame, over the pixels they cover.

## Invariants

- Colours in targets are premultiplied; `BlendMode::Over` is ONE, ONE_MINUS_SRC_ALPHA.
- Per-shape data lives in storage buffers, never uniform pushes (SDL GPU drops pushes past 4 KB).
- A blur's scene target must have been drawn in an earlier pass than the one the blur lands in.
- `gpu2d::image` needs no window or GPU and is safe on worker threads.
- An `ImageLoader`'s decodes run on its workers; its textures are made and released on the render
  thread in `upload`.
- An `ImportedPicture` samples a picture's planes only in the draw `show` submits; its writer must
  have finished before `show`, and must not write it again while the picture's owner lives.

## Testing

```sh
CC=clang CXX=clang++ cmake -S . -B build/clang -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/clang
ctest --test-dir build/clang --output-on-failure
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json ctest --test-dir build/clang
```

The GPU tests open a hidden (unmapped) X11 window, so they need an X display; CI runs them under
`xvfb-run`.

The MSL path builds on Linux too, for checking the translation without a Mac (the device still
takes SPIR-V, so behaviour is unchanged):

```sh
cmake -DPREFIX=$HOME/.local/opt/sdl-shadercross-1ff05be -P cmake/ProvisionShadercross.cmake
CC=clang CXX=clang++ cmake -S . -B build/msl -G Ninja -DGPU2D_SHADER_MSL=ON \
  -DGPU2D_SHADERCROSS=$HOME/.local/opt/sdl-shadercross-1ff05be/bin/shadercross
cmake --build build/msl   # build/msl/shaders/*.msl
```

Only Apple's `metal` compiles MSL; the macOS CI job runs it over every generated file.
