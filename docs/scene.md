# Module Scene Assembly (`src/scene.blood`)

## Purpose

Loads an entire KotOR 2 module from the layered `Vfs` into GPU buffers/textures (`GpuHostSys`), OpenAL audio buffers (`AudioHostSys`), walkmesh collision data (`WalkmeshWorld`), and dynamic entity state (`WorldState`), outputting a `LoadedScene`.

## Types

- `SceneDrawItem`: Static GPU-uploaded draw call (`mesh_id`, `diffuse_tex`, `lightmap_tex`, 4×4 `model_mat`, bitmask `flags`, `is_walkmesh`).
- `SceneLoadOptions`: `{ module_name, spawn_party, pc_appearance }`.
- `LoadedScene`: Holds `module_name`, camera/PC spawn coordinates, asset counts (`room_count`, `placeable_count`, `door_count`, `npc_count`, `trigger_count`, `sound_emitter_count`, `texture_count`), static `draw_items`, and live `world: WorldState`.

## Loading Pipeline (`load_module_scene`)

1. **Fallback textures & spawn point:** Uploads 1×1 white and neutral grey RGBA8 fallbacks; parses `module.ifo` for `Mod_Entry_{X,Y,Z,Dir_X,Dir_Y}` (falling back to the first room's origin).
2. **Rooms & walkmeshes:** Parses `<module>.lyt`; uploads static room meshes from `<room>.mdl`/`.mdx`, builds optional wireframe meshes from `<room>.wok`, registers every room walkmesh in `WalkmeshWorld` (keeping area `.wok` `walkmesh_type == 1` in its pre-transformed world coordinates without re-applying `.lyt` room translation), and snaps spawn `Z` onto the walkmesh.
3. **2DA reference tables:** Loads `placeables.2da`, `genericdoors.2da`, `placeableobjsnds.2da`, `appearance.2da`, `heads.2da`, `ambientmusic.2da`, and `ambientsound.2da`.
4. **Player Character & party companions:** Spawns the PC (default Jedi Exile `pfbbl` + `pfhc01` or `--pc` row from `appearance.2da` + `heads.2da`) and, when `spawn_party` is enabled, up to 2 party companions (`Kreia` and `Atton`) behind the PC on the walkmesh, registering their supermodel animation chains in `AnimLibrary`.
5. **Module `.git` entities & audio:**
   - `Placeable List` → `<TemplateResRef>.utp` → `placeables.2da` static draw items.
   - `Door List` → `<TemplateResRef>.utd` → `genericdoors.2da` + `placeableobjsnds.2da` dynamic animated `WorldDoor`s with `<model>0.dwk` collision blockers and 3D open/close SFX.
   - `Creature List` → `<TemplateResRef>.utc` → `appearance.2da` + `heads.2da` animated/skinned NPCs (`WorldActor`).
   - `TriggerList` → `<TemplateResRef>.utt` → 2D/3D polygon `WorldTrigger`s.
   - `AreaProperties` → starts looping background music (`ambientmusic.2da`) and ambient sound bed (`ambientsound.2da`).
   - `SoundList` → `<TemplateResRef>.uts` → 3D positional or ambient OpenAL `WorldSoundEmitter`s.

## Texture & Audio Caching

- `load_or_cache_texture`: Deduplicates GPU textures by lowercase name (preferring `.tga` over `.tpc`) and sets material flags (bit 0 lightmap, bit 1 punchthrough, bit 2 walkmesh wireframe, bit 3 walkable, bit 4 disable lightmaps, bit 5 additive blend, bit 6 alpha blend). Opaque RGB/DXT1 (`encoding == 2`) and `has_envmap` textures stay on the opaque depth-writing pipeline even when a mesh sets `transparency_hint > 0`.
- `load_or_cache_audio`: Resolves audio via `Vfs.read_audio_resource`, strips Miles wrapper headers via `normalize_miles_audio`, and caches decoded OpenAL buffer handles per `(stem, force_mono)`.
