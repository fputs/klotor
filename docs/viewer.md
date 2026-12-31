# 3D Module Viewer, Movie/Audio Players & CLI (`src/viewer.blood`, `src/main.blood`)

## CLI (`src/main.blood`)

Uses Blood's `@derive(cli.Command)` (`cli.run_as<Cli>`) providing `std.sys.Host`, `GpuHostSys`, `AudioHostSys`, and `VideoHostSys` at the root.

### Subcommands

- `klotor play [--screen <menu|chargen>] [--game <path>] [--mod <path>] [--screenshot <out.ppm>] [--frames 5]` (also launched when `./klotor` is invoked with no subcommand)
  - Boots into KotOR 2's live 3D animated Main Menu (`mainmenu8x6_p.gui` + `mainmenu01.mdl`) → Quick/Custom Character Creation (`CharacterSheet` + `.ltr` random names) → Prologue (`001ebo`) or Peragus (`101per`), with inline Bink movie browsing and Return-to-Main-Menu support.
- `klotor verify [--game <path>] [--mod <path>] [--module 101per]`
  - Runs `verify_kotor2_install` and `mount_vfs`, prints edition, mounted layers, media index counts (`streammusic`, `streamsounds`, `streamvoice`, `movies`), sample provenance, and parses `dialog.tlk`.
- `klotor inspect <resource> [--module 101per] [--game <path>] [--mod <path>]`
  - Resolves `<resource>` through the layered VFS (including audio streams) and prints a structured decode summary for `dialog.tlk`, `.lyt`, `.vis`, `.2da`, GFF (`.are`/`.git`/`.ifo`/`.utp`/`.utd`/`.utc`/`.utt`/`.uts`/`.dlg`/`.gui`), `.ncs` (header stats + mnemonic disassembly with resolved KotOR 2 engine action names), `.tpc`, `.tga`, `.lip`, `.wok`/`.pwk`/`.dwk` (with AABB & adjacency counts), `.mdl`/`.mdx` (with supermodel, skinned mesh, and animation summaries), and `.wav`/`.mp3` (Miles header stripping + FFmpeg decode probe).
- `klotor run-script <script> [--module 101per] [--target <tag>] [--param <int>] [--str-param <str>] [--trace] [--max-steps 250000]`
  - Loads a module's `globalcat.2da`, `dialog.tlk`, and `ObjectRegistry` headlessly (zero GPU/OpenAL init), executes `<script>.ncs` plus immediate `0.0s` delayed/assigned closures, and reports return status (`Void` / `StartingConditional`), execution counts, printed lines, mutated globals, queued movies/transitions, and optional per-instruction `--trace`.
- `klotor view [--module 101per] [--camera <third|free>] [--no-party] [--no-scripts] [--pc <row>] [--lip <resref>] [--screen <hud|inventory|equip|journal|messages|character|map|pause>] [--dlg <resref>] [--screenshot <out.ppm>] [--frames 3]`
  - Mounts the module VFS and runs `run_module_viewer` directly into gameplay with full HUD, 3D mouse picking, dialogue, inventory/equipment/containers, and journal active.
- `klotor play-movie <movie> [--screenshot <out.ppm>] [--frame 30]`
  - Plays a `.bik` cutscene from `movies/` (or a disk path) via FFmpeg + SDL_GPU + OpenAL Soft streaming, or captures a deterministic decoded frame to PPM headlessly.
- `klotor play-audio <resref> [--module 101per] [--seconds 5]`
  - Probes (Miles strip + FFmpeg decode) and optionally plays any KotOR 2 audio asset via OpenAL Soft (`--seconds 0` probes metadata only).

## Viewer Loop (`src/viewer.blood`)

- **Cross-platform shader loading:** Queries `GpuHostSys.shader_format()` (`0 = .spv`, `1 = .dxil`) and loads shaders via `std.path.join("shaders", ...)`.
- **Camera modes (`F3` toggles; `Dialogue` overrides with cinematic camera):**
  - **Third-Person KotOR Walkmesh Camera** (default interactive): orbits behind the Player Character (hold Right-Click + drag to orbit, hold Left+Right-Click to walk forward while steering, `Q`/`E` to orbit left/right, scroll wheel to zoom `0.75–9.5m`, combining horizontal `WalkmeshWorld.is_inside_room` containment with 3D `raycast_camera` against opaque room ceilings, walls, and placeables so ceilings/walls/overhangs never clip), moving the PC via `WASD` (+ `Shift` to run) with smooth shortest-arc yaw turning constrained to `.wok` floors and open doors while companions trail behind.
  - **Free-Fly Debug Camera** (default headless unless `--camera third`): unconstrained 6-DOF flight (`WASD`, `E/Space`, `Q/C`, `Shift 3.5×`, hold Right-Click + drag to look). Pressing `G` drops the PC and party onto the walkable floor beneath the camera (useful in intro cutscene spawns like `101per`'s sealed Kolto tank before Milestone 3 NWScript runs).
- **Live NWScript integration & session persistence:** Initializes `SessionState` (`globalcat.2da` + `dialog.tlk`) and `ScriptRuntime` across module loads; fires `Mod_OnModLoad`, `Mod_OnModStart`, `Mod_OnClientEntr`, `Area.OnEnter`, and creature `OnSpawn` on load, advances `ScriptRuntime.step_runtime` every frame (delayed/assigned `STORE_STATE` closures, `OnUserDefined`, FIFO `ObjectAction` queues, 6s `OnHeartbeat`), plays script-queued Bink movies inline (`Space` skips without quitting; skipped in headless `--screenshot`), and handles `StartNewModule` / area transitions while preserving `SessionState` and placing the party at the destination waypoint.
- **Interactive actions & HUD controls:** Free mouse cursor interacts with HUD buttons and 3D entities via raycast mouse-picking (click to target reticle, double-click or `F` to interact; `Shift+F` force-unlocks); `Tab` switches active party leader; `Space` toggles tactical pause; `U`/`I`/`C`/`J`/`B`/`M` open Equipment, Inventory, Character, Journal, Messages, and Map; `Esc` closes panels, aborts skippable dialogues, or toggles Pause Options; `T` plays a `.lip` demo; `F6` toggles walkmesh wireframe; `F7` toggles lightmaps.
- **Multi-pass draw order:**
  1. Static opaque meshes (`draw_mesh`)
  2. Interactive animated doors, promoted interactive placeables, & animated/GPU-skinned actors + `headhook` heads with `.lip` viseme overlay + `rhand`/`lhand`/`gogglehook` 3D weapon & headgear attachments (`draw_mesh` / `draw_skinned_mesh`)
  3. Static translucent & additive meshes (depth write off)
  4. Optional walkmesh wireframe overlay
  5. Batched 2D Odyssey `.gui` HUD, Dialogue, Panels, and Fade pass (`ui_push_quads` + scissor clipping)
- **Audio listener sync:** Updates `AudioHostSys.set_listener` from the active Z-up camera every frame.
