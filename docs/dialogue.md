# Dialogue (`.dlg`) Conversation Engine & Cinematic Cameras (`src/dialogue.blood`)

## Overview

Evaluates and presents KotOR 2 / TSLRCM `.dlg` (`DLG V3.2`) conversation trees against live `WorldState`, `SessionState`, `ScriptRuntime`, `AudioHostSys`, and `LipSync`.

## Capabilities

- **TSL Dual Conditional Evaluator (`eval_dlg_link`):** Executes `Active` with `Param1`–`Param5` / `ParamStrA` (negated if `Not != 0`) and optional `Active2` with `Param1b`–`Param5b` / `ParamStrB` (negated if `Not2 != 0`), combining via `Logic` (`0 = AND`, `1 = OR`) and returning `cond_b` cleanly when `Active` is empty.
- **TSL Dual Action Executor:** Runs `Script` + `ActionParam1..5`/`ActionParamStrA` and `Script2` + `ActionParam1b..5b`/`ActionParamStrB` on both entry and reply transitions, and updates `SessionState.journal` when `Quest` / `QuestEntry` are set.
- **Dialogue Token Expansion (`expand_dlg_tokens`):** Substitutes `<FullName>`, `<FirstName>`, `<LastName>`, `<CUSTOM0>`–`<CUSTOM999>` (`SetCustomToken`), and KotOR `<Male/Female>` gender tokens (`<He/She>`, `<Him/Her>`, `<His/Her>`, `<Master/Mistress>`, etc.) from `SessionState.pc_sheet`.
- **Voiceover, `.lip` Facial Sync & Choreography:** Resolves `Speaker` and `Listener` tags, faces speaker and listener toward each other, plays `VO_ResRef`/`Sound` + matching `<vo>.lip` facial animation on the speaker's head, maps `AnimList` IDs via `dialoganimations.2da` (`row = animation - 10000`), and auto-advances Human `[Continue]` and Bark entries upon voice/timer completion while holding Computer terminal (`DLG_TYPE_COMPUTER`) nodes for explicit player input.
- **Cinematic Cameras & Fades (`DialogueSession.compute_camera`):**
  1. Animated `CameraModel` `.mdl` tracks (`camerahook` evaluated over `camera_anim_time` when `AnimatedCut != 0 || CameraAngle == 4`, resolving `CameraAnimation` `1200+ -> cut001w/cut002w/...` with first-animation fallback).
  2. Static `.git` `CameraList` cameras matching `CameraID` using authored `Orientation` quaternion, zenith `Pitch` (`90° = level`), and `FieldOfView`.
  3. Dynamic speaker/listener framing (`CameraAngle` close-up, over-the-shoulder, wide shot) with `WalkmeshWorld.raycast_camera` occlusion safety.
  - Smoothly interpolates `FadeType` (`3` = Fade In `1.0 -> 0.0`, `4` = Fade Out `0.0 -> 1.0`) with authored `FadeColor`.
- **Conversation Modes & Scroll State:** Supports `DLG_TYPE_HUMAN` (`0`), `DLG_TYPE_COMPUTER` (`1`), and non-blocking `DLG_TYPE_BARK` (`2`) with persistent `replies_scroll` / `message_scroll` reset per entry node, running `EndConversation` on completion and `EndConverAbort` on abort.
