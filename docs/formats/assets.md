# Texture, Model, Walkmesh, Lip-Sync & Audio Parsers (`src/formats/`)

## TPC & TGA Textures (`src/formats/tpc.blood`)

Outputs `DecodedTexture { width, height, encoding, alpha_test, blending_additive, blending_punchthrough, has_envmap, is_decal, txi_text, rgba: Vec<u8> }`.

- **`parse_tpc`**:
  - Parses the 128-byte TPC header (`data_size`, `alpha_test`, `width`, `height`, `encoding`, `mip_count`).
  - Detects 6-face vertical cubemaps (`height == 6 * width`) and decodes face 0 for 2D sampling while advancing across all 6 faces to locate trailing TXI metadata.
  - Decodes mip 0 to RGBA8: DXT1 (BC1), DXT5 (BC3), or uncompressed Grayscale/RGB/RGBA/BGRA.
  - Extracts trailing ASCII TXI material directives (`additive`, `punchthrough`, `envmaptexture`/`bumpmaptexture`, `decal`).
- **`parse_tga`**:
  - Decodes 24-bit and 32-bit uncompressed (type 2) and RLE (type 10) `.tga` override textures to RGBA8, honoring top-vs-bottom origin bit `0x20`.

## TXI Bitmap Font Metrics (`src/formats/font.blood`)

- **`parse_txi_font(txi_text, tex_w, tex_h) -> BitmapFontMetrics`**: Parses trailing TXI glyph tables (`numchars`, `fontheight`, `baselineheight`, `texturewidth`, `spacingR`, `spacingB`, `filter`, `upperleftcoords`, `lowerrightcoords`) from KotOR 2 font `.tpc`/`.tga`+`.txi` atlases (`dialogfont16x16`, `fnt_d16x16`, `fnt_d16x16b`, `dialogfont10x10`), converting bottom-up TXI `v` into top-down GPU UVs (`1.0 - v`).
- **`measure_font_line` / `wrap_font_text`**: Computes pixel widths and word-wrapped line breaks for `.gui` text layout.

## Binary MDL & MDX Models (`src/formats/mdl.blood`)

- **`parse_mdl(mdl, mdx, profile) -> MdlModel`**:
  - Validates the 12-byte binary prefix (`marker == 0`); all internal MDL offsets are resolved relative to `MDL_BASE = 12`.
  - Detects KotOR 2 (340-byte trimesh header) vs. KotOR 1 (332-byte trimesh header) via `fn_ptr1`, falling back to `profile`.
  - Preserves the full bind-pose node tree (`nodes: Vec<MdlNode>`) with `node_num`, `parent_idx`, `name`, `pos`, `(w, x, y, z)` `orient`, `bind_world`, `children`, and `mesh_idx`.
  - For renderable trimesh nodes (`MDL_NODE_TRIMESH`, excluding `MDL_NODE_AABB` and `MDL_NODE_SABER`):
    - Produces pre-baked model-space vertices (`vertices`, 10 floats/vert) for static room/placeable geometry, plus node-local vertices (`local_vertices`, 10 floats/vert) for rigid-animated nodes (doors, droids, heads).
    - For `MDL_NODE_SKIN` nodes (`0x0040`), parses the skin header immediately following the trimesh header (`mdx_weights_off` at `+12`, `mdx_bone_idx_off` at `+16`, `bone_map` at `+20/+24`, fallback `bone_node_idx[16]` at `+64`), reads normalized per-vertex bone indices and weights from `.mdx`, and packs 18 floats/vert (`skin_vertices`) alongside `bone_node_nums`.
  - Parses `MDL_NODE_LIGHT` (`0x0002`) nodes into `lights: Vec<MdlLight>` (`ambient_only` header flag at `+68`, plus `radius` controller `88`, `multiplier` `140`, and `color` `76`), mesh `self_illum` (controller `100`), and `MDL_NODE_EMITTER` (`0x0004`) nodes into `emitters: Vec<MdlEmitter>` (`xgrid`/`ygrid`, `render_order` at `+184`, `emitter_flags` at `+220`, `update_style`, `render_style`, `blend_style`, `texture`, `rand_birthrate` controller `240`, and 2/3-point alpha/size/color/velocity/footprint controllers).
  - Parses the model's animation array at `MDL_BASE + 88`: animation headers (`name`, `length`, `transition_time`, `anim_root`, `events`) and per-node controller tracks (`MDL_CTRL_POSITION = 8` linear & Bezier, `MDL_CTRL_ORIENTATION = 20` uncompressed `(x, y, z, w)` & compressed 32-bit `ncols == 2` `(11/11/10)` quaternions, `MDL_CTRL_SCALE = 36`, `MDL_CTRL_ALPHA = 132`, plus per-animation emitter overrides `birthrate`/`rand_birthrate`/`life_exp`/`alpha_mid`/`color_*` used by `charrec_light.mdl`).

## BWM V1.0 Walkmeshes (`src/formats/wok.blood`)

- **`parse_wok(data) -> WokMesh`**:
  - Validates the 136-byte `"BWM V1.0"` header and decodes packed `x, y, z` vertices, `WokFace { v0, v1, v2, material }`, optional 44-byte spatial AABB tree nodes (`aabb_nodes` at `+100/+104`), and optional face adjacency indices (`adjacencies` at `+112/+116`).
- **`wok_material_is_walkable(mat: u32) -> bool`**: Classifies KotOR 2 surface material IDs into walkable terrain vs. non-walkable/obscure/pit surfaces.

## LIP V1.0 Facial Lip-Sync (`src/formats/lip.blood`)

- **`parse_lip(data) -> LipSync`**: Parses the 16-byte `"LIP V1.0"` header (`duration`, `keyframe_count`) and packed 5-byte `{ time: f32, shape: u8 }` viseme keyframes (`shape` in `0..15`).
- **`LipSync.sample(time) -> LipSample`**: Returns `(shape_a, shape_b, blend)` clamped cleanly at track boundaries for interpolating the head/supermodel `talk` animation.

## Miles Sound System Audio Normalization (`src/formats/audio.blood`)

- **`normalize_miles_audio(data) -> NormalizedAudio`**: Pure byte-slice detector that strips KotOR's Miles Sound System fake wrapper headers before passing clean payloads to FFmpeg:
  - **470-byte fake MP3 prefix** (`sounds.bif` SFX starting with `0xFF 0xF3` and `RIFF` at byte `470`) → `RiffWav` at offset `470`.
  - **58-byte fake WAV prefix** (`streammusic/` & `streamvoice/` `RIFF` with chunk size `50` / `0x32`) → `RawMp3` at offset `58`.
  - Standard `RIFF/WAVE`, raw MP3/ID3 (`streamsounds/`, mod `.mp3`), and Ogg pass through at offset `0`.
