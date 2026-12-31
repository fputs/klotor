# AGENTS.md — KlotOR

## Module Documentation Directive

All modules are documented in `./docs`. For each module, keep an up to date explanation of architecture and design. Do not persist decisions or history, docs are a contextual reference of the module and its code at the time of commit.

See [docs/README.md](docs/README.md) for the module index. Whenever a module's architecture, data layout, public API, FFI contract, or invariants change, update its corresponding document in `./docs` in the same change.

## Milestone QA Plan Directive

Every milestone must include an **ephemeral session-only** QA walkthrough artifact (written to the agent artifact directory, **never** committed or persisted inside the repository) split into **two sections**:

1. **Section 1 — Automated Verification (Agent-Run):** Everything the agent executes and verifies directly (shader compilation, strict C11 portability, `blood check`/`test`/`lint`/`build` for both release `klotor` and debug `klotor-debug`, CLI `verify`/`inspect`, deterministic headless renders, and clean-repo checks) with exact commands and recorded pass/fail results. Once the QA plan is written, run all Section 1 automated validation steps immediately and record their verified status before handing off to the user.
2. **Section 2 — Manual Verification: Feel, Style & Interactive Checks (User-Run):** Interactive items only the user can evaluate—controls and camera feel, animation pacing and visual style, audio mix/spatialization, live cutscene playback, and cross-platform Windows hardware checks—leveraging `klotor-debug` (`F10` QA snapshots, `F9` live mirror, and `events.jsonl`) so the user can show the agent exact frames and logs on demand.

## Milestone Scoping & Fidelity-First Execution

- **Small, visually-verified vertical slices (no giant sweeps):** Never implement more than one major subsystem or a small cohesive group of screens (typically 1–3 screens or one format+renderer pipeline) before building, rendering, and visually inspecting the result. Break large roadmap milestones into numbered sub-milestones (e.g., `5a`, `5b`, `5c`), completing code + automated verification + visual/QA inspection for each slice before starting the next.
- **Full asset inspection before coding:** Before writing rendering, rules, or theme code for any KotOR scene or screen, inspect the actual mounted binary assets first—all MDL nodes, `camerahook` transforms, mesh bounds/materials, lights (`ambientonly`, `radius`, `multiplier`), emitters (render/blend styles, flags, curves, `renderorder`), `.tpc` RGBA/TXI metadata, `2DA`/`dialog.tlk` tables, and mounted `.gui` theme assets (border/corner/edge/fill resrefs and palette colors).
- **Zero compensating magic constants (3D scenes & rules):** Never add arbitrary scale factors, brightness boosts, or guessed FOV/alpha multipliers to mask a 3D visual discrepancy. Derive camera projection, pass order, blend modes, and colors directly from the mounted assets (or REA evidence from the original binary). If a 3D scene looks wrong, diagnose the missing asset property or pipeline order rather than layering a band-aid.
- **Cross-screen regression check on shared pipelines:** Any change to shared shaders (`shaders/`), `c_host/kl_gpu.c`, `src/particles.blood`, or `src/ui/renderer.blood` must be visually re-verified across every screen that exercises it (for example, rendering both `--screen menu` and `--screen chargen` whenever editing particles or character lighting), and QA hooks (`klotor-debug` `F10`/`F9`) must be wired in every interactive entry loop (`run_play_app` and `run_module_viewer`).

## Working with Blood (`0.0.23`)

Do not guess Blood syntax, ownership rules, effects, or stdlib signatures—query the installed toolchain directly:

```sh
blood guide              # overview & core laws
blood guide language     # syntax, types, enums, matching, loops, closures
blood guide bytes        # Bytes, [u8], std.bytes.Reader/Writer
blood guide effects      # needs/fails/provide, try/catch
blood guide ffi          # extern service & C FFI conventions
blood guide testing      # test blocks, blood test flags
blood guide traps        # common compiler/runtime pitfalls
```

If `blood` is not on `PATH`, invoke `/home/evan/.local/bin/blood`.

### Blood Conventions Enforced Here

- **Math & bitcasts:** Use `std.f32.from_bits` / `std.f32.to_bits` / `std.f64.from_bits` and `std.f64.{sin,cos,tan,atan2}`.
- **Random-access archive I/O:** Use `std.sys.Fs.open` + `std.sys.Fs.read_at` (`fs_read_range` in `src/vfs.blood`) for BIF/ERF/RIM/MOD files rather than loading full multi-hundred-MB archives into RAM.
- **Zero-findings lint gate:** `blood-lint.json` has `{"allow": []}` — keep `blood lint` at `0 lint findings`:
  - Do not pass `.clone()` to read-borrow parameters (`needless_clone` / `clone_in_loop`).
  - Do not use catch-all `_ => ...` or empty `() => ...` in `catch` blocks (`silent_catch` / `empty_catch_swallow`); name expected error variants explicitly.
  - Do not leave unused `pub` functions untested/unwired in production (`unwired_export`).
  - Group 4+ adjacent `str` parameters into a named struct (`swappable_str_params`).

