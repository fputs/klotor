# AGENTS.md — KlotOR

## Module Documentation Directive

All modules are documented in `./docs`. For each module, keep an up to date explanation of architecture and design. Do not persist decisions or history, docs are a contextual reference of the module and its code at the time of commit.

See [docs/README.md](docs/README.md) for the module index. Whenever a module's architecture, data layout, public API, FFI contract, or invariants change, update its corresponding document in `./docs` in the same change.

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
./scripts/build_shaders.sh   # compile shaders/room.{vert,frag} -> .spv via glslc
blood pkg lock               # refresh package.lock if package.blood deps change
blood check                  # fast typecheck & ownership check
blood test                   # hermetic synthetic-fixture unit tests (src/formats_tests.blood)
blood lint                   # must exit 0 with 0 lint findings
blood build -o klotor        # compile native SDL3/SDL_GPU binary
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
- **Pure parsers, thin C host:** All binary format parsers (`src/formats/`) operate on borrowed `[u8]` slices and return `FormatError`—no FFI or filesystem I/O inside `src/formats/`. All native GPU/windowing calls stay behind flat `kl_*` symbols in `src/host_ffi.blood` and `c_host/kl_gpu.c`.
- **KotOR 2 first, clean `GameProfile`:** Target `GameProfile.Kotor2` while keeping format/table deltas parameterized on `GameProfile` so `GameProfile.Kotor1` can be added without rewrites.
- **Read-only game mounts:** Never write to or mutate the user's KotOR 2 install or Steam Workshop directories.
