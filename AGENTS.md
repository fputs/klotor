# AGENTS.md — KlotOR

## Module Documentation Directive

All modules are documented in `./docs`. For each module, keep an up to date explanation of architecture and design. Do not persist decisions or history, docs are a contextual reference of the module and its code at the time of commit.

See [docs/README.md](docs/README.md) for the module index. Whenever a module's architecture, data layout, public API, FFI contract, or invariants change, update its corresponding document in `./docs` in the same change.

## Milestone QA Plan Directive

Every milestone must include an **ephemeral session-only** QA walkthrough artifact (written to the agent artifact directory, **never** committed or persisted inside the repository) split into **two sections**:

1. **Section 1 — Automated Verification (Agent-Run):** Everything the agent executes and verifies directly (shader compilation, strict C11 portability, `blood check`/`test`/`lint`/`build` for both release `klotor` and debug `klotor-debug`, CLI `verify`/`inspect`, deterministic headless renders, and clean-repo checks) with exact commands and recorded pass/fail results. Once the QA plan is written, run all Section 1 automated validation steps immediately and record their verified status before handing off to the user.
2. **Section 2 — Manual Verification: Feel, Style & Interactive Checks (User-Run):** Interactive items only the user can evaluate—controls and camera feel, animation pacing and visual style, audio mix/spatialization, live cutscene playback, and cross-platform Windows hardware checks—leveraging `klotor-debug` (`F10` QA snapshots, `F9` live mirror, and `events.jsonl`) so the user can show the agent exact frames and logs on demand.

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

- **Strict clean-room (MIT/Apache-2.0 compatible):** Never copy code from GPL Odyssey reimplementations (`reone`, `xoreos`, etc.). Author all parsers and engine logic cleanly from BioWare Aurora specs, public format docs, local asset inspection, and REA evidence.
- **Zero copyrighted assets in repo:** Never commit extracted KotOR 2 assets, strings, screenshots of game assets, or binary dumps. Unit tests in `src/formats_tests.blood` use hermetic synthetic byte fixtures only.
- **Pure parsers, thin C hosts (Linux + Windows):** All binary format parsers (`src/formats/`) operate on borrowed `[u8]` slices and return `FormatError`—no FFI or filesystem I/O inside `src/formats/`. All native GPU, audio, and video calls stay behind flat `kl_*` symbols in `src/host_ffi.blood` and strict ISO C11 files under `c_host/` (`kl_gpu.c`, `kl_audio.c`, `kl_video.c`).
- **KotOR 2 first, clean `GameProfile`:** Target `GameProfile.Kotor2` while keeping format/table deltas parameterized on `GameProfile` so `GameProfile.Kotor1` can be added without rewrites.
- **Read-only game mounts:** Never write to or mutate the user's KotOR 2 install or Steam Workshop directories.
