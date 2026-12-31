# KlotOR Roadmap

KlotOR's roadmap is organized into five tracks: reach accurate **KotOR 2 + KotOR 1 parity first**, then build **core experience enhancements**, **offline in-game modding**, **visual & audio enhancements**, and **macOS support**—testing every post-parity feature once across both games as it is built.

> **Note:** Completed milestones reflect implemented functionality. Upcoming milestones (5–18) are intentionally high-level and will be deep-planned individually before implementation begins.

## Guiding Principles

- **Dual-game parity before enhancements:** Finish accurate KotOR 2 and KotOR 1 support before adding new features so enhancements are built and verified across both games together.
- **100% in-game experience:** No separate external launcher binary. An asset-independent Engine Shell UI (adapting to KotOR 1's blue/gold and KotOR 2's teal-green/slate themes) handles game switching, mod profiles, settings, and safe-mode fallback, using fast in-process soft-reboots when VFS/mod stacks change.
- **Clean-room & strictly offline modding:** Zero copyrighted assets bundled and no built-in mod downloader—mod tooling auto-detects Steam Workshop directories and user-provided local mod folders/archives.
- **Single-player focus:** Co-op and multiplayer are out of scope for this roadmap.

---

## Track A — Dual-Game Parity & Playable Foundation

- [x] **Milestone 1 — Foundation, VFS & 3D Module Viewer:** Ownership verification, layered read-only VFS (base + TSLRCM), core Odyssey parsers (`KEY/BIF`, `ERF/RIM/MOD`, `GFF`, `TLK`, `2DA`, `LYT/VIS`, `TPC/TGA`, `MDL/MDX`, `WOK`), SDL3 `SDL_GPU` renderer, headless screenshot verification, and hermetic unit tests.
- [x] **Milestone 2 — Animation, Movement & Audio/Video:** Skeletal MDL animation, supermodel chains & GPU skinning, `.lip` facial sync, walkmesh-constrained player/party movement with wall-sliding, interactive animated doors & `.dwk` blockers, polygon triggers, OpenAL Soft 3D audio, FFmpeg Miles audio & Bink `.bik` cutscenes, and Windows + Linux portability.
- [x] **Milestone 3 — NWScript Bytecode VM:** Pure `NCS V1.0` decoder & disassembler, complete stack VM with `STORE_STATE` closures & recursion, full 877-action KotOR 2 `GameProfile` signature table & tiered dispatcher, hybrid `ObjectRegistry` with promoted interactive placeables & waypoints, `globalcat.2da` cross-module `SessionState`, live `klotor view` execution (inline movies, `StartNewModule`, `F`/`Shift+F` lock handling), `klotor run-script`, and `klotor-debug` VM telemetry.
- [x] **Milestone 4 — Dialogue & Native-Styled Modern UI Foundation:** Asset-extracted `UiTheme` (9-slice borders, palette, icons, SFX from mounted `.gui`/`swpc_tex_gui.erf` + `override/`), crisp scalable TTF typography (`stb_truetype` with TXI bitmap fallback), Blood-styled KlotOR branding (title logo & README banner), responsive widescreen/ultrawide layout & widget toolkit (`src/ui/{theme,layout,widgets,feat_browser}.blood`), `.dlg` conversation evaluator (TSL `P1`–`P5`/`S1` dual conditionals/actions, tokens, `CameraModel`/`CameraID`/speaker framing, VO+`.lip`, fades, Human/Computer/Bark modes), Hor+ live 3D Main Menu (`klotor play` / bare `klotor`), non-destructive 6-step Character Creation (`CharacterSheet` + live derived-stat previews + shared Feats Flow Browser + `.ltr` namegen), edge-pinned HUD with 3D mouse picking & tactical pause, Character Record (`Overview | Feats | Force Powers`), Journal (`global.jrl`) & Messages, and searchable Inventory/Equipment (full item stats & dice rolls + dual weapon sets + 3D armor/weapon hooks) + Container looting.
- [ ] **Milestone 5 — d20 Combat, Force Powers, AI, Crafting & Influence:** Real-time-with-pause combat queue, KotOR 2 d20 rules, Lightsaber/Force Forms, companion AI, Influence, and Workbench/Lab crafting.
- [ ] **Milestone 6 — Saves & Full KotOR 2 + TSLRCM Playthrough:** Versioned KlotOR save format + read-only original KotOR 2 save folder importer (`GLOBALVARS.res`, `PARTYTABLE.res`, `SAVEGAME.sav`), module transitions, galaxy map, minigames, and end-to-end KotOR 2 + TSLRCM playthrough verification.
- [ ] **Milestone 7 — KotOR 1 (`GameProfile.Kotor1`) Full Parity & Engine Shell Foundation:** KotOR 1 install discovery, `streamwaves/` VFS routing, 770-action K1 NWScript table, K1 MDL/WOK/DLG/GUI/save/d20-ruleset/minigame deltas, end-to-end KotOR 1 playthrough verification, and the asset-independent Engine Shell (Game Switcher, adaptive K1/K2 color schemes, and clean GPU/OpenAL soft-reboot hooks).
- [ ] **Milestone 8 — Dedicated UI/UX Polish & Flow Pass *(Pre-Enhancements)*:** Full visual, typographic, layout, and interaction craft pass across every Native-Styled Modern UI screen (Main Menu, Character Creation, Level-Up, HUD, Dialogue/Terminal, Equipment, Inventory, Character Record, Journal, Map, Crafting/Workbench, Galaxy Map, Save/Load, and Engine Shell) once both games are fully playable—refining visual hierarchy, spacing, iconography, hover/focus polish, keyboard/mouse ergonomics, and K1/K2 theme cohesion before starting enhancements or modding.

