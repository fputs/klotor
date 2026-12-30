# KlotOR Architecture & Module Index

KlotOR is a clean-room, 64-bit Odyssey Engine implementation targeting *Star Wars: Knights of the Old Republic II — The Sith Lords* (`GameProfile.Kotor2`). The engine core, VFS, and binary format parsers are written in Blood (`0.0.23`); platform windowing, input, and GPU rendering live behind a thin C11 FFI host (`c_host/kl_gpu.c`) wrapping SDL3 (`SDL_GPU`).

## Layered Structure

1. **Core Types & Resource Identity:** [profile.md](profile.md) (`src/profile.blood`)
2. **Installation Verification:** [install.md](install.md) (`src/install.blood`)
3. **Layered Read-Only VFS:** [vfs.md](vfs.md) (`src/vfs.blood`)
4. **Pure Binary Format Parsers (`src/formats/`):**
   - [formats/archives.md](formats/archives.md) (`key_bif.blood`, `erf.blood`)
   - [formats/data.md](formats/data.md) (`gff.blood`, `tlk.blood`, `twoda.blood`, `lyt_vis.blood`)
   - [formats/assets.md](formats/assets.md) (`tpc.blood`, `mdl.blood`, `wok.blood`)
5. **Scene Assembly:** [scene.md](scene.md) (`src/scene.blood`)
6. **Viewer & CLI Entry Point:** [viewer.md](viewer.md) (`src/viewer.blood`, `src/main.blood`)
7. **Native GPU Host & Shaders:** [gpu_host.md](gpu_host.md) (`src/host_ffi.blood`, `c_host/kl_gpu.c`, `shaders/room.vert`, `shaders/room.frag`)
8. **Verification Suite:** `src/formats_tests.blood` (hermetic synthetic-fixture tests for all parsers and profile helpers)

## Cross-Cutting Invariants

- **Data flow direction:** `install` → `vfs` → `formats/*` → `scene` → `viewer` → `host_ffi` → `c_host/kl_gpu.c`.
- **No I/O in parsers:** Everything in `src/formats/` takes borrowed `[u8]` slices and fails with `FormatError`.
- **Read-only game mounts:** User game directories and Steam Workshop mod directories are opened read-only and never modified.
- **Coordinate system:** World geometry uses Odyssey's right-handed **Z-up** convention; projection maps clip-space depth to `[0, 1]` for `SDL_GPU`.
