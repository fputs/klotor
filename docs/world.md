# Animation, Walkmesh & World Simulation (`src/anim.blood`, `src/walkmesh.blood`, `src/world.blood`)

## Skeletal Animation & Supermodel Inheritance (`src/anim.blood`)

- **`AnimLibrary`**: Caches `MdlAnimation` banks per lowercased model name and follows each model's `supermodel` chain up to depth 8 (e.g. `pfbbl / pfhc01 → s_female03 → s_female02 → s_female01 → s_male02 → s_male01`). `find_clip(model_name, anim_name)` resolves clips across the chain without cloning animation data.
- **`AnimPlayer`**: Tracks `current_anim`, playback cursor `time`, `looping`, `speed`, and cross-fade transition state (`prev_anim`, `prev_time`, `blend_elapsed`, `blend_duration`).
- **`evaluate_model_pose`**:
  1. Initializes each `MdlNode` from bind-pose `pos`, `(w, x, y, z)` `orient`, and bind-pose `alpha` (`MDL_CTRL_ALPHA`).
  2. Samples active animation `pos_keys` (applied as additive deltas onto bind `node.pos`), `orient_keys` (shortest-arc `quat_slerp`), `scale_keys`, and `alpha_keys` (`EvaluatedPose.node_alpha`, allowing `alpha == 0` nodes such as door `trans` planes to be culled). When `is_head_attachment` is `true`, spine/root nodes above the neck (`cutscenedummy`, `rootdummy`, `pelvis_g`, `torso_g`, `torsoupr_g`) stay in bind pose so the body's `headhook` transform is never double-applied.
  3. Blends from `prev_anim` when cross-fading.
  4. Applies an optional `LipOverlay` (`shape_a`, `shape_b`, `blend`) by sampling the head/supermodel `talk` animation's keyframes and interpolating facial bones.
  5. Composes top-down model-space transforms (`EvaluatedPose.node_world`).
- **`build_skin_palette`**: Builds up to `MAX_SKIN_BONES` (`32`) column-major bone matrices per `MDL_NODE_SKIN` sub-mesh using 0-based DFS bone indices (`pose.node_world[bone] * inv(bind_world[bone]) * bind_world[skin_owner]`) so bind-pose skinning reproduces static geometry identically.
- **`EvaluatedPose.find_node_mat`**: Locates attachment hooks (such as `"headhook"`) for attaching character heads to animated bodies.

## Walkmesh Physics & Polygon Triggers (`src/walkmesh.blood`)

- **`WalkmeshWorld`**: Combines all loaded room `.wok` walkmeshes (`WalkRoom`), dynamic closed-door `.dwk` obstacles (`WalkDoorBlocker`), placeable `.pwk` obstacles (`placeable_blockers`, deactivated when a placeable is destroyed), and opaque room/placeable world-space triangles (`CameraColliderMesh`) for 3D camera ceiling/wall collision raycasts (`raycast_camera`).
- **`sample_floor(x, y, hint_z)`**: Uses each room's 44-byte AABB tree (falling back to linear scan when absent) plus 2D barycentric interpolation over walkable faces (`wok_material_is_walkable`), selecting the closest floor within step-up/drop tolerance (`+1.25m / -3.5m`).
- **`is_blocked_by_door` / `resolve_door_overlap`**: Transforms candidate positions into each active closed door's local space (inverse yaw) and tests against its `.dwk` bounds expanded by actor radius; when a door begins closing, `resolve_door_overlap` gently pushes any overlapping actor clear onto the nearest walkable side.
- **`move_constrained`**: Validates full steps against floor height, 8-direction circular shoulder-clearance probes (`0.95 × radius`, with tight-spawn escape fallback), and closed doors (allowing outward escape if an actor is ever inside a door blocker); when blocked, slides smoothly along walkable walls using angular tangent projections and axis fallbacks.
- **`point_in_polygon_2d`**: Even-odd ray-casting test used for `.git` `TriggerList` polygons.

## Interactive World State & Hybrid `ObjectRegistry` (`src/world.blood`)

- **`ObjectRegistry`**: Assigns stable 1-based `ObjectId` handles (`u32`; `OBJECT_INVALID = 0x7F000000`) to Module, Area, Creature, Door, Placeable, Trigger, Waypoint, Sound, Store, Encounter, and Item objects. Maintains a lowercase `tag_index` for O(1) `GetObjectByTag` / `GetWaypointByTag`, spatial queries (`find_nearest`, `collect_in_area`, `collect_in_sphere`), per-object `ScriptHooks`, `local_bools`, `local_nums`, `inventory`, `locked`/`plot`/`min_1_hp`/`usable` flags, and FIFO `action_queue: Vec<ObjectAction>`, while pointing into compact typed render/physics pools (`actors`, `doors`, `placeables`, `waypoints`, `triggers`, `sound_emitters`).
- **`WorldActor`**: Represents the Player Character, up to 2 party companions, and module NPCs (`Creature List`), each holding an `object_id`, `UploadedDynamicModel` body, optional `headhook`-attached head, animation players, walkmesh coordinates, and optional active `.lip` voice sync state.
- **`WorldDoor`**: Tracks `.git` `Door List` doors (`Closed`, `Opening`, `Open`, `Closing`), `locked` state, door animations (`opening1` / `closing1` / `opened1` / `closed`), `.dwk` blocker activation, and 3D open/close/locked SFX handles.
- **`WorldPlaceable`**: Promoted interactive module placeable (`.utp` + `placeables.2da`) with `object_id`, `UploadedDynamicModel`, open/close/default animation state, `usable`, and `locked` flags.
- **`WorldWaypoint`**: Module waypoint (`.git` `WaypointList` + `.utw`) indexed in `ObjectRegistry` for `GetWaypointByTag`, `JumpToLocation`, and area-transition spawn placement.
- **`WorldTrigger`**: Tracks `.git` `TriggerList` polygons (`generic`, `transition`, `trap`) and emits structured enter/exit/transition prompt events (`WorldEvent.TriggerEntered` / `TriggerExited`) carrying `object_id`, `tag`, and script resrefs.
- **`WorldSoundEmitter`**: Manages `.git` `SoundList` `.uts` looping and interval-based 3D OpenAL sound emitters, toggleable via NWScript `SoundObjectPlay`/`Stop`/`SetVolume`.
- **`WorldState.step` & `step_object_actions`**: Advances player walkmesh movement, companion trail-following AI, per-object FIFO `ObjectAction` queues (`Wait`, `MoveTo`, `JumpTo`, `OpenDoor`, `CloseDoor`, `PlayAnim`, `DoCommand`, `StartConversation`), body/head/door/placeable animations, `.lip` voice clocks, trigger enter/exit detection, and interval sound emitters.
- **`WorldState.interact_nearest`**: Resolves `F` (authentic `Locked` enforcement) and `Shift+F` (`force_unlock` override) against the nearest transition trigger/door, door, usable placeable, or NPC within `3.5m`, returning `InteractionResult`.
