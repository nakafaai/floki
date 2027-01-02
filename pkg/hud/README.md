# GPU-ready 2D and diegetic HUD engine

`floki_hud` is a Layer 4 zero-capability (`caps: []`) Pure Blood library for deterministic 2D layout, sorted GPU draw lists, MSDF vector text shaping, accessibility color filters, and horror/general game diegetic widgets.

## Flex and anchor layout solver

[layout.blood](layout.blood) solves `LayoutNode` hierarchies inside a DPI-scaled `ViewportSpec` with safe-area insets:

- Supports `Anchor` placement (`TopLeft` through `BottomRight` and `Stretch`), `Row`/`Column` flexbox distribution (`Fixed`, `Percent`, `Grow` weights), `JustifyContent`, `AlignItems`, min/max constraints, padding, gaps, and inherited scissor rectangle intersections.

## Clip-rect-aware GPU draw list

[draw_list.blood](draw_list.blood) builds `HudDrawList` streams emitting `HudQuad`, `HudTextGlyph`, `HudLine`, and minimal `PushScissor`/`PopScissor` transitions:

- Stable-sorts primitives by `(z_layer, submission_order)` and culls geometry outside active scissor or viewport bounds.
- Projects 3D world anchors to pixel coordinates through `project_world_to_hud` (`floki_math.project_point`).
- Hashes finalized command streams with BLAKE3 (`commands_blake3_hex`) for deterministic regression verification.

## MSDF vector text shaping and accessibility LUTs

[msdf_a11y.blood](msdf_a11y.blood) implements:

- `MsdfAtlas` descriptors (including a built-in proportional `basic_latin` atlas with kerning pairs), Chlumsky `msdf_screen_px_range` scaling, exact `msdf_median`/`msdf_coverage` evaluation, and greedy word-wrapping `shape_text` with Unicode UAX #9 visual-run ordering (preserving Latin/digit runs and combining-mark clusters) and unified visual-run kerning measurement across wrapping, long-word splitting, and glyph emission.
- Linear-RGB 3x3 color-vision deficiency simulation and daltonization matrices (`Protanopia`, `Deuteranopia`, `Tritanopia`) built on `floki_math.Mat3` that preserve neutral grayscale while expanding perceptual contrast, plus high-contrast subtitle palettes and text scaling.

## Diegetic horror and general game widgets

The `widgets/` modules ([settings_menu.blood](widgets/settings_menu.blood), [subtitles.blood](widgets/subtitles.blood), [smartphone.blood](widgets/smartphone.blood), and [cctv.blood](widgets/cctv.blood)) render five complete widgets into `HudDrawList`:

- `SettingsMenu`: multi-page Pause and Settings tree with live `KeyBindingMap` conflict detection and atomic swap.
- `SubtitleQueue`: timed subtitle stack with speaker tags, LTR/RTL alignment, and WCAG high-contrast backing. [Subtitle checkpoints](widgets/subtitles.blood) preserve the next entry ID across expiry. `SubtitleQueue.restore` checks capacity, increasing IDs and remaining durations before accepting entries.
- `InteractionPrompt`: world-projected `[E]`, `[F]`, and `[Hold E]` prompts with hold-progress gauges.
- `SmartphoneSmsUi`: diegetic phone frame, status bar, unread badge, clipped scrollable incoming/outgoing bubbles, timestamps, and animated 3-dot typing indicator.
- `CctvMonitorOverlay`: camera feed label, deterministic 1 Hz REC blink indicator, SMPTE `HH:MM:SS:FF` timecode, scanline/static parameters, reticle brackets, and clipped terminal log output.

## Interactive UI layout, SDF rendering, and standard game menus

