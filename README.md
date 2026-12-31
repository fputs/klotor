<p align="center">
  <img src="assets/klotor_banner.png" alt="KlotOR — A clean-room Odyssey engine written in Blood" width="100%" />
</p>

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

### Play KotOR 2 (Main Menu → Character Creation → Prologue / Peragus)

```sh
# Launch directly into the 3D animated Main Menu (also default when run with no arguments)
./klotor
./klotor play

# Jump straight to Character Creation or capture deterministic headless UI renders
./klotor play --screen chargen
./klotor play --screenshot /tmp/klotor_menu.ppm --frames 5
```

### Explore a 3D Module Directly (HUD, Dialogue, Inventory, Journal & 3D Audio)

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

#### Controls
- **Left-Click (3D World / HUD):** Click HUD buttons, party portraits, or 3D NPCs/doors/containers (click once to target with reticle, double-click or press `F` to interact)
- **Right-Click + Drag:** Hold to orbit camera (third-person) or free-look (free-fly); release to free cursor
- **Left + Right Click (held):** Walk forward while steering camera (KotOR-style)
- **Mouse Wheel:** Zoom camera distance in third-person mode
- **W / A / S / D:** Walk along walkmesh (third-person, smooth character turning) or fly horizontally (free-fly)
- **Q / E:** Orbit camera left / right (third-person) or move down / up (free-fly)
- **Shift:** Run (third-person) or `3.5×` speed boost (free-fly)
- **Tab:** Switch active party leader (or click party portraits)
- **Space:** Toggle Tactical Pause (or skip/continue inline Bink cutscenes & spoken dialogue lines)
- **U / I / C / J / B / M:** Open Equipment (dual weapon sets + 3D gear), Inventory, Character Sheet, Journal, Messages, or Area Map
- **1–9 (in Dialogue / Computer Terminal):** Select numbered conversation replies
- **F / Shift+F:** Interact with targeted/nearest transition, door (`Locked` enforced authentically, firing `OnFailToOpen`), usable placeable / loot container, or NPC (`OnDialogue`); hold **Shift+F** to force-unlock
- **T:** Play a `.lip` facial sync + voice demo on the Player Character head
- **G:** Drop the Player Character + party onto the walkable floor under the camera
- **F3 / F6 / F7:** Debug toggles — Free-Fly Debug Camera (`F3`), Walkmesh Wireframe (`F6`), Baked Lightmaps (`F7`)
- **F10 / F9 (`klotor-debug` only):** Save QA snapshot (`F10`) or toggle Live Mirror (`F9`) to `/tmp/klotor_debug` (`%TEMP%\klotor_debug` on Windows)
- **Esc:** Close open panel, abort skippable dialogue, or toggle Pause/Options menu

---

## Architecture & Module Documentation

Every module is documented in [docs/README.md](docs/README.md) as a live contextual reference of its architecture, data structures, FFI contracts, and invariants.

---

## Roadmap

KlotOR follows a multi-track plan documented in [ROADMAP.md](ROADMAP.md):

1. **Track A — Dual-Game Parity & Playable Foundation (Milestones 1–8):** Accurate KotOR 2 + TSLRCM recreation (Milestones 1–4 complete; Milestones 5–6 next), full KotOR 1 (`GameProfile.Kotor1`) parity + adaptive Engine Shell (Milestone 7), and a dedicated **UI/UX Polish & Flow Pass** across all screens once both games are playable (Milestone 8).
2. **Track B — Core Experience (Milestones 9–11):** Widescreen/HiDPI display & media, high-refresh-rate simulation, native controller/Steam Deck mode, and opt-in QoL + in-game save inspector across both games.
3. **Track C — Offline In-Game Modding (Milestones 12–14):** Virtual TSLPatcher/HoloPatcher (`changes.ini`), lifted legacy limits, K1/K2-themed in-game Mod Manager (Workshop & local auto-detection), and native modding SDK.
4. **Track D — Visual & Audio Enhancements (Milestones 15–17):** Dedicated fidelity, dynamic lighting/shadows/post-FX, optional PBR/shader hooks, and 3D spatial audio track.
5. **Track E — Platform Expansion (Milestone 18):** macOS (Apple Silicon & Intel) Metal support.

See [ROADMAP.md](ROADMAP.md) for the full milestone checklist.

---

## Legal

*Star Wars: Knights of the Old Republic II — The Sith Lords* and the Odyssey Engine are the property of their respective copyright and trademark holders (Lucasfilm Ltd., Disney, Obsidian Entertainment, BioWare, Aspyr). KlotOR is an independent, clean-room engine project and is not affiliated with or endorsed by any of them.
