# Layered Virtual File System (`src/vfs.blood`)

## Purpose

Implements an OpenMW-style read-only layered VFS that maps canonical lowercase `"<resref>.<ext>"` keys to either loose files on disk or byte ranges inside Odyssey archive containers, tracking exact layer provenance for every resource.

## Data Model

- `VfsSource`:
  - `LooseFile { path, layer }`: Standalone file (for example in `override/`).
  - `ArchiveSlice { path, offset, size, layer }`: Exact byte range within a `.bif`, `.erf`, `.rim`, or `.mod` file.
- `LayerSummary`: Metadata (`name`, `kind`, `entry_count`) recorded as each layer is mounted.
- `Vfs`: Holds `profile`, `data_dir`, active `dialog.tlk` path and provenance (`active_dialog_tlk`, `active_dialog_tlk_layer`), ordered `layers`, and `index: Map<str, VfsSource>`.

## Random-Access Archive Indexing

`fs_read_range(path, offset, length)` opens a file with `std.sys.Fs.open(..., .Read)`, reads the requested slice via `std.sys.Fs.read_at`, and guarantees `std.sys.Fs.close` runs before propagating any `IoError`.

Mounting large containers (`models.bif`, `swpc_tex_tpa.erf`) reads only their headers and index tables via `fs_read_range`; individual resource payloads are read lazily on demand in `Vfs.read_resource`.

## Canonical Layer Precedence (`mount_vfs`)

Later layers overwrite earlier keys in `Vfs.index`:

1. **Base `chitin.key` + `data/*.bif`** (`mount_key_bifs`)
2. **Base `texturepacks/`**: `swpc_tex_tpc.erf` < `swpc_tex_tpb.erf` < `swpc_tex_tpa.erf` < `swpc_tex_gui.erf` (highest-resolution textures win)
3. **Active module (`mount_module`)**:
   - Base `modules/<mod>.rim` < `<mod>_s.rim` < `<mod>_dlg.erf` < `<mod>.mod`
   - Each mod layer's `modules/<mod>.rim` < `<mod>_s.rim` < `<mod>_dlg.erf` < `<mod>.mod` (so TSLRCM's `101per.mod` overrides vanilla `101per.rim`, `101per_s.rim`, and `101per_dlg.erf`)
4. **Base `override/`** (`mount_loose_dir`)
5. **Mod layers in order**: overrides `active_dialog_tlk` if the mod ships `dialog.tlk`, then mounts the mod's `override/` directory at highest priority

## Read & Inspection API

- `Vfs.provenance(key) -> Option<str>`: Returns the winning layer name for a key.
- `Vfs.read_resource(key) -> Option<Vec<u8>>`: Reads full resource bytes from the winning `VfsSource`.
- `Vfs.read_typed(resref, res_type) -> Option<Vec<u8>>`: Convenience wrapper using `res_key`.
