# Structured Data, Layout & Bytecode Parsers (`src/formats/gff.blood`, `tlk.blood`, `twoda.blood`, `lyt_vis.blood`, `ncs.blood`)

## GFF V3.2 (`src/formats/gff.blood`)

Parses Aurora Generic File Format documents (`.are`, `.git`, `.ifo`, `.utp`, `.utd`, `.utc`, `.dlg`, `.gui`, etc.).

- **Data model:** `GffDoc { file_type, structs: Vec<GffStruct> }`, where each `GffStruct` holds `type_id` and `fields: Vec<GffField>`, and `GffValue` covers all 18 Aurora field types (`Byte`, `Char`, `Word`, `Short`, `DWord`, `Int`, `DWord64`, `Int64`, `Float`, `Double`, `ExoString`, `ResRef`, `LocString`, `Void`, `StructRef`, `List`, `Orientation`, `Vector`).
- **Parsing details:**
  - Validates the 56-byte `V3.2` header and all six section ranges (`struct`, `field`, `label`, `field_data`, `field_indices`, `list_indices`).
  - Preserves original case on 16-byte field labels (`TemplateResRef`, `Mod_Entry_X`, `Placeable List`).
  - Handles single-field structs (`field_count == 1`, direct field index) and multi-field structs (`field_count > 1`, offset into `field_indices`).
- **Query helpers on `GffDoc`:** `get_str`, `get_f32`, `get_u32`, `get_list`, `get_loc_strref` for ergonomic typed reads against struct indices.

## TLK V3.0 (`src/formats/tlk.blood`)

Parses `dialog.tlk` string tables.

- `parse_tlk` validates `"TLK V3.0"`, reads `language_id`, `count`, and `text_base`, then decodes 40-byte string descriptors (`flags`, 16-byte `sound_resref`, `str_off`, `str_len`).
- Text slices are decoded with `std.text.from_utf8_lossy` when bit 0 of `flags` is set and `str_len > 0`.
- `TlkTable.get_text(strref)` returns `.None` for the `0xFFFFFFFF` empty sentinel or out-of-bounds indices.

## 2DA V2.b (`src/formats/twoda.blood`)

Parses binary 2D array tables (`placeables.2da`, `genericdoors.2da`, etc.).

- Validates `"2DA V2.b\n"`, parses NUL-terminated tab-separated lowercase column headers, `row_count`, tab-terminated row labels, `row_count * col_count` `u16` cell offsets, and the trailing NUL-terminated string blob.
- `TwoDaTable.cell(row, col_name)` looks up columns case-insensitively and maps empty strings and `"****"` sentinels to `.None`.

## LYT & VIS (`src/formats/lyt_vis.blood`)

- `parse_lyt`: Line-oriented ASCII parser reading `roomcount` entries (`LytRoom { model, x, y, z }`) and `doorhookcount` entries (`LytDoorHook { room, door_name, x, y, z, qx, qy, qz, qw }`), normalizing model/door names to lowercase.
- `parse_vis`: Line-oriented ASCII parser building `VisGraph { entries: Vec<VisEntry> }` mapping each room name to the list of rooms visible from it.

## Compiled NWScript `NCS V1.0` (`src/formats/ncs.blood`)

Pure big-endian bytecode decoder and disassembler for compiled Odyssey `.ncs` scripts (zero I/O or FFI).

- **`parse_ncs`**: Validates the 13-byte header (`"NCS V1.0"`, size marker `0x42`, big-endian `u32` bytecode size), decodes all 47 opcodes (`0x01`–`0x2D`) into `NcsInstr` with typed `NcsOperand` payloads (`Int`, `Float`, `Str`, `Obj`, `StackCopy`, `Action`, `StructSize`, `Destruct`, `StoreState`), and builds an O(1) `offset_to_idx: Map<u32, u64>` table for jump resolution.
- **`format_ncs_instr` / `disassemble_ncs`**: Formats offset-annotated mnemonics with resolved jump targets and `GameProfile`-specific engine action names (`action_name`).
