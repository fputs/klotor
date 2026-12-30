# Module Scene Assembly (`src/scene.blood`)

## Purpose

Loads an entire KotOR 2 module from the layered `Vfs`, resolves its room geometry, walkmeshes, static placeables, doors, and textures, uploads buffers and textures to `GpuHostSys`, and outputs a `LoadedScene` ready for rendering.

## Types

- `SceneDrawItem`: Represents one uploaded draw call (`mesh_id`, `diffuse_tex`, `lightmap_tex`, 4×4 `model_mat`, bitmask `flags`, `is_walkmesh`).
- `LoadedScene`: Holds `module_name`, initial camera spawn (`spawn_x`, `spawn_y`, `spawn_z`, `spawn_yaw`), asset counts (`room_count`, `placeable_count`, `door_count`, `texture_count`), and `draw_items`.

## Loading Pipeline (`load_module_scene`)

1. **Fallback textures:** Uploads 1×1 white (default lightmap / walkmesh) and neutral grey (missing diffuse) RGBA8 textures.
2. **Spawn point:** Parses `module.ifo` (GFF) if present and reads `Mod_Entry_X`, `Mod_Entry_Y`, `Mod_Entry_Z + 1.65`, and `atan2(Mod_Entry_Dir_Y, Mod_Entry_Dir_X)`. Falls back to the first room's origin if `module.ifo` lacks entry fields.
3. **Rooms & walkmeshes:** Parses `<module>.lyt`; for each room, translates by `(room.x, room.y, room.z)`, uploads all renderable sub-meshes from `<room>.mdl`/`.mdx`, and builds separate walkable and non-walkable wireframe meshes from `<room>.wok` (offset `+0.04` in Z to avoid z-fighting).
4. **Placeables & doors:** Parses `<module>.git`, `placeables.2da`, and `genericdoors.2da`:
   - `Placeable List`: resolves `<TemplateResRef>.utp` → `Appearance` row in `placeables.2da` (`modelname`) → uploads model at `(X, Y, Z)` with yaw `Bearing`.
   - `Door List`: resolves `<TemplateResRef>.utd` → `GenericType` row in `genericdoors.2da` (`modelname`) → uploads model at `(X, Y, Z)` with yaw `Bearing`.

## Texture Caching & Blend Flags

`load_or_cache_texture` deduplicates GPU texture uploads by lowercase texture name (preferring `.tga` override over `.tpc`) and derives material flags:

| Flag Bit | Value | Meaning |
| :--- | :---: | :--- |
| Bit 0 | `1` | Mesh has a baked lightmap (`UV1` + `u_lightmap`) |
| Bit 1 | `2` | Punchthrough / alpha-test discard (only when texture is not an envmap/bumpmap) |
| Bit 2 | `4` | Walkmesh wireframe overlay pipeline |
| Bit 3 | `8` | Walkmesh face is walkable (green) vs. non-walkable (orange) |
| Bit 4 | `16` | User toggle: disable lightmaps (hemisphere shading fallback) |
| Bit 5 | `32` | Additive blend pipeline (TXI `blending additive`) |
| Bit 6 | `64` | Alpha blend pipeline (TXI `decal` without envmap, or MDL `transparency_hint > 0`) |

Opaque textures carrying environment-reflection intensity in their alpha channel (`has_envmap`) remain on the opaque pipeline so reflective walls and metal panels never turn transparent.
