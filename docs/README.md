# KlotOR Architecture & Module Index

KlotOR is a clean-room, 64-bit Odyssey Engine implementation targeting *Star Wars: Knights of the Old Republic II — The Sith Lords* (`GameProfile.Kotor2`) on Linux and Windows. The engine core, VFS, binary format parsers, animation, walkmesh physics, and world simulation are written in Blood (`0.0.23`); platform windowing, GPU rendering, 3D audio, and video decoding live behind thin ISO C11 FFI hosts (`c_host/`) wrapping SDL3 (`SDL_GPU`), OpenAL Soft, and FFmpeg.

## Layered Structure

1. **Core Types & Resource Identity:** [profile.md](profile.md) (`src/profile.blood`) — `GameProfile`, Odyssey `ResType` IDs, and `ResRef` normalization
2. **Installation Verification:** [install.md](install.md) (`src/install.blood`) — Cross-platform ownership verification, case-insensitive path resolution, and Workshop TSLRCM detection
3. **Layered Read-Only VFS:** [vfs.md](vfs.md) (`src/vfs.blood`) — OpenMW-style layered read-only VFS, `lips/`, stream audio, and movie resolution
4. **Pure Binary Format Parsers (`src/formats/`):**
   - [formats/archives.md](formats/archives.md) (`key_bif.blood`, `erf.blood`) — `KEY`/`BIF`, `ERF`/`MOD`/`SAV`, and `RIM` parsers
   - [formats/data.md](formats/data.md) (`gff.blood`, `tlk.blood`, `twoda.blood`, `lyt_vis.blood`, `ncs.blood`) — `GFF V3.2`, `TLK V3.0`, `2DA V2.b`, `LYT`, `VIS`, and `NCS V1.0` bytecode parsers
   - [formats/assets.md](formats/assets.md) (`tpc.blood`, `mdl.blood`, `wok.blood`, `lip.blood`, `audio.blood`) — `TPC`/`TGA`, binary `MDL`/`MDX` (skeletal animation & skinning), `BWM`/`WOK` AABB, `LIP V1.0`, and Miles audio normalization
5. **NWScript Bytecode VM & Session State (`src/script/`):** [script.md](script.md) (`session.blood`, `actions_table.blood`, `actions_dispatch.blood`, `vm.blood`) — NWScript stack VM, `STORE_STATE` closures, 877-action KotOR 2 dispatcher, and cross-module `SessionState`
6. **Animation, Walkmesh, `ObjectRegistry` & World Simulation:** [world.md](world.md) (`src/anim.blood`, `src/walkmesh.blood`, `src/world.blood`) — Supermodel animation evaluator, `.lip` viseme blending, walkmesh collision/wall-sliding (`.wok`/`.dwk`/`.pwk`), hybrid `ObjectRegistry`, doors, placeables, waypoints, triggers, and party AI
7. **Scene Assembly:** [scene.md](scene.md) (`src/scene.blood`) — Module loader, animated actors/doors/placeables, waypoints, triggers, 3D audio emitters, texture/audio caches, and headless script world loader
8. **Viewer, Movie/Audio Players & CLI:** [viewer.md](viewer.md) (`src/viewer.blood`, `src/main.blood`) — CLI subcommands (`verify`, `inspect`, `view`, `run-script`, `play-movie`, `play-audio`), third-person & free-fly cameras, multi-pass renderer, and inline/standalone movie & audio players
9. **Native GPU Host & Shaders:** [gpu_host.md](gpu_host.md) (`src/host_ffi.blood`, `c_host/kl_gpu.c`, `shaders/`) — `GpuHostSys` FFI boundary, cross-platform SDL3 `SDL_GPU` C host, and SPIR-V/DXIL shaders
10. **Native Audio & Video Hosts:** [audio_video_host.md](audio_video_host.md) (`src/host_ffi.blood`, `c_host/kl_audio.c`, `c_host/kl_video.c`) — `AudioHostSys` / `VideoHostSys` FFI boundaries, OpenAL Soft 3D audio, and FFmpeg Miles/Bink hosts
11. **Debug QA Telemetry & Logging:** [debug.md](debug.md) (`src/debug.blood`, `src/debug_main.blood`, `klotor.debug.main`) — Debug-build-only structured JSONL logging (`KlLog`), `F10` QA snapshots, and `F9` live mirror
12. **Verification Suite:** `src/formats_tests.blood` & `src/script_tests.blood` — Hermetic synthetic-fixture unit tests for all parsers, NWScript VM opcodes/`STORE_STATE` closures/globals/object registry, animation/skinning evaluation, walkmesh & `.pwk` collision, triggers, and debug JSONL formatting

## Cross-Cutting Invariants

- **Data flow direction:** `install` → `vfs` → `formats/*` → `script/*` / `anim` / `walkmesh` / `world` → `scene` → `viewer` → `host_ffi` → `c_host/kl_{gpu,audio,video}.c`.
- **No I/O in parsers:** Everything in `src/formats/` takes borrowed `[u8]` slices and fails with `FormatError`.
- **Cross-platform Windows + Linux portability:** All C hosts adhere strictly to ISO C11 (zero POSIX-only APIs or VLAs), use UTF-8-safe file I/O (`SDL_IOFromFile`, FFmpeg), and ship both Bash and PowerShell shader build scripts.
- **Read-only game mounts:** User game directories and Steam Workshop mod directories are opened read-only and never modified.
- **Coordinate system:** World geometry uses Odyssey's right-handed **Z-up** convention; projection maps clip-space depth to `[0, 1]` for `SDL_GPU`.
