---
name: kotor-visual-parity
description: >-
  Audit mounted KotOR 1/2 binary assets (.mdl/.mdx, .tpc/TXI, .gui theme
  tokens, 2DA, TLK, .are/.git/.dlg/.jrl/.uti) before implementing or debugging
  3D scenes, particle emitters, lighting, RPG panels, dialogue, or modern
  KotOR-styled UI screens, and verify authentic 3D visual fidelity plus
  unmistakable KotOR look-and-feel and responsive UX craft. Activate whenever
  implementing a new visual scene, screen, or data-driven panel, debugging
  visual or rules drift, or iterating on shaders, particles, or UI screens.
---

# KotOR Visual Fidelity & Native-Styled UI Audit Runbook

Use this procedure whenever implementing or debugging a 3D scene, particle
effect, shader, or modern KotOR-styled UI/RPG/dialogue screen in KlotOR.

- **3D scenes, lighting, particles, cameras, and RPG/dialogue rules:** Stay
  strictly faithful to mounted game assets—never guess constants or table IDs.
- **2D UI & UX:** Go all-in on KlotOR's **Native-Styled Modern UI**
  (`src/ui/{theme,layout,widgets}.blood`). Optimize for unmistakable KotOR look
  and feel, modern readability, widescreen/ultrawide responsiveness, and clean
  RPG ergonomics—**not** 1:1 `800×600` `.gui` pixel-coordinate matching.

## 1. Pre-Implementation Asset Audit (Read-Only)

Before editing rendering, UI, or rules code for a scene or screen, inspect every
mounted asset it uses:

1. **`.mdl` / `.mdx` scene graph:**
   - Dump all nodes with world transforms (full parent quaternion chain),
     including `camerahook`, opaque meshes, translucent/additive meshes,
     `selfillumcolor` (controller `100`), `MDL_NODE_LIGHT`, and
     `MDL_NODE_EMITTER`.
   - Compute exact camera vertical FOV from backdrop/framing geometry when not
     explicitly stored (e.g., `fov = 2 * atan(backdrop_half_h / dist)`).
   - Record all `MdlLight` fields (`ambientonly`, `radius`, `multiplier`,
     `color`), all `MdlEmitter` fields (`render_style`, `blend_style`, `flags`,
     `renderorder`, `xsize`/`ysize`, `birthrate`, `rand_birthrate` ctrl `240`,
     `lifeExp`, `sizeStart/Mid/End`, `alphaStart/Mid/End`, `colorStart/Mid/End`),
     and any per-animation emitter controller overrides (e.g. `charrec_light.mdl`
     `evil`/`align1..19`/`good`).
2. **`.tpc` / `.tga` textures & embedded TXI:**
   - Inspect dimensions, encoding (`DXT1`/`DXT5`/raw), `alpha_test`, TXI
     directives (`blending additive`, `blending punchthrough`, `filter 0`,
     `envmaptexture`), and decoded RGBA min/max/mean channel statistics.
   - Check whether `mean RGB ≈ mean A` on mid-alpha pixels (`8 < A < 248`),
     indicating a premultiplied-alpha atlas (e.g., `fx_smoke.tpc`).
3. **Theme & Asset Harvesting from `.gui` / `swpc_tex_gui.erf`:**
   - Inspect relevant mounted `.gui` files **only** to extract visual style
     tokens for `UiTheme`: canonical 9-slice `BORDER`/`HILIGHT` texture stems
     (`CORNER`/`EDGE`/`FILL`/`DIMENSION`), palette colors, icon slot frames
     (`uibit_brdr_16{g,w,o}{c,e}`), arrow/reticle/panel icon resrefs, and
     localized `STRREF` IDs.
   - Do **not** transcribe legacy `800×600` `EXTENT` pixel coordinates or
     reproduce 2004 modal quirks (such as blocking tutorial popups or destructive
     sequential wizards).
4. **`2DA`, `dialog.tlk` & GFF data tables:**
   - Before implementing any screen, dialogue, map, or RPG widget, inspect its
     backing mounted tables (`classes.2da`, `skills.2da`, `feat.2da`,
     `spells.2da`, `baseitems.2da` including `bodyvar`/`numdice`/`dietoroll`/
     `baseac`/`dexbonus`, `cls_st_*.2da`, `exptable.2da`, `portraits.2da`,
     `movies.2da`, `dialoganimations.2da`, `dialog.tlk`, `.are` `Name`/
     `Unescapable`/`DisableTransit`/`NorthAxis`, `.git` `CameraList`
     `Orientation`+`Pitch`+`FOV` & `WaypointList` `HasMapNote`/`MapNote`, `.dlg`
     `FadeType`/`FadeColor`/`CameraAnimation`, `.jrl`, and `.uti` `TextureVar`/
     `StackSize`).
   - Never hardcode row IDs, save bonuses, XP curves, icon suffixes, or English
     game strings when mounted tables or `dialog.tlk` entries exist (concise
     labels for purely modern UX additions such as search hints or delta badges
     are fine).
5. **Retail binary cross-check (when 3D assets or rules are ambiguous):**
   - When a 3D camera FOV, blend rule, or gameplay/d20 binding is ambiguous,
     cross-check read-only against the mounted retail `KOTOR2` binary with REA
     rather than guessing.

## 2. Verified Odyssey 3D & Modern UI Invariants

Preserve these verified KotOR / Odyssey invariants when editing renderers or UI:

