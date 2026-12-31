# Layered Virtual File System (`src/vfs.blood`)

## Purpose

Implements an OpenMW-style read-only layered VFS that maps canonical lowercase `"<resref>.<ext>"` keys to either loose files on disk or byte ranges inside Odyssey archive containers, plus layered indices for streamed audio (`streammusic/`, `streamsounds/`, `streamvoice/`) and Bink `.bik` cutscenes (`movies/`), tracking exact layer provenance for every asset.

## Data Model

- `VfsSource`:
  - `LooseFile { path, layer }`: Standalone file (for example in `override/`).
  - `ArchiveSlice { path, offset, size, layer }`: Exact byte range within a `.bif`, `.erf`, `.rim`, or `.mod` file.
- `LayerSummary`: Metadata (`name`, `kind`, `entry_count`) recorded as each layer is mounted.
- `Vfs`: Holds `profile`, `data_dir`, active `dialog.tlk` path and provenance (`active_dialog_tlk`, `active_dialog_tlk_layer`), ordered `layers`, `index: Map<str, VfsSource>`, and loose media stem maps (`stream_music`, `stream_sounds`, `stream_voice`, `movies`).

## Random-Access Archive Indexing

`fs_read_range(path, offset, length)` opens a file with `std.sys.Fs.open(..., .Read)`, reads the requested slice via `std.sys.Fs.read_at`, and guarantees `std.sys.Fs.close` runs before propagating any `IoError`.

Mounting large containers (`models.bif`, `swpc_tex_tpa.erf`, `lips/*_loc.mod`) reads only their headers and index tables via `fs_read_range`; individual resource payloads are read lazily on demand in `Vfs.read_resource`.

## Canonical Layer Precedence (`mount_vfs`)

Later layers overwrite earlier keys in `Vfs.index` and the media maps:

1. **Base `chitin.key` + `data/*.bif`** (`mount_key_bifs`)
2. **Base `texturepacks/`**: `swpc_tex_tpc.erf` < `swpc_tex_tpb.erf` < `swpc_tex_tpa.erf` < `swpc_tex_gui.erf` (highest-resolution textures win)
3. **Active module (`mount_module`)**:
   - Base `modules/<mod>.rim` < `<mod>_s.rim` < `<mod>_dlg.erf` < `<mod>.mod` and `lips/<mod>_loc.mod`
   - Each mod layer's `modules/<mod>.*` and `lips/<mod>_loc.mod` (so TSLRCM's `101per.mod` and `101per_loc.mod` override vanilla module and lip-sync archives)
4. **Base `override/`** and base `streammusic/`, `streamsounds/`, `streamvoice/` (recursive up to 3 levels), and `movies/`
5. **Mod layers in order**: overrides `active_dialog_tlk` if the mod ships `dialog.tlk`, mounts mod `override/` (including loose `.lip` files) at highest priority, and layers mod `streammusic/`, `streamsounds/`, `streamvoice/`, and `movies/` (e.g. TSLRCM's `permov08.bik`, `mus_a_visas.mp3`).

## Read & Inspection API

- `Vfs.provenance(key) -> Option<str>`: Returns the winning layer name for a key.
- `Vfs.read_resource(key) -> Option<Vec<u8>>`: Reads full resource bytes from the winning `VfsSource`.
- `Vfs.read_typed(resref, res_type) -> Option<Vec<u8>>`: Convenience wrapper using `res_key`.
- `Vfs.read_audio_resource(name) -> Option<(Vec<u8>, str)>`: Resolves an audio stem across VFS (`override/`/`sounds.bif` `.wav`/`.mp3`), `streamsounds/`, `streamvoice/`, and `streammusic/`.
- `Vfs.resolve_movie_path(name) -> Option<(str, str)>`: Resolves a `.bik` movie stem to `(disk_path, layer)` across base and mod `movies/` layers.
