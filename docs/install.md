# Installation Discovery & Ownership Verification (`src/install.blood`)

## Purpose

Locates a user-owned KotOR 2 installation, detects its platform layout, verifies required game archives exist without mutating disk state, and discovers mod overlay directories (such as Steam Workshop TSLRCM `485537937`).

## Key Types

- `InstallEdition`: `AspyrLinuxSteam` (data under `steamassets/`) or `ClassicOrWindows` (data directly under the install root).
- `ModLayerInfo`: Describes a mod directory (`name`, `path`, and flags `has_dialog_tlk`, `has_modules`, `has_override`).
- `VerifiedInstall`: Output contract consumed by `vfs.mount_vfs`, holding `profile`, `edition`, `root_dir`, `data_dir`, `chitin_key_path`, `dialog_tlk_path`, and ordered `mods`.
- `InstallError`: `NotFound(str) | MissingRequiredFile(str)`.

## Design & Lookup Behavior

- **Case-insensitive filesystem probing:** `find_child_ci` tries a direct lowercase path check first, then falls back to scanning `std.sys.Fs.list(dir)` comparing `ascii_lower(entry.name)`. `resolve_rel_ci` walks slash/backslash-separated relative paths component by component. This allows identical handling of lowercase Linux Aspyr paths (`texturepacks/swpc_tex_tpa.erf`) and mixed-case Windows/GOG paths (`TexturePacks/swpc_tex_tpa.erf`).
- **Default discovery (`discover_default_game_dir`):** Checks `KLOTOR_KOTOR2_DIR`, then `$HOME/.local/share/Steam/steamapps/common/Knights of the Old Republic II` and `$HOME/.steam/steam/steamapps/common/Knights of the Old Republic II`.
- **Ownership markers (`verify_kotor2_install`):** Requires `chitin.key`, `dialog.tlk`, `data/2da.bif`, `data/models.bif`, `data/lightmaps.bif`, `modules/101per.rim`, and `texturepacks/swpc_tex_tpa.erf` to exist under `data_dir`.
- **Mod discovery (`discover_workshop_tslrcm`):** Uses `--mod` if provided, otherwise checks `KLOTOR_TSLRCM_DIR`, then probes `<steamapps>/workshop/content/208580/485537937` relative to the Steam game root.