## Build, Shaders & Verification

```sh
./scripts/build_shaders.sh   # compile shaders/{room,skinned,video} -> .spv via glslc (or scripts/build_shaders.ps1 on Windows)
blood pkg lock               # refresh package.lock if package.blood deps change
blood check                  # fast typecheck & ownership check
blood test                   # hermetic synthetic-fixture unit tests (src/formats_tests.blood)
blood lint                   # must exit 0 with 0 lint findings
blood build -o klotor                              # compile release native SDL3/SDL_GPU + OpenAL Soft + FFmpeg binary
blood build klotor.debug.main --dev -o klotor-debug # compile debug QA binary (JSONL logging, F10 snapshots, F9 live mirror)
```

### Live & Visual Verification (Read-Only Against Local Game Data)

```sh
./klotor verify
./klotor inspect 101per.lyt
./klotor view --module 101per --screenshot /tmp/klotor_101per.ppm --frames 3
```

- Override default install/mod paths with `--game <path>` / `--mod <path>` or env vars `KLOTOR_KOTOR2_DIR` and `KLOTOR_TSLRCM_DIR`.
- Shaders use SDL3 `SDL_GPU` SPIR-V descriptor set rules: vertex uniforms `set = 1, binding = 0`; fragment samplers `set = 2, binding = 0..1`; fragment uniforms `set = 3, binding = 0`.
- Right-handed **Z-up** world coordinates (`+Z` up), `Z in [0, 1]` projection depth, and TPC textures uploaded row-0-first without extra UV vertical flip.

## Clean-Room & Architecture Invariants

- **Authentic world, rules & look-and-feel with Native-Styled Modern UI/UX (all-in, no Classic UI toggle):** KlotOR keeps 3D scenes, `.mdl` `camerahook` rigs, lighting, particles, animations, `2DA` rules, `NWScript` VM (`.ncs`), `.dlg` conversations, `dialog.tlk` strings, `.jrl`/`.uti` data, and audio faithfully data-driven from the user's mounted game files. For 2D interfaces, KlotOR uses a single unified **Native-Styled Modern UI** (`src/ui/{theme,layout,widgets}.blood`)—responsive across 16:9/21:9/4K displays with crisp scalable typography and modern RPG ergonomics—skinned exclusively from mounted KotOR assets (9-slice `BORDER`/`HILIGHT` textures, icons, portraits, colors, UI SFX) extracted at runtime via `UiTheme`. Never ship unthemed programmer-placeholder panels or hardcode copyrighted assets, and do not emulate legacy `800×600` `.gui` pixel coordinates or maintain a Classic UI toggle. This delivers unmistakable KotOR look-and-feel, crisp modern UX, automatic K1/K2 re-theming, and compatibility with texture, icon, recolor, and content mods in `override/`.
- **Strict clean-room (MIT/Apache-2.0 compatible):** Never copy code from GPL Odyssey reimplementations (`reone`, `xoreos`, etc.). Author all parsers and engine logic cleanly from BioWare Aurora specs, public format docs, local asset inspection, and REA evidence.
- **Zero copyrighted assets in repo:** Never commit extracted KotOR 2 assets, strings, screenshots of game assets, or binary dumps. Unit tests in `src/formats_tests.blood` use hermetic synthetic byte fixtures only.
- **Pure parsers, thin C hosts (Linux + Windows):** All binary format parsers (`src/formats/`) operate on borrowed `[u8]` slices and return `FormatError`—no FFI or filesystem I/O inside `src/formats/`. All native GPU, audio, and video calls stay behind flat `kl_*` symbols in `src/host_ffi.blood` and strict ISO C11 files under `c_host/` (`kl_gpu.c`, `kl_audio.c`, `kl_video.c`).
- **KotOR 2 first, clean `GameProfile`:** Target `GameProfile.Kotor2` while keeping format/table deltas parameterized on `GameProfile` so `GameProfile.Kotor1` can be added without rewrites.
- **Read-only game mounts:** Never write to or mutate the user's KotOR 2 install or Steam Workshop directories.
