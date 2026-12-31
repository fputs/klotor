# NWScript Bytecode VM, Action Dispatcher & Session State (`src/script/`)

## Overview

Implements a clean-room Aurora/Odyssey NWScript bytecode runtime parameterized by `GameProfile` (`GameProfile.Kotor2` targeting all 877 native KotOR 2 actions `0..876`, with `GameProfile.Kotor1` bounds `0..769`).

## Modules

### `src/script/session.blood` — Cross-Module `SessionState` & `GlobalVarStore`
- **`ScriptLocation`**: Odyssey `location` value (`area: u32`, `x`, `y`, `z`, `facing_deg`).
- **`GlobalVarStore`**: Case-insensitive typed maps (`bools`, `numbers`, `strings`, `locations`) seeded from KotOR 2 / TSLRCM `globalcat.2da` (`GlobalVarStore.from_globalcat`), allowing dynamic mod globals on write and recording modified keys in `mutated` for compact debug/CLI telemetry.
- **`SessionState`**: Persists `globals`, `journal` (`plot_id -> state`), KotOR 2 companion `influence` (`npc_id -> 0..100`, default `50`), `available_npcs`, `party_members`, `party_leader_npc`, monotonic `game_time_sec`, and a deterministic xorshift32 PRNG (`next_rand`) across live module transitions.

### `src/script/actions_table.blood` — `GameProfile` Action Signature Table
- Defines `ActionValKind` (`Void`, `Int`, `Float`, `Str`, `Object`, `Vector`, `Effect`, `Event`, `Location`, `Talent`, `Action`) and `ActionSignature { id, name, ret, params }`.
- Maps all `KOTOR2_ACTION_COUNT` (`877`) KotOR 2 engine actions across 6 compact lookup buckets (`lookup_action_sig`, `action_name`) so the VM stack pops and pushes exact slot counts for every engine routine without stack desynchronization.

### `src/script/vm.blood` — Stack Virtual Machine & Scheduler
- **Stack Representation:** Scalar `ScriptValue` slots (`Int`, `Float`, `Str`, `Object`, `Effect`, `Event`, `Location`, `Talent`) map 1-to-1 to NWScript's 4-byte stack slots; `vector` values occupy 3 consecutive `Float` slots `(x, y, z)` on the stack and are marshaled as `.Vector { x, y, z }` across `dispatch_action`.
- **Bytecode Semantics (`execute_ncs_program`):**
  - Supports all 47 `NCS V1.0` opcodes (`0x01`–`0x2D`), right-to-left `ACTION` argument popping, `CONSTO` resolution (`0x0` → `ctx.self_id`, `0x1` → `OBJECT_INVALID`), `SAVEBP`/`RESTOREBP` global frames, `DESTRUCT` struct slicing, recursive `JSR`/`RETN`, and `StartingConditional` (`ScriptOutcome.Cond(bool)`) vs. `void main()` (`ScriptOutcome.Void`).
  - **`STORE_STATE` Closures (`SavedClosure`):** Captures `[bp - bp_slots .. bp]` and `[sp - sp_slots .. sp]` along with closure entry offset `ins.next_offset + 6` (skipping the 6-byte `JMP` over the closure body), consumed out-of-band by `DelayCommand`, `AssignCommand`, and `ActionDoCommand`.
  - **Safety Guards:** Enforces `max_instructions` (`250_000` default) and `ExecuteScript` recursion depth (`32`).
- **`ScriptRuntime`:** Caches parsed `NcsProgram`s (`ncs_cache`), `TwoDaTable`s (`twoda_cache`), and active `TlkTable`; manages `delayed_tasks`, `pending_events` (`SignalEvent` → `OnUserDefined`), `pending_destroys` (`DestroyObject`), `pending_movies` (`PlayMovie`/`QueueMovie`), `pending_transition` (`StartNewModule`), area/shape/inventory iterators, and the 6.0-second Odyssey `OnHeartbeat` cycle (`step_runtime`).

### `src/script/actions_dispatch.blood` — Tiered KotOR 2 Action Dispatcher
- **Tier 1 (Implemented):** Math/RNG/trig (degrees) & vector ops, string & TLK lookups, `GlobalVarStore` & per-object locals (`LocalBoolean`/`LocalNumber`), KotOR 2 script parameters (`GetScriptParameter`, `GetScriptStringParameter`, `GetRunScriptVar`), object identity & spatial queries (`GetObjectByTag`, `GetWaypointByTag`, `GetNearest*`, `GetFirst/NextObjectInArea|Shape`), party roster, `CreateObject`/`DestroyObject`, lock/plot/open state, inventory item tracking, movement & animation action queues, `ExecuteScript`, `DelayCommand`/`AssignCommand`/`ActionDoCommand`, `EventUserDefined`/`SignalEvent`, `StartNewModule`, `PlayMovie`/`QueueMovie`, audio controls, journal quests, companion influence, `Get2DAString`, time queries, and debug print actions.
- **Tier 2 (Stack-Safe Stubs):** `ActionStartConversation`/`BeginConversation` log `script.dialogue_stub` and complete non-blockingly; combat, Force powers, effects, talents, GUI, and minigame actions log deduplicated `script.unimplemented` events and push typed defaults matching `ActionSignature.ret`.
