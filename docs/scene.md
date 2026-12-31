# Module Scene Assembly (`src/scene.blood`)

## Purpose

Loads an entire KotOR 2 module from the layered `Vfs` into GPU buffers/textures (`GpuHostSys`), OpenAL audio buffers (`AudioHostSys`), walkmesh collision data (`WalkmeshWorld`), and dynamic entity state (`WorldState`), outputting a `LoadedScene`.

## Types

- `SceneDrawItem`: Static GPU-uploaded draw call (`mesh_id`, `diffuse_tex`, `lightmap_tex`, 4×4 `model_mat`, bitmask `flags`, `is_walkmesh`).
- `SceneLoadOptions`: `{ module_name, spawn_party, pc_appearance }`.
- `LoadedScene`: Holds `module_name`, camera/PC spawn coordinates, asset counts (`room_count`, `placeable_count`, `door_count`, `npc_count`, `trigger_count`, `waypoint_count`, `sound_emitter_count`, `texture_count`), static `draw_items`, and live `world: WorldState` (including `ObjectRegistry`).

## Loading Pipeline (`load_module_scene`)

1. **Module, Area & spawn point:** Uploads 1×1 white and neutral grey RGBA8 fallbacks; parses `module.ifo` (`Mod_Entry_*`, `Mod_OnModLoad`, `Mod_OnClientEntr`, `Mod_OnModStart`, `Mod_OnHeartbeat`, `Mod_OnUsrDefined`) and `<module>.are` (`Tag`, `OnEnter`, `OnExit`, `OnHeartbeat`, `OnUserDefined`) and registers both as first-class objects in `ObjectRegistry`.
2. **Rooms & walkmeshes:** Parses `<module>.lyt`; uploads static room meshes from `<room>.mdl`/`.mdx`, builds optional wireframe meshes from `<room>.wok`, registers every room walkmesh in `WalkmeshWorld` (keeping area `.wok` `walkmesh_type == 1` in its pre-transformed world coordinates without re-applying `.lyt` room translation), and snaps spawn `Z` onto the walkmesh.
3. **2DA reference tables:** Loads `placeables.2da`, `genericdoors.2da`, `placeableobjsnds.2da`, `appearance.2da`, `heads.2da`, `ambientmusic.2da`, and `ambientsound.2da`.
4. **Player Character & party companions:** Registers PC and optional party companions (`Kreia`, `Atton`) in `ObjectRegistry` and spawns their animated/skinned models on the walkmesh, registering supermodel animation chains in `AnimLibrary`.
5. **Module `.git` entities & audio:**
   - `Placeable List` → `<TemplateResRef>.utp` → `placeables.2da`: registers every placeable in `ObjectRegistry` (including invisible script proxy placeables such as `KolTank` and `inv_talker` that have no renderable triangles) with `Locked`/`Useable`/`Plot`/`Min1HP` flags and `ScriptHooks`; uploads renderable placeables into `world.placeables` (`WorldPlaceable`), registers `<model>.pwk` walkmesh blockers in `WalkmeshWorld`, and preserves opaque camera colliders.
   - `Door List` → `<TemplateResRef>.utd` → `genericdoors.2da` + `placeableobjsnds.2da`: registers in `ObjectRegistry` and spawns dynamic animated `WorldDoor`s with `Locked`/`KeyRequired` flags, `<model>0.dwk` collision blockers, `ScriptHooks`, and 3D open/close/locked SFX.
   - `Creature List` → `<TemplateResRef>.utc` → `appearance.2da` + `heads.2da`: registers with `ScriptHooks`/`Conversation` and spawns animated/skinned NPCs (`WorldActor`).
   - `WaypointList` → registers `WorldWaypoint`s in `ObjectRegistry` and `world.waypoints`.
   - `TriggerList` → `<TemplateResRef>.utt` → registers with `ScriptHooks` and builds 2D/3D polygon `WorldTrigger`s.
   - `AreaProperties` → starts looping background music (`ambientmusic.2da`) and ambient sound bed (`ambientsound.2da`), retaining buffer handles for NWScript audio controls.
   - `SoundList` → `<TemplateResRef>.uts` → registers in `ObjectRegistry` and spawns 3D positional or ambient OpenAL `WorldSoundEmitter`s.

## Session & Headless Script Loaders

- `init_session_from_vfs(vfs)`: Seeds `GlobalVarStore` from `globalcat.2da` and parses active `dialog.tlk` into `TlkTable`.
- `load_headless_world_for_scripts(vfs, module_name)`: Populates a GPU-free, audio-free `WorldState` (`ObjectRegistry`, Module, Area, PC, Placeables, Doors, Creatures, Waypoints, Triggers, Sounds) for deterministic headless `klotor run-script` execution.

## Texture & Audio Caching

- `load_or_cache_texture`: Deduplicates GPU textures by lowercase name (preferring `.tga` over `.tpc`) and sets material flags (bit 0 lightmap, bit 1 punchthrough, bit 2 walkmesh wireframe, bit 3 walkable, bit 4 disable lightmaps, bit 5 additive blend, bit 6 alpha blend). Opaque RGB/DXT1 (`encoding == 2`) and `has_envmap` textures stay on the opaque depth-writing pipeline even when a mesh sets `transparency_hint > 0`.
- `load_or_cache_audio`: Resolves audio via `Vfs.read_audio_resource`, strips Miles wrapper headers via `normalize_miles_audio`, and caches decoded OpenAL buffer handles per `(stem, force_mono)`.