The `ui/` modules ([responsive.blood](ui/responsive.blood), [flexbox.blood](ui/flexbox.blood), [flexbox_solver.blood](ui/flexbox_solver.blood), [primitives.blood](ui/primitives.blood), [render.blood](ui/render.blood), [hud_bridge.blood](ui/hud_bridge.blood), [input.blood](ui/input.blood), [context.blood](ui/context.blood), [widgets.blood](ui/widgets.blood), [menus.blood](ui/menus.blood), [shell_screens.blood](ui/shell_screens.blood), [play_screens.blood](ui/play_screens.blood), and [benchmarks_tests.blood](ui/benchmarks_tests.blood)) extend `floki_hud` (`caps: []`) with a frame-reusable interactive UI engine:

- `UiLayoutArena`: four-pass Clay-style arena flexbox solver supporting `Fixed`, `Grow`, `Fit`, and `Percent` sizing, min/max water-filling, wrapped text height reflow, floating overlays, clamped scroll containers, responsive DPI/aspect presets (`16:9`, `21:9`, `16:10`, mobile portrait/landscape), and zero steady-state heap allocations after warm-up.
- `UiDrawBatch` and `UiDrawCmd`: analytical SDF rounded rectangles (`SdfRoundedRect` with per-corner radii, borders, linear gradients, and drop shadows), `NineSlice` panels, `SpriteQuad`, linear and radial `ProgressGauge`, and MSDF/MTSDF text spans reusing `MsdfAtlas` and `shape_text`, with direct conversion into `HudDrawList` (`emit_to_hud_draw_list`) and deterministic BLAKE3 digests (`ui_commands_blake3_hex`).
- `UiInputState`, `UiContext`, `hit_test`, and `navigate_focus`: unified pointer, wheel, UTF-8 text, keyboard, and gamepad input with automatic `InputDeviceKind` glyph prompts, z-layer/scissor clip hit occlusion, 2D spatial focus navigation, and interactive `ui_button`, `ui_toggle`, `ui_slider`, `ui_stepper`, `ui_scroll_area`, and `ui_text_input` widgets.
- `StandardGameMenus`: reusable Title, Pause (`Esc`), tabbed Settings (Display, Audio, and Controls bridging `KeyBindingMap`), Loading, Dialogue, Inventory/Shop, Victory, Game Over, and Credits screens emitting typed `MenuAction` events.

## Verification

Run `blood --frozen --read-only-store test pkg/hud --release --engine native` after syncing the workspace with `blood --frozen check`.

## Pixel-backed MSDF and MTSDF runtime font atlas

[font_atlas.blood](font_atlas.blood) (verified by [font_atlas_tests.blood](font_atlas_tests.blood)) backs `MsdfAtlas` shaping metrics with real packed distance-field pixels (`FontAtlas` and `AtlasPixelFormat` = `MsdfRgb8 | MtsdfRgba8`):

- **Zero-allocation bilinear sampling:** `FontAtlas.sample_msdf`, `FontAtlas.sample_coverage`, and `FontAtlas.sample_outline_coverage` evaluate anti-aliased fill and isotropic outline/shadow/glow coverage directly from packed texels with zero heap allocations (enforced via `@budget(max_heap_allocs: 0)` in tests; `~13.3 ns/sample` for `sample_msdf` and `~25.3 ns/sample` for `sample_coverage` in `-O3` native on Apple M3 Pro).
- **Canonical `.ffont` loader:** `FontAtlas.decode_ffont` decodes the exact little-endian `FFNT` binary wire layout emitted by `floki_assets.encode_ffont` (verified byte-for-byte with a pinned BLAKE3 wire vector) with strict bounds, finite-float, Unicode scalar, and UV range checks.
- **Built-in vector-stroked Latin atlas:** `FontAtlas.basic_latin` rasterizes real analytical vector-stroked MTSDF `RGBA8` pixels for printable ASCII (`32..=126`) into a `512x512` atlas (`~8.56 ms` build in `-O3` native on Apple M3 Pro) while preserving exact `MsdfAtlas.basic_latin` metrics and kerning compatibility.
