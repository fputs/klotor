# Native GPU Host & Shaders (`src/host_ffi.blood`, `c_host/kl_gpu.c`, `shaders/`)

## FFI Boundary (`src/host_ffi.blood`)

Declares `pub extern service GpuHostSys` binding flat primitive and slice arguments to `kl_gpu_*` C symbols declared in `package.blood` (linking `SDL3` on Linux and Windows):

- Lifecycle & format: `kl_gpu_init`, `kl_gpu_shutdown`, `kl_gpu_shader_format`, `kl_gpu_now_ns`, `kl_gpu_sleep_ms`
- Shaders: `kl_gpu_load_shaders`, `kl_gpu_load_skinned_shader`, `kl_gpu_load_video_shaders`
- Resource upload & streaming: `kl_gpu_upload_texture_rgba8`, `kl_gpu_update_texture_rgba8`, `kl_gpu_upload_mesh`, `kl_gpu_upload_skinned_mesh`
- Frame submission: `kl_gpu_begin_frame`, `kl_gpu_draw_mesh`, `kl_gpu_draw_skinned_mesh`, `kl_gpu_draw_fullscreen_tex`, `kl_gpu_end_frame`
- Input & capture: `kl_gpu_poll_input`, `kl_gpu_save_screenshot_ppm`, `kl_gpu_save_screenshot_png`, `kl_gpu_mkdir`, `kl_gpu_write_file_atomic`, `kl_gpu_append_file`

No raw C pointers cross the Blood/C boundary; textures and meshes are referenced by opaque 1-based `u32` handles (`0` denotes failure/invalid).

## SDL3 `SDL_GPU` Host (`c_host/kl_gpu.c`)

- **Cross-platform backend selection (Linux & Windows):** Requests `SDL_GPU_SHADERFORMAT_SPIRV` first (Vulkan on both Linux and Windows) and falls back to `SDL_GPU_SHADERFORMAT_DXIL` on D3D12-only Windows systems, reporting the active format through `kl_gpu_shader_format()`. Screenshot writes use `SDL_IOFromFile` / `SDL_WriteIO` for UTF-8 path safety on Windows and Linux.
- **Render targets:** Renders into an offscreen `R8G8B8A8_UNORM` color texture (`COLOR_TARGET | SAMPLER`) paired with a `D32_FLOAT` depth texture, resized automatically on window resize. Windowed frames blit to the swapchain; headless frames download via a transfer buffer to RGB24 `P6` PPM.
- **Graphics pipelines:**
  - **Static / rigid (`room.vert` + `room.frag`, 10 floats/vert):** `pipeline_solid` (`SDL_GPU_CULLMODE_BACK`, CCW front-face, depth write on), `pipeline_alpha`, `pipeline_additive` (`SDL_GPU_CULLMODE_NONE`, depth write off), `pipeline_wire`.
  - **GPU-skinned (`skinned.vert` + `room.frag`, 18 floats/vert: `pos3, norm3, uv0_2, uv1_2, joints4, weights4`):** `pipeline_skinned_solid` (`SDL_GPU_CULLMODE_BACK`, CCW front-face), `pipeline_skinned_alpha`, `pipeline_skinned_additive`. Pushes `mat4 u_mvp` + `mat4 u_bones[32]` (`2112` bytes) via `SDL_PushGPUVertexUniformData` (filling unused bone slots with identity).
  - **Fullscreen video (`video.vert` + `video.frag`, 0 vertex buffers):** `pipeline_video` drawing a procedural 3-vertex fullscreen triangle with aspect-preserving letterboxing/pillarboxing.
- **Input state ABI (`kl_gpu_poll_input`):** Writes 17 floats: `[move_fwd, move_right, move_up, speed_mult, mouse_dx, mouse_dy, viewport_w, viewport_h, toggle_lightmaps, toggle_walkmesh, toggle_camera, interact, lip_demo, wheel_delta, drop_pc, toggle_mirror, qa_snapshot]`; returns `0` on quit.
- **Portable PNG & atomic file helpers:** `kl_gpu_save_screenshot_png` encodes RGB24 PNG using stored-DEFLATE blocks in pure ISO C11 (zero external libraries) and renames atomically via `SDL_RenamePath` for tear-free debug QA snapshots (`F10`) and live mirror (`F9`).

## Shaders (`shaders/`)

Authored in GLSL 450 and compiled to SPIR-V (`.spv`, and optionally `.dxil` on Windows) via `./scripts/build_shaders.sh` (Linux/Git Bash) or `scripts/build_shaders.ps1` (Windows PowerShell):

- **`room.vert` / `room.frag`:** Standard static/rigid Odyssey meshes (`set = 1, binding = 0` `u_mvp`; `set = 2, binding = 0..1` `u_diffuse`/`u_lightmap`; `set = 3, binding = 0` `u_flags`).
- **`skinned.vert`:** Linear blend skinning over `u_bones[32]` (`set = 1, binding = 0`), sharing `room.frag`.
- **`video.vert` / `video.frag`:** Procedural fullscreen triangle with `u_video` (`set = 2, binding = 0`) and aspect-ratio UV transform `u_uv_xform` (`set = 3, binding = 0`).
