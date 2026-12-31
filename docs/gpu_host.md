# Native GPU Host, Font Rasterizer & Shaders (`src/host_ffi.blood`, `c_host/kl_{gpu,font}.c`, `shaders/`)

## FFI Boundary (`src/host_ffi.blood`)

Declares `pub extern service GpuHostSys` binding flat primitive and slice arguments to `kl_gpu_*` C symbols declared in `package.blood` (linking `SDL3` on Linux and Windows):

- Lifecycle & format: `kl_gpu_init`, `kl_gpu_shutdown`, `kl_gpu_shader_format`, `kl_gpu_now_ns`, `kl_gpu_sleep_ms`
- Shaders: `kl_gpu_load_shaders`, `kl_gpu_load_skinned_shader`, `kl_gpu_load_video_shaders`, `kl_gpu_load_ui_shaders`, `kl_gpu_load_particle_shaders`
- Resource upload, streaming & typography: `kl_gpu_upload_texture_rgba8`, `kl_gpu_update_texture_rgba8`, `kl_gpu_rasterize_ttf_atlas`, `kl_gpu_upload_mesh`, `kl_gpu_upload_skinned_mesh`
- Frame submission & 2D UI / 3D particle batching: `kl_gpu_begin_frame`, `kl_gpu_set_viewport`, `kl_gpu_reset_viewport`, `kl_gpu_draw_mesh`, `kl_gpu_draw_skinned_mesh`, `kl_gpu_draw_fullscreen_tex`, `kl_gpu_ui_clear`, `kl_gpu_flush_ui`, `kl_gpu_push_particles`, `kl_gpu_ui_push_quads`, `kl_gpu_end_frame`
- Input & capture: `kl_gpu_poll_input`, `kl_gpu_poll_ui_input`, `kl_gpu_set_text_input`, `kl_gpu_save_screenshot_ppm`, `kl_gpu_save_screenshot_png`, `kl_gpu_mkdir`, `kl_gpu_write_file_atomic`, `kl_gpu_append_file`

No raw C pointers cross the Blood/C boundary; textures and meshes are referenced by opaque 1-based `u32` handles (`0` denotes failure/invalid).

## SDL3 `SDL_GPU` Host (`c_host/kl_gpu.c`)

- **Cross-platform backend selection (Linux & Windows):** Requests `SDL_GPU_SHADERFORMAT_SPIRV` first (Vulkan on both Linux and Windows) and falls back to `SDL_GPU_SHADERFORMAT_DXIL` on D3D12-only Windows systems, reporting the active format through `kl_gpu_shader_format()`. Screenshot writes use `SDL_IOFromFile` / `SDL_WriteIO` for UTF-8 path safety on Windows and Linux.
- **Render targets:** Renders into an offscreen `R8G8B8A8_UNORM` color texture (`COLOR_TARGET | SAMPLER`) paired with a `D32_FLOAT` depth texture, resized automatically on window resize. Windowed frames blit to the swapchain; headless frames download via a transfer buffer to RGB24 `P6` PPM.
- **Graphics pipelines:**
  - **Static / rigid (`room.vert` + `room.frag`, 10 floats/vert):** `pipeline_solid` (`SDL_GPU_CULLMODE_BACK`, CCW front-face, depth write on), `pipeline_alpha`, `pipeline_additive` (`SDL_GPU_CULLMODE_NONE`, depth write off), `pipeline_wire`.
  - **GPU-skinned (`skinned.vert` + `room.frag`, 18 floats/vert: `pos3, norm3, uv0_2, uv1_2, joints4, weights4`):** `pipeline_skinned_solid` (`SDL_GPU_CULLMODE_BACK`, CCW front-face), `pipeline_skinned_alpha`, `pipeline_skinned_additive`. Pushes `mat4 u_mvp` + `mat4 u_bones[32]` (`2112` bytes) via `SDL_PushGPUVertexUniformData` (filling unused bone slots with identity).
  - **Fullscreen video (`video.vert` + `video.frag`, 0 vertex buffers):** `pipeline_video` drawing a procedural 3-vertex fullscreen triangle with aspect-preserving letterboxing/pillarboxing.
  - **Depth-tested 3D particles (`particle.vert` + `ui.frag`, 9 floats/vert: `pos3, uv2, rgba4`):** `pipeline_part_alpha` and `pipeline_part_additive` (`depth_test = true`, `depth_write = false`, `cull = NONE`). `kl_gpu_push_particles` captures the active `kl_gpu_set_viewport` rectangle per batch; `kl_gpu_flush_ui` and `kl_gpu_end_frame` upload and draw queued particle batches with matching viewport/scissor bounds against the preserved 3D depth target (`LOADOP_LOAD`) right before the 2D UI pass.
  - **2D Batched UI & layered 3D GUI viewports (`ui.vert` + `ui.frag`, 8 floats/vert: `pos2, uv2, rgba4`):** `pipeline_ui_alpha` and `pipeline_ui_additive` (depth off, `sampler_ui` clamp-to-edge linear, `sampler_ui_repeat`, and `sampler_ui_nearest` via `flags & 4u` for TXI `filter 0` bitmap fonts). `kl_gpu_ui_push_quads` coalesces matching `(tex_id, flags, clip_rect)` batches in CPU RAM; `kl_gpu_flush_ui` flushes queued particle/UI batches onto `color_target` (`LOADOP_LOAD`) and re-opens a depth-cleared 3D render pass so embedded 3D `.gui` viewports (`classsel_p` `3D_MODEL1..6`, `maincg_p` `MODEL_LBL`, `portcust_p` `LBL_HEAD`, `character_p` `LBL_3DCHAR`) render cleanly between background panels and foreground `.gui` borders (`kl_gpu_end_frame`), with the optional debug HUD overlay drawn last.
