# Texture, Model & Walkmesh Parsers (`src/formats/tpc.blood`, `mdl.blood`, `wok.blood`)

## TPC & TGA Textures (`src/formats/tpc.blood`)

Outputs `DecodedTexture { width, height, encoding, alpha_test, blending_additive, blending_punchthrough, has_envmap, is_decal, txi_text, rgba: Vec<u8> }`.

- **`parse_tpc`**:
  - Parses the 128-byte TPC header (`data_size`, `alpha_test`, `width`, `height`, `encoding`, `mip_count`).
  - Detects 6-face vertical cubemaps (`height == 6 * width`) and decodes face 0 for 2D sampling while advancing across all 6 faces to locate trailing TXI metadata.
  - Decodes mip 0 to RGBA8:
    - Compressed (`data_size > 0`): encoding `2` = DXT1 (BC1, 8 B/block), encoding `4` = DXT5 (BC3, 16 B/block with 48-bit 3-bit alpha LUT + 4-color RGB565 block).
    - Uncompressed (`data_size == 0`): encoding `1` = Grayscale, `2` = RGB, `4` = RGBA, `12` = BGRA.
  - Computes total mip-chain size across all faces to extract trailing ASCII TXI material directives (`additive`, `punchthrough`, `envmaptexture`/`bumpmaptexture`, `decal`).
- **`parse_tga`**:
  - Decodes 24-bit and 32-bit uncompressed (type 2) and RLE (type 10) `.tga` override textures to RGBA8, honoring top-vs-bottom origin bit `0x20`.

## Binary MDL & MDX Models (`src/formats/mdl.blood`)

- **`parse_mdl(mdl, mdx, profile) -> MdlModel`**:
  - Validates the 12-byte binary prefix (`marker == 0`); all internal MDL offsets are resolved relative to `MDL_BASE = 12`.
  - Detects KotOR 2 vs. KotOR 1 layout via `fn_ptr1` (`4285200` / `4284816` → KotOR 2, `4273776` / `4273392` → KotOR 1, falling back to `profile`).
  - Reads model bounding box, supermodel name, and the node name offset table at `MDL_BASE + 184`.
  - Recursively traverses the node hierarchy (`walk_mdl_node`, bounded to depth 64), composing column-major 4×4 transforms from node position and Odyssey `(w, x, y, z)` orientation quaternions.
  - For renderable trimesh nodes (`MDL_NODE_TRIMESH`, excluding `MDL_NODE_AABB` and `MDL_NODE_SABER`):
    - Accounts for KotOR 2's 340-byte trimesh header (`mdx_data_offset` at `+332`, `mdl_verts_offset` at `+336`) vs. KotOR 1's 332-byte header (`+324` / `+328`).
    - Reads interleaved vertex attributes from `.mdx` using `mdx_data_size`, `mdx_data_bitmap`, and per-attribute offsets (position, normal, diffuse `uv0`, lightmap `uv1`), with fallback to raw MDL vertices if `.mdx` is absent.
    - Bakes node-local positions and normals into model space and packs 10 floats per vertex (`px, py, pz, nx, ny, nz, u0, v0, u1, v1`).
    - Reads 32-byte face records (`vertex_indices` at `+26..+32`) into validated `u32` triangle index lists.

## BWM V1.0 Walkmeshes (`src/formats/wok.blood`)

- **`parse_wok(data) -> WokMesh`**:
  - Validates the 136-byte `"BWM V1.0"` header (`walkmesh_type` at `+8`, five `Vec3` anchor/position fields at `+12..+72`, `vertex_count`/`vertex_offset` at `+72/+76`, `face_count`/`face_offset` at `+80/+84`, `materials_offset` at `+88`, `aabb_count` at `+100`).
  - Decodes packed `x, y, z` vertex floats and `WokFace { v0, v1, v2, material }`.
- **`wok_material_is_walkable(mat: u32) -> bool`**: Classifies KotOR 2 surface material IDs into walkable terrain vs. non-walkable/obscure/pit surfaces.
