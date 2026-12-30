# KlotOR

A clean-room, native 64-bit reimplementation of the Odyssey Engine for *Star Wars: Knights of the Old Republic II — The Sith Lords* (KotOR 2), inspired by OpenMW and written in **[Blood](https://github.com/anomalyco/blood) (`0.0.23`)** with a thin C11 FFI host wrapping **SDL3 (`SDL_GPU`)**.

> **You must own KotOR 2.** KlotOR contains zero copyrighted game assets, strings, or scripts. On launch, it verifies and mounts your own local KotOR 2 installation read-only—never modifying your Steam, GOG, or retail game directory.

---

## Goals & Design Principles

- **Modern PC reliability, faithful feel:** Native 64-bit Vulkan/Metal/D3D12 rendering via `SDL_GPU`, widescreen/ultrawide support, decoupled render vs. simulation timing, and faithful Odyssey lightmaps, TXI materials, and `.gui` layouts.
- **First-class modding & TSLRCM support:** OpenMW-style layered read-only Virtual File System (VFS) that mounts base archives alongside stacked mod overlays—including Steam Workshop **The Sith Lords Restored Content Mod (TSLRCM, ID `485537937`)**—with non-destructive virtual patching (`2DA`/`TLK`/`GFF` merging & `TSLPatcher` `changes.ini`) planned for a later phase.
- **Strict clean-room (MIT / Apache-2.0 compatible):** Authored from scratch using BioWare's public Aurora format specifications, empirical inspection of user-owned game archives, and clean-room binary verification. No code is copied from GPL Odyssey reimplementations.
- **KotOR 2 first, Odyssey-clean:** Targets `GameProfile.Kotor2` first while parameterizing format and table deltas on `GameProfile` so `GameProfile.Kotor1` can be added without a rewrite.

---

## Prerequisites

- **Blood `0.0.23`** (`blood` on `PATH` or `~/.local/bin/blood`)
- **SDL3** development headers & library (`SDL3 >= 3.2`, Vulkan driver for `SDL_GPU` on Linux)
- **`glslc`** (from `shaderc` / Vulkan SDK) to compile GLSL 450 shaders to SPIR-V
- A local copy of **Star Wars: Knights of the Old Republic II — The Sith Lords** (Aspyr Linux/macOS Steam `steamassets/`, Windows Steam, GOG, or retail)

---

## Building & Testing

```sh
# 1. Compile GLSL 450 shaders to SPIR-V
./scripts/build_shaders.sh

# 2. Typecheck, run hermetic synthetic-fixture unit tests, and lint
blood check
blood test
blood lint

# 3. Build the native binary
blood build -o klotor
```

---

## Usage

By default, KlotOR auto-detects a Steam KotOR 2 install (`~/.local/share/Steam/steamapps/common/Knights of the Old Republic II`) and sibling Steam Workshop TSLRCM (`485537937`). You can override either with `--game` / `--mod` or environment variables `KLOTOR_KOTOR2_DIR` and `KLOTOR_TSLRCM_DIR`.

### Verify Installation & Mod Provenance

```sh
./klotor verify
./klotor verify --game "/path/to/Knights of the Old Republic II" --mod "/path/to/tslrcm"
```

Checks required ownership archives (`chitin.key`, `dialog.tlk`, core BIFs, `101per.rim`, `swpc_tex_tpa.erf`), mounts all VFS layers via random-access header/table reads, reports which layer wins for key module resources and `dialog.tlk`, and parses `dialog.tlk`.

### Inspect Any Odyssey Resource

```sh
./klotor inspect 101per.lyt
./klotor inspect 101per.are
./klotor inspect placeables.2da
./klotor inspect 101perz.mdl
./klotor inspect 101perz.wok
./klotor inspect per_tr02.tpc
./klotor inspect dialog.tlk
```

Resolves any resource through the active layered VFS, prints its Odyssey `ResType` ID and winning layer provenance, and displays a structured decode summary.

### View a 3D Module

```sh
# Interactive 3D viewer (defaults to 101per — Peragus Administration Level)
./klotor view --module 101per

# Load any other KotOR 2 module (e.g. Citadel Station, Nar Shaddaa, Ebon Hawk)
./klotor view --module 201tel
./klotor view --module 301nar
./klotor view --module 003ebo

# Deterministic headless render to RGB24 PPM
./klotor view --module 101per --screenshot /tmp/klotor_101per.ppm --frames 3
```

#### Viewer Controls
- **Left/Right Click:** Capture mouse for free-look
- **W / A / S / D:** Move horizontally
- **E / Space** & **Q / C:** Move up / down
- **Shift:** Speed boost (`3.5×`)
- **Arrow Keys:** Keyboard camera look
- **L:** Toggle baked lightmaps vs. hemisphere shading
- **M:** Toggle room walkmesh (`.wok`) wireframe overlay (green = walkable, orange = non-walkable)
- **Esc:** Release mouse capture (press again to quit)

---

## Architecture & Module Documentation

Every module is documented in [docs/README.md](docs/README.md) as a live contextual reference of its architecture, data structures, and invariants:

- [docs/profile.md](docs/profile.md) — `GameProfile`, Odyssey `ResType` IDs, and `ResRef` normalization
- [docs/install.md](docs/install.md) — Ownership verification, case-insensitive path resolution, and Workshop TSLRCM detection
- [docs/vfs.md](docs/vfs.md) — OpenMW-style layered read-only VFS and random-access archive slicing
- [docs/formats/archives.md](docs/formats/archives.md) — `KEY`/`BIF`, `ERF`/`MOD`/`SAV`, and `RIM` parsers
- [docs/formats/data.md](docs/formats/data.md) — `GFF V3.2`, `TLK V3.0`, `2DA V2.b`, `LYT`, and `VIS` parsers
- [docs/formats/assets.md](docs/formats/assets.md) — `TPC`/`TGA` (DXT1/DXT5/TXI), binary `MDL`/`MDX`, and `BWM`/`WOK` parsers
- [docs/scene.md](docs/scene.md) — Module loader, placeables/doors resolution, texture cache, and blend flags
- [docs/viewer.md](docs/viewer.md) — CLI subcommands, Z-up camera, and multi-pass render loop
- [docs/gpu_host.md](docs/gpu_host.md) — `GpuHostSys` FFI boundary, SDL3 `SDL_GPU` C host, and SPIR-V shaders

---

## Roadmap

- [x] **Milestone 1 — Foundation, VFS & 3D Module Viewer:** Ownership verification, layered read-only VFS (base + TSLRCM), core Odyssey parsers (`KEY/BIF`, `ERF/RIM/MOD`, `GFF`, `TLK`, `2DA`, `LYT/VIS`, `TPC/TGA`, `MDL/MDX`, `WOK`), SDL3 `SDL_GPU` renderer, headless screenshot verification, and hermetic unit tests.
- [ ] **Phase 2 — Animation, Movement & Audio/Video:** Skeletal MDL animation & GPU skinning, walkmesh-constrained player/party movement, doors/triggers, OpenAL Soft 3D audio, FFmpeg Miles audio & Bink `.bik` cutscenes, and `.lip` facial sync.
- [ ] **Phase 3 — NWScript Bytecode VM:** Complete `NCS` decoder & stack VM, KotOR 2 `GameProfile` action dispatcher, script event queues, and global variable store.
- [ ] **Phase 4 — Dialogue & Odyssey `.gui` System:** DPI/widescreen-scaled `.gui` renderer, `.dlg` conversation evaluator (with TSL `P1`–`P5`/`S1` script params), Main Menu, Character Creation, HUD, Journal, and Inventory.
- [ ] **Phase 5 — d20 Combat, Force Powers, AI, Crafting & Influence:** Real-time-with-pause combat queue, KotOR 2 d20 rules, Lightsaber/Force Forms, companion AI, Influence, and Workbench/Lab crafting.
- [ ] **Phase 6 — Saves & Full TSLRCM Playthrough:** Versioned BloodTOR save format + read-only original KotOR 2 save folder importer (`GLOBALVARS.res`, `PARTYTABLE.res`, `SAVEGAME.sav`), module transitions, galaxy map, and minigames.
- [ ] **Phase 7 — Virtual TSLPatcher & Polish:** Non-destructive virtual `changes.ini` patching (`2DA`/`TLK`/`GFF`), mod load-order UI/CLI, and optional visual enhancements.

---

## Legal

*Star Wars: Knights of the Old Republic II — The Sith Lords* and the Odyssey Engine are the property of their respective copyright and trademark holders (Lucasfilm Ltd., Disney, Obsidian Entertainment, BioWare, Aspyr). KlotOR is an independent, clean-room engine project and is not affiliated with or endorsed by any of them.
