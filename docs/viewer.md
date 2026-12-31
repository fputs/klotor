# 3D Module Viewer, Movie/Audio Players & CLI (`src/viewer.blood`, `src/main.blood`)

## CLI (`src/main.blood`)

Uses Blood's `@derive(cli.Command)` (`cli.run_as<Cli>`) providing `std.sys.Host`, `GpuHostSys`, `AudioHostSys`, and `VideoHostSys` at the root.

### Subcommands

- `klotor verify [--game <path>] [--mod <path>] [--module 101per]`
  - Runs `verify_kotor2_install` and `mount_vfs`, prints edition, mounted layers, media index counts (`streammusic`, `streamsounds`, `streamvoice`, `movies`), sample provenance, and parses `dialog.tlk`.
- `klotor inspect <resource> [--module 101per] [--game <path>] [--mod <path>]`
  - Resolves `<resource>` through the layered VFS (including audio streams) and prints a structured decode summary for `dialog.tlk`, `.lyt`, `.vis`, `.2da`, GFF (`.are`/`.git`/`.ifo`/`.utp`/`.utd`/`.utc`/`.utt`/`.uts`/`.dlg`/`.gui`), `.tpc`, `.tga`, `.lip`, `.wok`/`.pwk`/`.dwk` (with AABB & adjacency counts), `.mdl`/`.mdx` (with supermodel, skinned mesh, and animation summaries), and `.wav`/`.mp3` (Miles header stripping + FFmpeg decode probe).
- `klotor view [--module 101per] [--camera <third|free>] [--no-party] [--pc <row>] [--lip <resref>] [--screenshot <out.ppm>] [--frames 3]`
  - Mounts the module VFS and runs `run_module_viewer`.
- `klotor play-movie <movie> [--screenshot <out.ppm>] [--frame 30]`
  - Plays a `.bik` cutscene from `movies/` (or a disk path) via FFmpeg + SDL_GPU + OpenAL Soft streaming, or captures a deterministic decoded frame to PPM headlessly.
- `klotor play-audio <resref> [--module 101per] [--seconds 5]`
  - Probes (Miles strip + FFmpeg decode) and optionally plays any KotOR 2 audio asset via OpenAL Soft (`--seconds 0` probes metadata only).

## Viewer Loop (`src/viewer.blood`)

- **Cross-platform shader loading:** Queries `GpuHostSys.shader_format()` (`0 = .spv`, `1 = .dxil`) and loads shaders via `std.path.join("shaders", ...)`.
- **Camera modes (`Tab` toggles):**
  - **Third-Person KotOR Walkmesh Camera** (default interactive): orbits behind the Player Character (hold Right-Click + drag to orbit, hold Left+Right-Click to walk forward while steering, `Q`/`E` to orbit left/right, scroll wheel to zoom `0.75–9.5m`, combining horizontal `WalkmeshWorld.is_inside_room` containment with 3D `raycast_camera` against opaque room ceilings, walls, and placeables so ceilings/walls/overhangs never clip), moving the PC via `WASD` (+ `Shift` to run) with smooth shortest-arc yaw turning constrained to `.wok` floors and open doors while companions trail behind.
  - **Free-Fly Debug Camera** (default headless unless `--camera third`): unconstrained 6-DOF flight (`WASD`, `E/Space`, `Q/C`, `Shift 3.5×`, hold Right-Click + drag to look). Pressing `G` drops the PC and party onto the walkable floor beneath the camera (useful in intro cutscene spawns like `101per`'s sealed Kolto tank before Milestone 3 NWScript runs).
- **Interactive actions:** `F` toggles the nearest door (`opening1`/`closing1` + `.dwk` collision + 3D SFX) or confirms an active area transition trigger to reload into `LinkedToModule`; `T` plays a `.lip` facial sync + voice demo on the Player Character head; `L` toggles lightmaps; `M` toggles the walkmesh wireframe overlay.
- **Multi-pass draw order:**
  1. Static opaque meshes (`draw_mesh`)
  2. Interactive animated doors & animated/GPU-skinned actors + `headhook` heads with `.lip` viseme overlay (`draw_mesh` / `draw_skinned_mesh`)
  3. Static translucent & additive meshes (depth write disabled)
  4. Optional walkmesh wireframe overlay
- **Audio listener sync:** Updates `AudioHostSys.set_listener` from the active Z-up camera every frame.
