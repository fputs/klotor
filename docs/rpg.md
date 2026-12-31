# RPG Character Sheet, Items & Equipment (`src/rpg.blood`)

## Overview

Provides the KotOR 2 RPG data model bridging Character Creation, Inventory/Equipment/Container screens, 3D visual equip attachments, and NWScript stat/item actions.

## Core Types

- **`CharacterSheet`**: Stores identity (`name`, `gender`, `class_id`, `level`, `portrait`, `appearance_row`), `alignment` (`0..100`), `xp`, `hp`/`max_hp`, `fp`/`max_fp`, 6 `abilities` (`STR`..`CHA`), 8 `skills` (`Computer Use`..`Treat Injury`), `feats`, starting Jedi `powers`, and `EquipmentLoadout`.
- **`EquipmentLoadout`**: Models KotOR 2's 9 slots (`Head`, `Body`, `Hands`, `LeftArm`, `RightArm`, `Implant`, `Belt`, `RightWeapon`, `LeftWeapon`) plus direct Config 2 weapon editing (`EQUIP_SLOT_RWEAPON2`, `EQUIP_SLOT_LWEAPON2`) across **2 swappable weapon sets** (`active_weapon_set` `0` / `1`).
- **`ItemInstance`**: Runtime item resolved from `.uti` + `baseitems.2da` + `dialog.tlk` (`resolve_item_from_uti`), preserving `.uti` `PropertiesList` (`properties: Vec<ItemPropertyDef>`), resolving `TextureVar` (for `bodyvar` armors/robes) and `ModelVariation` icon resrefs, `w_*` 3D weapon model resrefs, `equipable_slots` bitmasks, and 1-to-1 7-tab `ItemCategory` (`All`, `Datapads`, `Weapons`, `Armor`, `Usable`, `Quest`, `Misc`), with structured dice-roll/stat/property summaries via `summarize_item_stats`.
- **`RpgTables`**: Caches `classes.2da`, `portraits.2da`, `skills.2da`, `feat.2da`, `spells.2da`, `baseitems.2da`, `iprp_damagecost.2da`, `iprp_damagetype.2da`, `dialoganimations.2da`, `exptable.2da`, `cls_st_jedi_{g,c,s}.2da`, `global.jrl`, and `.ltr` name tables (`humanm.ltr`, `humanf.ltr`, `humanl.ltr`).

## Rules Helpers

- KotOR 2 30-point-buy attribute costs (`attribute_buy_cost`, `attribute_step_cost`), d20 `ability_modifier`, 2DA-backed class skill checks (`is_class_skill_2da`), Level-1 skill point budgets (`starting_skill_points`), dynamic unbounded `1..N`-tier `feat.2da` `successor` progression chains (`FeatPrereqItem`, `FeatTreeNode`, `FeatTreeRow`, `build_feat_tree_for_sheet` with full prerequisite evaluation and `owned_only` filtering for Character Record vs Character Creation/Level-Up), known Force Power resolution (`list_known_powers`), auto-granted feats (`class_l1_auto_feats` reading both `*_granted == 1` and `*_pc_granted == 1`), class saving throws (`class_base_saves`), XP table thresholds (`xp_needed_for_level`), armor + Jedi Sense Defense (`compute_defense`), weapon Attack Modifier & Damage (`compute_weapon_stats`), per-screen recommended presets (`apply_recommended_abilities`, `apply_recommended_skills`, `apply_quick_preset`), and `.ltr` Markov name generation (`generate_k2_random_name`).
