# Native GPU Host & Shaders (`src/host_ffi.blood`, `c_host/kl_gpu.c`, `shaders/`)

## FFI Boundary (`src/host_ffi.blood`)

Declares `pub extern service GpuHostSys` binding flat primitive and slice arguments to `kl_*` C symbols declared in `package.blood` (linked against `SDL3` and `m`):

- Lifecycle: `kl_gpu_init`, `kl_gpu_shutdown`, `kl_gpu_load_shaders`, `kl_gpu_now_ns`
- Resource upload: `kl_gpu_upload_texture_rgba8`, `kl_gpu_upload_mesh`
- Frame submission: `kl_gpu_begin_frame`, `kl_gpu_draw_mesh`, `kl_gpu_end_frame`
- Input & capture: `kl_gpu_poll_input`, `kl_gpu_save_screenshot_ppm`

No raw C pointers cross the Blood/C boundary; textures and meshes are referenced by opaque 1-based `u32` handles (`0` denotes failure/invalid).

## SDL3 `SDL_GPU` Host (`c_host/kl_gpu.c`)

- **Render targets:** Always renders into an offscreen `R8G8B8A8_UNORM` color texture (`COLOR_TARGET | SAMPLER`) paired with a `D32_FLOAT` depth texture (`DEPTH_STENCIL_TARGET`), resized automatically when the window resizes.
  - In windowed mode, `kl_gpu_end_frame` acquires the swapchain texture and blits the offscreen color target onto it via `SDL_BlitGPUTexture`.
  - In headless mode (`headless != 0`), no window is created; command buffers submit directly to the GPU device and `kl_gpu_save_screenshot_ppm` downloads the offscreen texture via a download transfer buffer and writes an RGB24 `P6` PPM.
- **Graphics pipelines:** Four pipelines share the same 10-float vertex layout (`pos3`, `norm3`, `uv0_2`, `uv1_2`) and SPIR-V shaders, selected per draw call from `flags`:
  - `pipeline_solid`: Opaque (`enable_blend = false`, `enable_depth_write = true`)
  - `pipeline_alpha`: Alpha blend (`SRC_ALPHA / ONE_MINUS_SRC_ALPHA`, `enable_depth_write = false`)
  - `pipeline_additive`: Additive blend (`SRC_ALPHA / ONE`, `enable_depth_write = false`)
  - `pipeline_wire`: Wireframe (`SDL_GPU_FILLMODE_LINE`, `enable_depth_write = true`)
- **Texture & mesh pools:** Static handle tables (`KL_MAX_TEXTURES = 4096`, `KL_MAX_MESHES = 8192`) uploaded synchronously via SDL copy passes and released on `kl_gpu_shutdown`.
- **Input state ABI (`kl_gpu_poll_input`):** Writes 10 floats: `[move_fwd, move_right, move_up, speed_mult, mouse_dx, mouse_dy, viewport_w, viewport_h, toggle_lightmaps, toggle_walkmesh]`; returns `0` when quit is requested.

## Shaders (`shaders/room.vert`, `shaders/room.frag`)

Authored in GLSL 450 and compiled to SPIR-V (`shaders/room.{vert,frag}.spv`) via `./scripts/build_shaders.sh` (`glslc`).

- **Descriptor sets (SDL3 `SDL_GPU` SPIR-V convention):**
  - Vertex UBO (`set = 1, binding = 0`): `mat4 u_mvp` (pushed via `SDL_PushGPUVertexUniformData`)
  - Fragment samplers (`set = 2, binding = 0..1`): `u_diffuse` and `u_lightmap`
  - Fragment UBO (`set = 3, binding = 0`): `uvec4(u_flags, 0, 0, 0)` (pushed via `SDL_PushGPUFragmentUniformData`)
- **Shading:**
  - UV coordinates pass straight through (`v_uv0 = in_uv0`, `v_uv1 = in_uv1`) because TPC mip 0 rows are uploaded bottom-to-top matching `v = 0` at row 0.
  - Walkmesh flag (`u_flags & 4`) renders flat green (walkable, bit 3) or orange (non-walkable).
  - Punchthrough flag (`u_flags & 2`) discards fragments with `diff.a < 0.35`.
  - Lightmapped meshes (`(u_flags & 1) != 0 && (u_flags & 16) == 0`) modulate `diff.rgb * (lm * 1.22 + 0.03)`; unlightmapped meshes use a Z-up hemisphere term (`0.55 + 0.45 * dot(n, sun)`).
  - Opaque draws force output alpha to `1.0`; transparent/additive draws (`u_flags & 96`) preserve `diff.a`.