---

## Track B — Core Experience Enhancements *(KotOR 1 & KotOR 2)*

- [ ] **Milestone 9 — Modern Display, High-Refresh-Rate Fidelity & Drop-In Media:** True Hor+ widescreen/ultrawide (16:9, 16:10, 21:9, 32:9) across all 3D cameras/cutscenes, user-configurable UI scale slider & font preferences on top of the unified modern UI toolkit, borderless fullscreen, decoupled fixed-timestep simulation at 60/120/144/240 Hz (eliminating post-combat freeze and swoop/turret framerate bugs), and modern drop-in media support (`.mp4`/`.webm` cutscenes, `.png`/`.dds` textures, `.ogg`/`.flac`/`.opus` audio).
- [ ] **Milestone 10 — Native Controller, Steam Deck & Modern Input:** Full SDL3 Gamepad support across exploration, combat, dialogue, inventory, galaxy map, and minigames, with live KB/M ↔ gamepad hot-switching, adaptive glyphs, radial/quick menus, and handheld UI presets.
- [ ] **Milestone 11 — Quality-of-Life Suite & In-Game Save Inspector ("KSE-Lite"):** Opt-in Purist vs. Enhanced toggles (hide headgear, out-of-combat sprint/run-speed, smarter party follow & anti-stuck, dialogue history log, inventory search/filter/sort & bulk K2 workbench breakdown, optional K2 influence indicator, camera FOV/pitch + Photo Mode), rolling quick-saves/auto-saves, and an in-game recovery inspector for globals, quests, party state, and inventory.

---

## Track C — In-Game Modding Ecosystem *(Offline, KotOR 1 & KotOR 2)*

- [ ] **Milestone 12 — Virtual TSLPatcher / HoloPatcher & Lifted Engine Limits:** Non-destructive in-VFS `changes.ini` evaluator (`2DA`, `TLK`, `GFF`, `SSF`, `.mod` injection) with hash-keyed disk caching, file/2DA/TLK conflict diagnostics, and lifted legacy Odyssey caps (widened `2DA` row indices past 256, expanded script safety limits, 64-bit asset budgets).
- [ ] **Milestone 13 — In-Game Mod Manager & Offline Restored Content Detection:** K1/K2-themed in-game Mod Manager (KB/M + controller) with named profiles, drag-and-drop load order, conflict badges, per-profile save isolation, in-process soft-reboot, and safe-mode recovery. Auto-detects Steam Workshop mods (e.g. TSLRCM `485537937`) and local folders/archives with offline recipe/checksum verification for staple mods (TSLRCM, K2CP, K1CP, PartySwap, M4-78EP, Vanilla+ stacks)—no built-in downloader.
- [ ] **Milestone 14 — Native KlotOR Modding SDK & Live Dev Workbench:** Declarative JSON/TOML diff patches (symbolic keys for `2DA`/`GFF`/`TLK`), opt-in extended scripting hooks without breaking vanilla `.ncs` compatibility, and an in-game live hot-reload & inspection workbench built on `klotor-debug`.

---

## Track D — Visual & Audio Enhancements *(Dedicated Track)*

- [ ] **Milestone 15 — Material Fidelity, Filtering & Crisp Upscaling:** Complete Odyssey TXI material shaders (bump/envmap reflections, animated flipbooks, decals), 16× anisotropic filtering, mipmaps, MSAA/SMAA, GPU-instanced grass & modernized particles, and optional real-time spatial upscaling (e.g. FSR1 / crisp UI scaling) + HD texture/skybox streaming.
- [ ] **Milestone 16 — Dynamic Lighting, Shadows & Post-Processing:** Real-time dynamic point lights for lightsabers, blasters, and Force powers blended with baked Odyssey lightmaps, optional soft shadow maps, toggleable HDR bloom, SSAO, tone mapping, and configurable draw distance/fog.
- [ ] **Milestone 17 — Optional PBR Materials, Custom Shaders & 3D Spatial Audio:** Optional sidecar PBR maps (normal, roughness, metallic, emissive) for next-gen texture packs, enhanced water/skybox/weather rendering, native modder post-FX shader hooks, and OpenAL Soft HRTF headphone spatialization + area acoustic reverb zones.

---

## Track E — Platform Expansion

- [ ] **Milestone 18 — macOS Support (Apple Silicon & Intel):** Native Metal `SDL_GPU` shader pipeline alongside SPIR-V/DXIL, macOS OpenAL Soft + FFmpeg build support, and macOS Steam/Aspyr `.app` install discovery for both KotOR 1 and KotOR 2.
