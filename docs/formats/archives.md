# Archive Format Parsers (`src/formats/key_bif.blood`, `src/formats/erf.blood`)

## Shared Primitives (`src/formats/key_bif.blood`)

- `FormatError`: `Truncated | BadMagic | BadVersion | InvalidOffset | UnsupportedField`. Shared error enum for all parsers in `src/formats/`.
- Bounds-checked little-endian readers over `[u8]`: `match_magic4`, `read_u16_le_at`, `read_u32_le_at`, `read_i32_le_at`, `read_u64_le_at`, `read_f32_le_at`, `read_f64_le_at` (using `std.f32.from_bits` / `std.f64.from_bits`).

## KEY & BIF (`src/formats/key_bif.blood`)

- **`parse_key(data: [u8]) -> KeyArchive`**:
  - Validates 64-byte `KEY V1  ` header.
  - Parses the BIF file table (12 bytes/entry) and normalizes Windows backslashes and uppercase letters in BIF paths (`data\2da.bif` → `data/2da.bif`).
  - Parses the resource key table (22 bytes/entry), decoding `res_id` into `bif_index = res_id >> 20` and `fixed_index = res_id & 0xFFFFF`.
- **`parse_bif_header(header: [u8]) -> (u32, u32, u32)`**:
  - Validates 20-byte `BIFFV1  ` header and returns `(var_count, fix_count, var_table_offset)` for two-step random-access mounting in `Vfs.mount_key_bifs`.
- **`parse_bif_var_table(table_bytes, var_count, fix_count) -> BifIndex`**:
  - Decodes 16-byte variable resource records (`id`, `offset`, `size`, `res_type`).

## ERF, MOD, SAV & RIM (`src/formats/erf.blood`)

- `ArchiveEntry`: Common record `{ resref, res_type, offset, size }`.
- **ERF/MOD/SAV/HAK (`V1.0`)**:
  - `parse_erf_header` validates `"ERF "`, `"MOD "`, `"SAV "`, or `"HAK "` with `"V1.0"` and returns `ErfHeader { entry_count, key_list_offset, res_list_offset }`.
  - `parse_erf_tables` zips the 24-byte key entries (`resref[16]`, `res_id`, `res_type`, `unused`) with the 8-byte resource entries (`offset`, `size`).
- **RIM (`V1.0`)**:
  - `parse_rim_header` validates `"RIM V1.0"` and returns `RimHeader { entry_count, res_list_offset }`.
  - `parse_rim_table` decodes 32-byte resource entries (`resref[16]`, `res_type`, `unused`, `res_id`, `offset`, `size`).

Both container families split header parsing from table parsing so `Vfs` can index large archives without reading their payload bodies.
