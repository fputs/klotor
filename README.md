# KlotOR

A clean-room, native 64-bit reimplementation of the Odyssey Engine for *Star Wars: Knights of the Old Republic II — The Sith Lords* (KotOR 2) targeting **Linux and Windows**, inspired by OpenMW and written in **[Blood](https://github.com/anomalyco/blood) (`0.0.23`)** with thin ISO C11 FFI hosts wrapping **SDL3 (`SDL_GPU`)**, **OpenAL Soft**, and **FFmpeg**.

> **You must own KotOR 2.** KlotOR contains zero copyrighted game assets, strings, or scripts. On launch, it verifies and mounts your own local KotOR 2 installation read-only—never modifying your Steam, GOG, or retail game directory.

---

## Goals & Design Principles

- **Modern PC reliability, faithful feel:** Native 64-bit Vulkan/D3D12/Metal rendering via `SDL_GPU`, OpenAL Soft 3D spatial audio, FFmpeg Miles audio & Bink `.bik` cutscenes, widescreen/ultrawide support, and faithful Odyssey lightmaps, TXI materials, skeletal animation, and `.lip` facial sync.
- **First-class modding & TSLRCM support:** OpenMW-style layered read-only Virtual File System (VFS) that mounts base archives alongside stacked mod overlays—including Steam Workshop **The Sith Lords Restored Content Mod (TSLRCM, ID `485537937`)**—covering modules, `lips/`, `streammusic/`, `streamsounds/`, `streamvoice/`, `movies/`, `override/`, and `dialog.tlk`.
- **Strict clean-room (MIT / Apache-2.0 compatible):** Authored from scratch using BioWare's public Aurora format specifications, empirical inspection of user-owned game archives, and clean-room binary verification. No code is copied from GPL Odyssey reimplementations.
- **KotOR 2 first, Odyssey-clean:** Targets `GameProfile.Kotor2` first while parameterizing format and table deltas on `GameProfile` so `GameProfile.Kotor1` can be added without a rewrite.

---

## Prerequisites

### Linux
- **Blood `0.0.23`** (`blood` on `PATH` or `~/.local/bin/blood`)
- **SDL3** (`>= 3.2`, Vulkan driver for `SDL_GPU`), **OpenAL Soft** (`libopenal`), and **FFmpeg** (`libavformat`, `libavcodec`, `libavutil`, `libswresample`, `libswscale`) development headers & libraries
- **`glslc`** (from `shaderc` / Vulkan SDK) to compile GLSL 450 shaders to SPIR-V

### Windows
- **Blood `0.0.23`** and a C11 toolchain
- **SDL3**, **OpenAL Soft** (`OpenAL32`), and **FFmpeg** (`avformat`, `avcodec`, `avutil`, `swresample`, `swscale`) via vcpkg or MSYS2
- **Vulkan SDK** (`glslc.exe`) for SPIR-V shaders (Vulkan `SDL_GPU` backend works on both Windows and Linux; pass `-Dxil` to `scripts/build_shaders.ps1` if using `shadercross` on a D3D12-only machine)

### Game Data
- A local copy of **Star Wars: Knights of the Old Republic II — The Sith Lords** (Aspyr Linux Steam `steamassets/`, Windows Steam, GOG, or retail)

---

## Building & Testing

```sh
# 1. Compile GLSL 450 shaders to SPIR-V (Linux / Git Bash)
./scripts/build_shaders.sh
#    Or on Windows PowerShell:
#    .\scripts\build_shaders.ps1

# 2. Typecheck, run hermetic synthetic-fixture unit tests, and lint
blood check
blood test
blood lint

# 3. Build the native binary (or debug QA build with JSONL logging + F9/F10 view capture)
blood build -o klotor
blood build klotor.debug.main --dev -o klotor-debug
```

---

## Usage

By default, KlotOR auto-detects KotOR 2 installs on Linux (Steam) and Windows (Steam, GOG Galaxy, classic LucasArts) plus sibling Steam Workshop TSLRCM (`485537937`). You can override either with `--game` / `--mod` or environment variables `KLOTOR_KOTOR2_DIR` and `KLOTOR_TSLRCM_DIR`.

### Verify Installation & Mod Provenance

```sh
./klotor verify
./klotor verify --game "/path/to/Knights of the Old Republic II" --mod "/path/to/tslrcm"
```

### Inspect Any Odyssey Resource

```sh
./klotor inspect 101per.lyt
./klotor inspect 101per.are
./klotor inspect a_106perjump.ncs
./klotor inspect pfbbl.mdl
./klotor inspect s_female02.mdl
./klotor inspect 003000hk50001.lip
./klotor inspect 101perz.wok
./klotor inspect c_boma_atk.wav
./klotor inspect bed_101per.wav
./klotor inspect dialog.tlk
```

### Explore a 3D Module (Animated Characters, Walkmesh, Doors, Triggers & 3D Audio)

```sh
# Interactive third-person walkmesh mode (defaults to 101per — Peragus Administration Level)
./klotor view --module 101per

# Load other KotOR 2 modules (Citadel Station, Nar Shaddaa, Ebon Hawk)
./klotor view --module 201tel
./klotor view --module 301nar
./klotor view --module 003ebo

# Execute any compiled KotOR 2 / TSLRCM NWScript (.ncs) headlessly with globals & trace
./klotor run-script a_106perjump --module 101per
./klotor run-script k_003start --module 003ebo --trace

# Custom PC appearance row, solo (no party), disable live scripts, or launch with a .lip test line
./klotor view --module 101per --pc 91 --no-party --no-scripts
./klotor view --module 101per --lip 003000hk50001

# Deterministic headless screenshots (free-fly or third-person skinned character framing)
./klotor view --module 101per --camera free --screenshot /tmp/klotor_101per_free.ppm --frames 3
./klotor view --module 101per --camera third --screenshot /tmp/klotor_101per_third.ppm --frames 5
```

### Play Bink `.bik` Cutscenes & Miles Audio

```sh
# Play a Bink cutscene with synchronized OpenAL audio (resolves TSLRCM overrides automatically)
./klotor play-movie aspyr
./klotor play-movie permov08

# Deterministic headless Bink frame decode to PPM
./klotor play-movie aspyr --screenshot /tmp/klotor_aspyr.ppm --frame 30

# Probe or play any KotOR 2 WAV/MP3/Miles audio asset
./klotor play-audio bed_101per --seconds 5
./klotor play-audio c_boma_atk --seconds 0
```

#### Viewer Controls
- **Right-Click + Drag:** Hold to orbit camera (third-person) or free-look (free-fly); release to free cursor
- **Left + Right Click (held):** Walk forward while steering camera (KotOR-style)
- **Mouse Wheel:** Zoom camera distance in third-person mode
- **W / A / S / D:** Walk along walkmesh (third-person, smooth character turning) or fly horizontally (free-fly)
- **Q / E:** Orbit camera left / right (third-person) or move down / up (free-fly, with `Space` / `C`)
- **Shift:** Run (third-person) or `3.5×` speed boost (free-fly)
- **F / Shift+F:** Interact with nearest transition, door (`Locked` enforced authentically, firing `OnFailToOpen`), usable placeable (`OnUsed`), or NPC (`OnDialogue`); hold **Shift+F** to force-unlock & open a locked door/placeable
- **Space (during inline Bink cutscene):** Skip script-queued movie without quitting the viewer
- **T:** Play a `.lip` facial sync + voice demo on the Player Character head
- **G:** Drop the Player Character + party onto the walkable floor under the camera (handy in intro cutscene spawns like `101per`'s sealed Kolto tank)
- **F10 (`klotor-debug` only):** Save QA snapshot (`latest_frame.png` + `latest_state.json`) to `/tmp/klotor_debug` (`%TEMP%\klotor_debug` on Windows)
- **F9 (`klotor-debug` only):** Toggle Live Mirror (`live.png` + `live_state.json` refreshed periodically)
- **Tab:** Toggle between Third-Person Walkmesh Camera and Free-Fly Debug Camera
- **Arrow Keys:** Keyboard camera look
- **L:** Toggle baked lightmaps vs. hemisphere shading
- **M:** Toggle room walkmesh (`.wok`) wireframe overlay (green = walkable, orange = non-walkable)
- **Esc:** Quit (or release mouse capture if held)

---

## Architecture & Module Documentation

Every module is documented in [docs/README.md](docs/README.md) as a live contextual reference of its architecture, data structures, and invariants:

- [docs/profile.md](docs/profile.md) — `GameProfile`, Odyssey `ResType` IDs, and `ResRef` normalization
- [docs/install.md](docs/install.md) — Cross-platform ownership verification, case-insensitive path resolution, and Workshop TSLRCM detection
- [docs/vfs.md](docs/vfs.md) — OpenMW-style layered read-only VFS, `lips/`, stream audio, and movie resolution
- [docs/formats/archives.md](docs/formats/archives.md) — `KEY`/`BIF`, `ERF`/`MOD`/`SAV`, and `RIM` parsers
- [docs/formats/data.md](docs/formats/data.md) — `GFF V3.2`, `TLK V3.0`, `2DA V2.b`, `LYT`, `VIS`, and `NCS V1.0` bytecode parsers
- [docs/formats/assets.md](docs/formats/assets.md) — `TPC`/`TGA`, binary `MDL`/`MDX` (skeletal animation & skinning), `BWM`/`WOK` AABB, `LIP V1.0`, and Miles audio normalization
- [docs/script.md](docs/script.md) — NWScript stack VM, `STORE_STATE` closures, 877-action KotOR 2 dispatcher, and cross-module `SessionState`
- [docs/world.md](docs/world.md) — Supermodel animation evaluator, `.lip` viseme blending, walkmesh collision/wall-sliding, hybrid `ObjectRegistry`, doors, placeables, waypoints, triggers, and party AI
- [docs/scene.md](docs/scene.md) — Module loader, animated actors/doors, triggers, 3D audio emitters, and texture/audio caches
- [docs/viewer.md](docs/viewer.md) — CLI subcommands, third-person & free-fly cameras, multi-pass renderer, and movie/audio players
- [docs/gpu_host.md](docs/gpu_host.md) — `GpuHostSys` FFI boundary, cross-platform SDL3 `SDL_GPU` C host, and SPIR-V/DXIL shaders
- [docs/audio_video_host.md](docs/audio_video_host.md) — `AudioHostSys` / `VideoHostSys` FFI boundaries, OpenAL Soft 3D audio, and FFmpeg Miles/Bink hosts
- [docs/debug.md](docs/debug.md) — Debug-build-only structured JSONL logging (`KlLog`), `F10` QA snapshots, and `F9` live mirror

---

## Roadmap

KlotOR follows a multi-track plan documented in [ROADMAP.md](ROADMAP.md):

1. **Track A — Dual-Game Parity (Milestones 1–7):** Accurate KotOR 2 + TSLRCM recreation (Milestones 1–3 complete; Milestones 4–6 in progress) followed immediately by full KotOR 1 (`GameProfile.Kotor1`) parity and the adaptive in-game Engine Shell.
2. **Track B — Core Experience (Milestones 8–10):** Widescreen/HiDPI UI, high-refresh-rate simulation, native controller/Steam Deck mode, and opt-in QoL + in-game save inspector across both games.
3. **Track C — Offline In-Game Modding (Milestones 11–13):** Virtual TSLPatcher/HoloPatcher (`changes.ini`), lifted legacy limits, K1/K2-themed in-game Mod Manager (Workshop & local auto-detection), and native modding SDK.
4. **Track D — Visual & Audio Enhancements (Milestones 14–16):** Dedicated fidelity, dynamic lighting/shadows/post-FX, optional PBR/shader hooks, and 3D spatial audio track.
5. **Track E — Platform Expansion (Milestone 17):** macOS (Apple Silicon & Intel) Metal support.

See [ROADMAP.md](ROADMAP.md) for the full milestone checklist.

---

## Legal

*Star Wars: Knights of the Old Republic II — The Sith Lords* and the Odyssey Engine are the property of their respective copyright and trademark holders (Lucasfilm Ltd., Disney, Obsidian Entertainment, BioWare, Aspyr). KlotOR is an independent, clean-room engine project and is not affiliated with or endorsed by any of them.
