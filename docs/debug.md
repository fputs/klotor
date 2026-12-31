# Debug QA Build, Structured Logging & Live View (`src/debug.blood`)

## Purpose

Provides debug-build-only observability so QA and agent-assisted debugging can inspect **both** what is rendered on screen (`PNG`) and exact engine state (`state.json`) plus a complete structured behavior log (`events.jsonl`), with zero runtime cost or exposure in standard release builds.

## Build Separation (`klotor.main` vs. `klotor.debug.main`)

- **Standard / Release Build (`blood build -o klotor`):** Enters `klotor.main`, binds `KlLog.Null` (zero-cost no-op), sets `DebugOptions.enabled = false`, and ignores `F9`/`F10` and `--debug-*` flags.
- **Debug QA Build (`blood build klotor.debug.main --dev -o klotor-debug`):** Enters `klotor.debug.main` (`src/debug_main.blood`), creates an out-of-repo debug directory (`%TEMP%\klotor_debug` on Windows, `/tmp/klotor_debug` on Linux, overridable via `--debug-dir` or `KLOTOR_DEBUG_DIR`), wires `KlLog.Jsonl`, and activates `F9`/`F10` capture hotkeys.

## Structured JSONL Logging (`KlLog`)

- `pub service KlLog default KlLog.Null` with typed `KlField` variants (`Str`, `Int`, `UInt`, `Float`, `Bool`) and severity `KlLogLevel` (`Trace`, `Debug`, `Info`, `Warn`, `Error`).
- `KlLog.Jsonl` appends one compact JSON object per line (`ts_ms`, `level`, `target`, `msg`, plus fields) to `<debug_dir>/events.jsonl` via `GpuHostSys.append_file`, filtered by `--log-level` and comma-separated subsystem prefixes (`--log-filter walkmesh,anim,camera,audio,script`).
- Instrumented across `scene.blood` (`scene.load`, `audio.decode`, `audio.load`), `world.blood` (`anim.transition`, `walkmesh.blocked`, `door.toggle`, `door.state`, `door.locked`, `door.force_unlock`, `placeable.use`, `placeable.locked`, `npc.interact`, `trigger.enter/exit/transition`, `lip.start`), `script/*` (`script.exec`, `script.action`, `script.global`, `script.event`, `script.dialogue_stub`, `script.unimplemented`, `script.error`), and `viewer.blood` (`camera.mode`, `camera.zoom`, `render.toggle`, `debug.drop_pc`, `debug.mirror`, `debug.snapshot`, `video.open`, `video.skip`, plus a 1 Hz `telemetry.heartbeat` at `trace` level). Pure parsers under `src/formats/` remain effect-free.

## QA Snapshots (`F10`) & Live Mirror (`F9` / `--debug-mirror`)

- **`F10` (On-Demand QA Snapshot):** Downloads the active offscreen frame as an atomic RGB24 PNG (`latest_frame.png` + numbered `snap_<N>.png`) via `kl_gpu_save_screenshot_png` alongside matching engine telemetry (`latest_state.json` + `snap_<N>.json`) containing camera pose/orbit/safe distance, PC/party/NPC coordinates, active animations, walkmesh floor height/material, door/placeable lock & open states, active triggers, NWScript VM execution stats, mutated globals, and active journal quests.
- **`F9` or `--debug-mirror <ms>` (Live Mirror):** Atomically refreshes `live.png` and `live_state.json` every `N` ms (default `500 ms` when toggled with `F9`, write `.tmp` → `SDL_RenamePath`) for near-real-time inspection without network sockets or repo pollution.
- **On-Screen Coordinate HUD (`kl_gpu_set_debug_hud`):** Debug builds render a compact translucent top-left overlay (`5×7` built-in bitmap font, zero font library dependencies) showing active module, camera mode (`3P`/`FREE`), live `(X, Y, Z)` map coordinates, live mirror status, and nearby area transition prompts (`F: TRAVEL -> <mod>`). Never allocated or drawn in release builds.
