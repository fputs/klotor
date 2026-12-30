# 3D Module Viewer & CLI (`src/viewer.blood`, `src/main.blood`)

## CLI (`src/main.blood`)

Uses Blood's `@derive(cli.Command)` (`cli.run_as<Cli>`) providing `std.sys.Host` and `GpuHostSys` at the root.

### Subcommands

- `klotor verify [--game <path>] [--mod <path>] [--module 101per]`
  - Runs `verify_kotor2_install` and `mount_vfs`, prints detected edition, mounted layers, total unique resource count, sample provenance, and parses the active `dialog.tlk`.
- `klotor inspect <resource> [--module 101per] [--game <path>] [--mod <path>]`
  - Resolves `<resource>` through the layered VFS, reports its canonical `ResType` ID, size, and winning layer provenance, and prints a structured summary for `dialog.tlk`, `.lyt`, `.vis`, `.2da`, GFF (`.are`/`.git`/`.ifo`/`.utp`/`.utd`/`.utc`/`.dlg`/`.gui`), `.tpc`, `.tga`, `.wok`/`.pwk`/`.dwk`, and `.mdl` (paired with `.mdx`).
- `klotor view [--module 101per] [--game <path>] [--mod <path>] [--screenshot <out.ppm>] [--frames 3]`
  - Verifies the install, mounts the VFS for `--module`, and invokes `run_module_viewer`.

## Camera & Render Loop (`src/viewer.blood`)

- **Projection & View math:**
  - `mat4_perspective_zo`: Right-handed perspective matrix mapping clip-space depth to `[0, 1]` (`near = 0.15`, `far = 400.0`, `fov_y = 60°`).
  - `mat4_look_at_zup`: Right-handed Z-up look-at matrix deriving right = `normalize(forward × (0, 0, 1))` and up = `right × forward`.
- **Interactive controls:**
  - Free-fly camera initialized at `LoadedScene`'s `module.ifo` spawn position/yaw.
  - Mouse-look (click window to capture cursor; `ESC` releases capture, second `ESC` quits), `WASD` horizontal flight, `E`/`Space` up, `Q`/`C` down, `Shift` speed boost (`3.5×`), arrow keys for keyboard look, `L` to toggle lightmaps, `M` to toggle walkmesh wireframe overlay.
- **Multi-pass draw order:**
  1. Opaque & alpha-tested meshes (`(flags & 96) == 0`, depth write enabled)
  2. Translucent & additive meshes (`(flags & 96) != 0`, depth write disabled)
  3. Walkmesh wireframe overlay (when toggled on)
- **Headless screenshot mode:** When `--screenshot <path>` is non-empty, initializes `GpuHostSys` with `headless = 1`, renders `frames` frames, saves an RGB24 PPM via `GpuHostSys.save_screenshot_ppm`, and exits cleanly.