### 3D Rendering & Particles (Strict Asset Fidelity)
- **3D pass ordering:** Draw **Pass 1: opaque meshes** → **Pass 2: lit
  translucent/additive surfaces** (e.g., `floor_01` / `InnerMenu`) → **Pass 3:
  depth-tested, globally `(render_order asc, clip_w desc)`-sorted particle
  emitters**.
- **Lightmaps, `self_illum`, and normals:**
  - Modulate lightmapped geometry raw (`diff.rgb * lm`) with zero artificial
    lift constants.
  - Apply opaque `self_illum` (`controller 100`, `flags & 128u`) only when
    `!use_lm && !is_transparent` so full-emissive backdrops stay bright without
    blowing out lightmapped or additive translucent geometry.
  - Guard zero-length normals in vertex/skinning shaders before `normalize(...)`
    to prevent `NaN` artifacts.
  - Keep hemisphere/key light directions illuminating front-facing un-lightmapped
    characters (`-Y` toward Main Menu `camerahook` and `+X` toward
    `cgbody_light`/`charrec_light` `camerahook`).
- **Emitters & alignment-animated rigs:**
  - `MdlEmitter` nodes with `flags = 0x0` are unlit and use their
    `colorStart/Mid/End` curves directly—never darken or tint them with scene
    `MdlLight` rigs.
  - `xsize` / `ysize` are in centimeters (`* 0.01` meters); `sizeStart/Mid/End`
    are full quad diameters (`half = sz * 0.5`).
  - Support `Normal`, `Billboard_to_World_Z`, and `Billboard_to_Local_Z`,
    `rand_birthrate` (`ctrl 240`), linear midpoint fallback on 2-point curves,
    and automatic un-premultiplication of premultiplied-alpha smoke atlases
    (`mean RGB ≈ mean A`).
  - Prewarm ambient looping emitters to at least their max `lifeExp` and apply
    per-animation emitter controller overrides (`birthrate`/`alpha_mid`/`color_*`)
    on alignment rigs like `charrec_light.mdl` (rendered as a background aura
    pass flushed with `GpuHostSys.flush_ui()` before drawing the character).
- **Additive `InnerMenu`-style meshes:** `SRC_ALPHA, ONE` already applies
  texture alpha (`A=107/255` on `InnerMenu`); do not stack artificial brightness
  or ambient bias constants on top of `MdlLight` vertex lighting.
- **Embedded 3D viewports:** Flush background 2D UI quads via
  `GpuHostSys.flush_ui()`, set the exact sub-viewport (`aspect = rect.w / rect.h`)
  using the rig's exact `camerahook` matrix (`view_from_camerahook`) for
  distortion-free projection and scissor clipping, then draw foreground
  selection borders, bevels, and overlays in the post-3D UI pass.

### Native-Styled Modern UI (Look & Feel Fidelity)
- **Theme-driven chrome only:** Every panel, card, button, tab, slot, progress
  bar, scrollbar, tooltip, and modal must render through `UiTheme` 9-slice
  borders and semantic palette tokens extracted from the mounted VFS (teal/gold
  for KotOR 2, blue/gold for KotOR 1, honoring `override/` texture mods). Never
  ship raw unthemed programmer boxes.
- **Responsive across aspect ratios:** Every screen must lay out cleanly at
  `1280×720` (16:9), `1920×1080` (16:9), and `2560×1080` (21:9 ultrawide)—using
  safe modal max-widths so panels never over-stretch on ultrawide while 3D
  backdrops fill edge-to-edge, and pinning HUD quadrants to screen edges.
- **Crisp typography & zero overflow:** Use semantic `UiTextStyle` tiers
  (`Heading`/`Title`/`Body`/`Label`/`Small`/`StatNum`) with proper wrapping,
  scissor clipping, and auto-hidden scrollbars when content fits.
- **Authentic tactile feel:** Honor TXI `blending additive` on reticles/slots,
  play `gui_scroll` once on hover-enter and `gui_actuse`/`gui_denied` on
  clicks, and support smooth mouse + keyboard navigation everywhere.

## 3. Visual Craft & Look-and-Feel Verification

When verifying a modified 3D scene or UI screen:

1. **Render target + sibling screens:** Render deterministic headless PNGs for
   the target screen **and** any sibling screen sharing the modified renderer
   (e.g., `--screen menu`, `--screen chargen`, and `101per` HUD/panels whenever
   editing shaders, `widgets.blood`, or `renderer.blood`).
2. **3D scenes — quantitative asset checks:** Verify camera framing, lighting
   balance, and particle visibility against mounted `.mdl` geometry and
   reference behavior (no washed-out additive floors, no invisible emitters, no
   clipped characters).
3. **2D UI — Look-and-Feel & Craft Checklist (not 800×600 pixel diffs):**
   Inspect rendered PNGs at high resolution at both **16:9 (`1280×720`)** and
   **21:9 (`2560×1080`)** and confirm:
   - Unmistakable KotOR aesthetic (native 9-slice frames, teal/gold or blue/gold
     hierarchy, glowing active/hover highlights, live 3D backdrops).
   - Crisp, legible typography with comfortable padding and clear hierarchy.
   - Zero overlapping labels, clipped buttons, truncated titles, or broken
     scrollbars.
   - Clean, uncluttered UX where key RPG feedback (derived stats, modifiers,
     equipment deltas, quest notes, dialogue choices) is immediately clear.
4. Remove temporary comparison files from `/tmp` after verification.