- **Input state ABIs:** `kl_gpu_poll_ui_input` delivers 24 floats (cursor `mx/my`, left/right press/release/double-click, wheel, viewport, WASD, orbit drag, modifiers), up to 32 discrete `KL_KEY_*` press events, and up to 64 UTF-8 bytes from `SDL_EVENT_TEXT_INPUT` (controlled via `kl_gpu_set_text_input`); `kl_gpu_poll_input` remains available for standalone movie playback.
- **Portable PNG & atomic file helpers:** `kl_gpu_save_screenshot_png` encodes RGB24 PNG using stored-DEFLATE blocks in pure ISO C11 (zero external libraries) and renames atomically via `SDL_RenamePath` for tear-free debug QA snapshots (`F10`) and live mirror (`F9`).
- **TTF Font Atlas Rasterizer (`c_host/kl_font.c`):** Uses vendored public-domain single-header `c_host/third_party/stb_truetype.h` (strict ISO C11, zero external library dependencies on Linux or Windows) to pack Latin-1 (`32..255`) glyphs with 2×2 oversampling into RGBA8 atlases (`kl_gpu_rasterize_ttf_atlas`) for crisp physical-pixel typography of the bundled SIL-OFL Chakra Petch fonts (`assets/fonts/`).
- **Multi-aspect testing override:** `kl_gpu_init` honors optional `KLOTOR_WIDTH` and `KLOTOR_HEIGHT` environment variables (`SDL_getenv`) to test arbitrary aspect ratios (e.g. `2560×1080` ultrawide) cleanly in headless or windowed runs.

## Shaders (`shaders/`)

Authored in GLSL 450 and compiled to SPIR-V (`.spv`, and optionally `.dxil` on Windows) via `./scripts/build_shaders.sh` (Linux/Git Bash) or `scripts/build_shaders.ps1` (Windows PowerShell):

- **`room.vert` / `room.frag`:** Standard static/rigid Odyssey meshes (`set = 1, binding = 0` `u_mvp`; `set = 2, binding = 0..1` `u_diffuse`/`u_lightmap`; `set = 3, binding = 0` `u_flags`). Modulates lightmapped rooms directly (`diff.rgb * lm`), supports opaque self-illuminated meshes (`flags & 128u`, controller `100`), and guards zero-length normals before hemisphere shading.
- **`skinned.vert`:** Linear blend skinning over `u_bones[32]` (`set = 1, binding = 0`) with zero-normal guard, sharing `room.frag`.
- **`video.vert` / `video.frag`:** Procedural fullscreen triangle with `u_video` (`set = 2, binding = 0`) and aspect-ratio UV transform `u_uv_xform` (`set = 3, binding = 0`).
- **`ui.vert` / `ui.frag`:** Screen-pixel 2D UI quads (`set = 1, binding = 0` `u_screen`; `set = 2, binding = 0` `u_tex`) supporting tinted solid fills, 9-slice borders, portraits, minimaps, and bitmap font glyphs.
- **`particle.vert`:** 3D world-space billboard particles (`set = 1, binding = 0` `u_vp`), sharing `ui.frag` with depth testing enabled against the 3D scene.
