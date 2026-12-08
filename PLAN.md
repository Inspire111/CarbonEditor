# Carbon Editor — Implementation Plan

Nov 26, 2026 · Martin Hagnery

> Converted from `Carbon Editor - Implementation Plan.pdf`. The layout wireframe and palette swatches in the PDF are images and are not reproduced here; everything else is.

## Overview

Carbon Editor is a Windows-only Geode mod that replaces Geometry Dash's mobile-first level editor UI with a mode-less, keyboard-and-mouse editor inspired by desktop creative tools such as DaVinci Resolve and Blender.

**Targets:** Geode v6.0.0, Geometry Dash 2.2091, Windows only. Other platforms are declared unsupported in `mod.json`.

**Principle:** hide vanilla UI, never delete it. GD keeps pointers to its own buttons, so Carbon draws on top and calls the same underlying functions.

**MVP scope:** new mouse behavior, stripped UI, item drawer with search, right-click menu, right-side settings panel. Selection tools, view tools and object moving with sliders come after the MVP.

**Release:** Carbon is a personal mod, built and installed from source. It is not submitted to the Geode Index, which rejects mods whose code is mostly AI-written.

**How to use this doc with Claude Code:** it is referenced from `CLAUDE.md`. Build one phase at a time and do not start the next phase until the current one passes its acceptance checks. Before using any GD function or member, confirm its signature in the `geode-sdk/bindings` files for 2.2091; this plan names functions, but the bindings are the authority.

## Spec and resolved decisions

The editor has no modes: whether a drawer item is armed decides what the left mouse button does. Rows marked *assumed* fill gaps in the design doc and can be changed.

| Input | Nothing armed | Item armed in drawer |
|---|---|---|
| MMB drag | Pan the canvas | Pan the canvas |
| Mouse wheel | Vanilla scroll and zoom (unchanged) | Same |
| MB1 click on object | Select it, replacing the selection | Place the armed object at the grid cell (*assumed:* placing wins over selecting) |
| MB1 click on empty space | Deselect all | Place the armed object |
| Shift + MB1 click | Toggle that object in or out of the selection | Place (Shift has no extra meaning while armed) |
| MB1 drag from empty space | Lasso select | Paint-place: one object per grid cell crossed |
| Shift + MB1 drag from empty space | Lasso that adds to the selection | Same as MB1 drag |
| MB1 drag starting on an object | Select that object only, no lasso, no move | Paint-place |
| MB1 click on the only selected object | Select the object behind it in the stack, wrapping back to the top (as vanilla does), however fast the clicks come | Place, as any click does |
| MB1 double-click on an object with nothing stacked under it | Open its own settings: Edit Object for triggers, Edit Special for objects that have it, Edit Object for the rest (the color popup) | Open the settings of the object under it; the first click's placement is taken back |
| Right click on object | Context menu; the object is selected first if it was not | Same |
| Right click on empty space | Menu with only Paste, pasting at the cursor | Same |
| Space | Open the drawer and focus its search | Close the drawer (Space never types into search) |
| Deselect shortcut | Deselect all | Deselect all and disarm the item |
| Esc | Close the drawer or menu that is open | Disarm the item |

**Context menu order:** Go To Layer, Deselect · Copy, Paste, Duplicate · Copy Values, Paste State, Paste Color (Go To Layer moved first on 27 Nov 2026). Paste lands at the cursor position where the menu was opened. On empty space the menu holds only Paste.

**UI that stays:** music playback, playtest (with its stop and pause states), link controls (link, unlink, enable link), layer controls (prev, next, layer label, lock), plus the settings and pause buttons shown in the mockup.

**UI added:** a Save and Play button that saves and opens the real level (not a playtest), the item drawer, and the right-side settings panel. Selection tools and view tools are reserved slots, not built in the MVP.

**Decisions taken in this plan:**

- **Shortcuts:** delete, undo, redo, rotate, flip and keyboard nudge stay as GD 2.2091's own editor actions, which players already rebind in GD's keybind menu. Carbon adds only its own actions (drawer toggle, Save and Play) as Geode keybind settings.
- **Keyboard nudge stays on.** The doc says objects cannot be moved in the MVP; that is read as "no new move UI", not "disable vanilla nudge". There is no setting to turn it off.
- **Space is taken from vanilla.** In 2.2091, Space is the `Spacebar` action that acts as a swipe modifier; Carbon consumes it for the drawer.
- **Escape hatch:** a setting "Use Carbon Editor" (default on), read when the editor opens. When off, every Carbon hook just calls the original and the vanilla editor runs untouched.
- **Layout from the mockup:** a left icon rail, layer controls at the top right of the canvas, a full-height right panel, and a drawer that spans the full width under the canvas. Colors and type follow the palette section below.

## Dependencies and ecosystem

Carbon needs three mods as hard dependencies (Node IDs, Editor Touch API, Alpha's UI Pack); everything else is either a reference to learn from or a mod to declare incompatible. Versions are the latest on the Geode index for GD 2.2091 as of this doc.

| Mod or library | Version | What Carbon uses it for | How |
|---|---|---|---|
| Geode SDK | 6.0.0 | Hooks, `MouseInputEvent` (left, right, middle), `MouseMoveEvent`, `ScrollWheelEvent`, `KeyboardInputEvent`, `keybind` settings, `geode::Label`, the rewritten `TextInput`, `ScrollLayer`, `NineSlice`, `Toggler`, `WindowResizeEvent` | Required |
| Node IDs | 1.24.0-beta.1 | Stable IDs for every vanilla editor node Carbon hides or keeps (`playtest-menu`, `link-menu`, `layer-menu`, `editor-buttons-menu`, and so on) | Required dependency |
| Editor Touch API | 1.0.0-beta.4 | Vanilla editor touch logic split into about 30 events (`GetSelectableObject`, `MoveCamera`, `SelectSwipeRectangle`, `BeginFreeMove`…) plus a `TouchBegin` event that reports which mouse button was pressed | Required dependency; the base of Phase 1 |
| Alpha's UI Pack | 1.5.0-beta.2 | `TouchDelegate` with right, middle and hover events; `AdvancedScrollLayer` with inertia; `AdvancedScrollBar` | Required (Editor Touch API needs it); used for drawer and panel scrolling and tooltips |
| Editor Tab API | 3.0.0-beta.5 | `getAllTabs()` to show other mods' build tabs as drawer sections | Optional dependency since Phase 7 (`"required": false`, `core/ModTabs`); not the base of the UI |
| GDObjectNames | data version 4 | `objects.csv`: 3,986 object ID → name rows, the same data Tinker's search uses | Download at runtime and cache; do not bundle (no license file) unless Alphalaneous agrees |
| Tinker | 1.2.0-beta.9 | Reference for object search, context menus, Alt-to-cycle picker, place preview, input handling | Read only, GPL-3; declare incompatible |
| Silly API | 3.0.0 | Per-trigger metadata (which inputs each trigger has: group, color, item…) | Optional reference for the panel, GPL-3 |
| DevTools | 1.15.0 | Inspect the editor node tree while building | Development only |
| Lasso Select | 1.1.0 | Reference for drawing and resolving a lasso | Read only; declare incompatible (same input) |
| Smooth Editor Panning | 1.0.3 | Reference for velocity panning | Read only |
| Editor Hotbar | 1.1.6 | Reference for a favorites strip | Read only; test for conflicts |
| RobTop's Editor Guide | April 2025, 200 pages | The official description of every trigger's properties | Source of truth when designing each panel section; predates 2.209, so check new fields in game |

**Not needed:** Custom Keybinds only supports GD 2.2081, and 2.2091 already has its own rebindable keybind manager (`GJKeybindManager`). BetterEdit is not on the index for 2.2091 yet; add it to incompatibilities when it returns.

**Licensing:** Tinker and Silly API are GPL-3. Carbon is licensed GPL-3 (see Open questions), so their code may be reused as long as the original copyright notices stay in the copied files. Editor Touch API, Alpha's UI Pack and GDObjectNames have no license file, so depend on them as mods and never vendor their code or data.

**Fallback if Editor Touch API breaks:** hook `EditorUI::ccTouchBegan/Moved/Ended/Cancelled` directly and read the mouse button from Geode's `MouseInputEvent`. Keep all input logic behind one `InputRouter` class (see Architecture) so this swap touches one file.

## Architecture

Carbon keeps GD's own editor logic running underneath and replaces only what the player sees and how input is routed. Three rules hold the codebase together:

1. **One bridge to vanilla.** Only `EditorBridge` calls `EditorUI` or `LevelEditorLayer` functions. When a signature changes in a GD update, one file changes.
2. **One input router.** Every mouse and keyboard event goes through `InputRouter`, which decides the gesture. UI widgets never read raw input.
3. **Hidden modes, not removed modes.** Vanilla stays in Edit mode (`m_selectedMode == 3`) while nothing is armed, and switches to Build mode (`2`) with `m_selectedObjectIndex` set to the armed object while something is armed. Vanilla placement, snapping, smart blocks and undo keep working. Phase 0 confirmed all four mode numbers: Delete = 1, Build = 2, Edit = 3, View = 4.

Input flow: `InputRouter` decides, `EditorBridge` talks to vanilla. Middle-click pans in every state, and a right click opens the context menu, which counts as Carbon UI.

### Project layout

```
carbon-editor/
  mod.json                 // id, gd: { win: "2.2091" }, geode: "6.0.0", dependencies, incompatibilities, settings
  CMakeLists.txt
  about.md  changelog.md  logo.png
  resources/               // icon PNGs, UI font (TTF, converted by Geode)
  src/
    main.cpp               // $on_mod(Loaded): keybind listeners, object-name download
    core/
      CarbonEditor.*       // per-editor root object, created in EditorUI::init, owns everything below
      EditorBridge.*       // the only caller of vanilla editor functions
      Settings.hpp         // typed getters for mod settings
      Theme.hpp            // palette, sizes, font names as constexpr
    input/
      InputRouter.*        // Editor Touch API events + Geode mouse/keyboard events -> gestures
      Gesture.hpp          // None, PendingClick, Lasso, ObjectDrag, TouchControls, PaintPlace
      HitTest.*            // isOverCarbonUI(point), objectsAt(point)
      Shortcuts.*          // Carbon keybind settings + EditorUI::handleAction filter
    ui/
      Shell.*              // hides vanilla nodes, lays out rail/drawer/panel, owns the canvas rect
      LeftRail.*  LayerBar.*  ContextMenu.*  LassoOverlay.*
      drawer/              // Drawer, DrawerSection, ObjectGrid, SearchField
      panel/               // Panel, PanelSection, PropertyBridge, sections/*
      widgets/             // IconButton, NumberField, Checkbox, Collapsible, Tooltip
    data/
      ObjectCatalog.*      // object IDs per category, read from vanilla create bars
      ObjectNames.*        // GDObjectNames download + cache + lookup
      SearchIndex.*        // name and ID search over the catalog, built per editor session
      Favorites.*          // favorite object IDs in saved values
```

### State

`CarbonEditor` holds a small state struct; every UI node reads from it and nothing else stores the same fact twice.

- `armedObjectID` (0 = nothing armed)
- `drawerOpen`, `searchQuery`, `collapsedSections`
- `gesture` and its start point in screen space
- `canvasRect`: the screen area not covered by rail, panel or drawer, recomputed on resize (`WindowResizeEvent`) and on drawer open or close

### Input pipeline

- Mouse arrives through Editor Touch API's `TouchBegin` / `TouchMoved` / `TouchEnded` with the button attached. `InputRouter` first asks `HitTest::isOverCarbonUI`; if the point is on Carbon UI it propagates so the widget handles it.
- **Middle** starts `Pan` and swallows the touch. Each move shifts `m_editorLayer->m_objectLayer` by the screen delta, then calls `constrainGameLayerPosition()` and `updateSlider()`.
- **Right** hit-tests objects, selects the top one if it is not already selected, and opens `ContextMenu` at the cursor; over empty space it opens the Paste-only menu.
- **Left** enters `PendingClick`. Moving more than 4 screen points turns it into `PaintPlace` (armed), `Lasso` (started on empty space) or a no-op drag (started on an object). Releasing without moving applies the click rules from the spec table.
- Vanilla touch behavior Carbon must cancel is cancelled through Editor Touch API events: `MoveCamera` (MB1 panning), `SelectSwipeRectangle` and `HandleSwipeSelection` (replaced by Carbon's lasso), `BeginFreeMove` (no dragging objects in the MVP). Carbon picks and cycles stacked objects itself (Phase 1 notes), so `GetSelectableObject` is not used.
- **Keyboard:** Carbon's keys are Geode keybind settings (Space opens the drawer); their handlers stop a key when Carbon acts on it, so vanilla never sees it. A hook on `EditorUI::handleAction` drops the vanilla actions that conflict with a mode-less editor: `Spacebar` (20069), `CreateMode`/`EditMode`/`DeleteMode`/`ViewMode` (20027–20030), `Swipe` (20051) and `FreeMove` (20050), plus `GroupUp`/`GroupDown` (20063/20064), which Carbon's layer keybinds replace. `DeselectAll` (20006) passes through and also disarms the drawer item. `EditorPause` (20067) is taken while Carbon has something to close. (Phase 5 built the keybind settings, the layer filter and `DeselectAll`; Phase 7 the rest of the filter.)
- **Text fields:** while the drawer search has focus, Carbon keybinds stay silent because Geode keybind settings default to `allow-in-text-inputs: false`. Toggle drawer and Close or disarm allow text inputs, so they still work there; Enter and the arrows are read by the drawer itself.

## Visual design

Carbon uses near-black neutral grays with one warm orange accent, the way DaVinci Resolve does: chrome stays quiet so the level is the brightest thing on screen, and orange only marks what is active. These values are a starting point; they all live in `Theme.hpp`, so changing one is a one-line edit.

The armed object is the only element drawn in the orange accent until something else becomes active.

### Palette

| Token | Hex | Used for |
|---|---|---|
| `bgApp` | `#121212` | Behind panels where no level shows |
| `bgPanel` | `#1C1C1C` | Rail, right panel, drawer body |
| `bgSection` | `#232323` | Section headers, context menu |
| `bgField` | `#161616` | Number and text fields, search box |
| `bgHover` | `#2C2C2C` | Hovered rows and buttons |
| `bgPressed` | `#343434` | Pressed buttons, open section header |
| `border` | `#2F2F2F` | 1-point dividers between areas |
| `textPrimary` | `#D4D4D4` | Labels and values |
| `textSecondary` | `#8A8A8A` | Units, hints, placeholder text |
| `textDisabled` | `#5A5A5A` | Disabled controls |
| `accent` | `#E8823A` | Armed item, focused field, active toggle, lasso stroke |
| `accentSoft` | `#E8823A` at 18% opacity | Armed item fill, lasso fill, selected row |
| `danger` | `#D2554C` | Delete confirmations, errors |
| `success` | `#5DB872` | Playtest running indicator |

### Type and sizes

GD lays out UI in points: about 569 × 320 at 16:9, so one point is about 3.4 pixels on a 1080p screen. Sizes below are in points.

| Element | Size |
|---|---|
| UI font | Inter (SIL Open Font License), added under `resources.fonts` and converted by Geode at size 64, drawn with `geode::Label` |
| Body text | 4.5 pt (about 15 px at 1080p) |
| Small text | 3.8 pt (about 13 px) |
| Section title | 5 pt, semibold |
| Left rail | 26 pt wide, 18 pt square buttons, 4 pt gaps |
| Right panel | 100 pt wide (about 18% of the screen), full height, scrolls (130 pt until 27 Nov 2026) |
| Drawer | Full width between the rail and the panel, 87 pt tall when open (one row less than the first 110 pt), slides in over 0.12 s |
| Object cell in the drawer | 20 pt square, 3 pt gap |
| Row height in panel and menus | 11 pt |
| Corner radius | 1.5 pt on fields and buttons, 0 on panels |

**Icons:** flat white line icons on a transparent background, tinted with `textPrimary` and `accent` at runtime, so one sprite serves every state. Draw them at 64 × 64 px.

**Selection on the canvas:** vanilla's green tint stays in the MVP. An `accent` tint (through `GameObject::selectObject(ccColor3B)`) is listed under After the MVP.

**Check early:** small bitmap text in cocos can look soft. Phase 2 must show the font at 3.8 pt and 4.5 pt on a 1080p and a 1440p screen before the size table is final. *Checked in Phase 0: the sizes hold at 1080p and 1440p (see Spike results).*

## Implementation phases

The MVP is Phases 0 to 7, built in order; each phase ends with checks run in game before the next starts. Phase 0 settles four unknowns that would otherwise cause rework later.

### Phase 0 — Toolchain and spikes

**Status: done (26 Nov 2026).** See [Spike results](#spike-results).

1. Install the toolchain from the Geode docs: CMake 3.29+, LLVM and Ninja (clang is recommended over MSVC), Visual Studio 2022 Build Tools for the Windows SDK, and the Geode CLI (`winget install GeodeSDK.GeodeCLI`; CLI 4.0.0 or newer is required by Geode v6). Then run `geode config setup` (points the CLI at your GD install), `geode sdk install`, `geode sdk install-binaries` and `geode sdk update`, and check the SDK reports 6.0.0.
2. Run `geode new`, set the id to `<your-name>.carbon-editor`, name "Carbon Editor", `"gd": { "win": "2.2091" }`, `"geode": "6.0.0"`. Add dependencies: `geode.node-ids` 1.24.0-beta.1, `alphalaneous.editor-touch-api` 1.0.0-beta.4, `alphalaneous.alphas-ui-pack` 1.5.0-beta.2. Add incompatibilities: `alphalaneous.tinker`, `undefined0.lasso-select`. Add a GPL-3.0 `LICENSE` file.
3. Install DevTools in game for inspecting nodes.
4. Run four throwaway spikes and write each result into this file (see [Spike results](#spike-results)):
   - **Input:** log every `alpha::editor_touch::TouchBegin` with its button. Confirm middle and right clicks arrive in the editor.
   - **Hidden modes:** with vanilla mode buttons hidden, set Build mode with an object armed through `toggleMode` or `m_selectedMode` plus `m_selectedObjectIndex`, and confirm a click places the object. Confirm the numbers for Delete and View.
   - **Save and Play:** create `EditorPauseLayer::create(m_editorLayer)`, add it to the scene invisibly, call `onSaveAndPlay(nullptr)`. If that fails, save through the pause layer and replace the scene with a `PlayLayer` for the level.
   - **Font:** draw `geode::Label` with Inter at 3.8 and 4.5 points on 1080p and 1440p and judge sharpness.

**Done when:** the empty mod loads on 2.2091 Windows and all four spike results are recorded.

### Phase 1 — Escape hatch, bridge and mouse input

1. Add the `enabled` setting, read once when the editor opens. Carbon exists for an editor only if the setting was on when it opened, so every hook starts by checking for that editor's `CarbonEditor` and, without one, just calls the original. No hook toggling is needed.
2. Create `CarbonEditor` in a hook on `EditorUI::init`, after the original returns, and store it in the hook's `Fields`.
3. Write `EditorBridge` with: `objectsAt(point)`, `pickTop(objects)` via `getCycledObject`, `select(obj)`, `toggle(obj)`, `selectMany(objects, additive)` via `selectObjects`, `deselectAll()`, `objectsInRect(rect)` via `LevelEditorLayer::objectsInRect(rect, false)`, `pan(delta)`. Skip objects on locked layers (`isLayerLocked`) and objects `canSelectObject` rejects.
4. Write `InputRouter` on Editor Touch API events: MMB pan, MB1 click select, Shift toggle, click again to cycle through a stack, marquee lasso on drag from empty space (a rectangle, like vanilla's swipe box), Shift lasso adds. Draw the marquee with `LassoOverlay` in `accent` and `accentSoft`.
5. Cancel the vanilla behaviors listed in Architecture: MB1 pan, swipe selection, free move.
6. Put the editor in Edit mode when it opens. Vanilla switches to its last-used mode just after `EditorUI::init` returns (Phase 0 findings), so do this after that, not inside `init`.
7. Leave input alone during playtest (`m_editorLayer->m_playbackMode != PlaybackMode::Not`), so the player's clicks still jump.

**Done when:**

- MMB drag pans smoothly in every direction and stops at the level's left edge like vanilla.
- MB1 never pans the camera.
- Click selects one object; click on empty space deselects; Shift-click adds and removes.
- Dragging from empty space draws the marquee and selects what it covers; Shift adds to the existing selection.
- Dragging from an object selects only that object and moves nothing.
- Clicking the selected object again steps through stacked objects.
- Undo, redo, delete, rotate, flip and keyboard nudge still work through GD's own keybinds.
- With `enabled` off, the vanilla editor behaves exactly as without the mod.

**Status: done (26 Nov 2026).** Every check above passed in game, and the Geode log showed no Carbon warnings. After testing, Tab + click was replaced by clicking the selected object again (see below), which also passed in game.

**Implementation notes (26 Nov 2026):**

- Carbon takes MB1 only in Edit mode. In vanilla's Build, Delete and View tabs (still visible until Phase 2), vanilla keeps MB1, but its camera drag is cancelled. A drag that would have panned does nothing on release, instead of placing or deleting an object at its start.
- A click on a visible vanilla rotate, scale or transform control goes to vanilla, so those controls keep working.
- A plain click picks the object drawn on top: highest z layer, then z order, then the newest object. This replaces `getCycledObject`, which picks the least recently picked object and so cycles on every click.
- Cycling works as in vanilla but without a modifier key: clicking the only selected object again selects the object behind it in the same top-first stack, and wraps back to the top. With several objects selected, a click selects the top object. This replaces the planned Tab + click and its `cycle-modifier` keybind.
- Dragging from an object moves nothing. If the drag starts on a selected object the selection is kept, so a later move tool can drag it; otherwise the drag selects as a click would.
- Every selection change records vanilla's selection undo step (`createUndoSelectObject`) and plays vanilla's selection sounds (121 for clicks, 122 for the marquee), as vanilla's own selection does.
- Carbon's Editor Touch API listeners use priority -1000, so they run before the API's own listeners (priority 0), which hand left clicks to vanilla.
- Panning calls `constrainGameLayerPosition(-100, -100)`, the margins vanilla's own camera drag uses.
- Phase 1 has one hook, `EditorUI::init`, which adds nothing when `enabled` is off. Hooks added in later phases call the original straight away when the editor has no `CarbonEditor` (step 1).
- `HitTest` waits for Phase 2, when the first Carbon widget exists.
- Shift-clicking empty space keeps the selection.

### Phase 2 — UI shell

1. In `Shell`, move every vanilla child of `EditorUI` into one invisible container node added to `EditorUI`, keeping each node's position and z order. Vanilla keeps its pointers and can call `setVisible(true)` on its nodes as often as it likes; they stay hidden because their parent is hidden, and a `CCMenu` ignores touches while any ancestor is invisible. Nothing is deleted. Start from EditorUI's child list in Phase 0 findings, which includes the tab bars Editor Tab API adds, and move children vanilla adds later (popups excepted) the same way.
2. Spike this first and check: other mods that look up vanilla nodes with `getChildByID` on `EditorUI` (Node IDs' `getChildByIDRecursive` still finds them), Editor Touch API's over-menu check (`overItem`) for hidden menus, and playtest start and stop. If the container fails, fall back to hiding each node and re-hiding after `updateButtons`, `toggleMode`, `showUI`, `playtestStopped` and `updateCreateMenu`.
3. Decide how `m_toolbarHeight` is handled. Vanilla uses it to separate toolbar touches from canvas touches; Carbon's canvas reaches the bottom of the screen, so set it to 0 if the spike shows no side effects on camera limits.
4. Build `LeftRail` from the mockup: settings, pause, music playback, playtest (with stop and pause states), Save and Play, then link, unlink and enable-link. Each button calls the vanilla handler through `EditorBridge` (`onSettings`, `onPause`, `onPlayback`, `onPlaytest`, `onStopPlaytest`, `onGroupSticky`, `onUngroupSticky`, the enable-link toggle).
5. Build `LayerBar` at the top right of the canvas: previous, label, next, lock, all-layers. Reuse vanilla's handlers behind `prev-layer-button`, `next-layer-button` and `lock-layer-button`.
6. Add `Theme.hpp`, the font and the icon set. Recompute `canvasRect` on `WindowResizeEvent`.

**Done when:**

- Only Carbon UI is visible in the editor, before, during and after a playtest.
- Every rail and layer button does what its vanilla counterpart did.
- Save and Play saves the level and opens it in play mode.
- Clicks on Carbon UI never select or place on the canvas behind it.
- Resizing the window keeps every element in place.

**Status: done (26 Nov 2026).** Every check above passed in game: only Carbon UI shows before, during and after a playtest; every rail and layer button works, including Save and Play; canvas clicks reach the bottom edge; clicks on the rail never reach the canvas; resizing and fullscreen keep the layout. The first build's playtest button opened the pause menu, which was fixed (see the last note) and passed on retest.

**Implementation notes (26 Nov 2026):**

- `Shell` moves the vanilla nodes in one table (Phase 0's child list) into the hidden container `vanilla-ui`, plus every build tab bar (an ID ending in `-tab-bar` or any `EditButtonBar`). It sweeps every frame, so nodes vanilla or Editor Tab API add later are hidden too. The first sweep runs on the first frame, after every mod's `EditorUI::init` hook. Nodes it leaves visible are logged once at debug level, to audit the table.
- Editor Touch API's over-menu check skips menus with a hidden parent (`nodeIsVisible`), so hidden vanilla menus don't block canvas clicks.
- `m_toolbarHeight` is set to 0 every frame, which removes the strip at the bottom that swallowed canvas touches.
- Carbon's buttons press vanilla's hidden buttons (`EditorBridge::press`) and mirror whether vanilla shows and enables them, so vanilla's enable rules keep working. Vanilla shows the link controls only when they are on in GD's editor settings, and the rail follows that. Settings and pause call `onSettings` and `onPause`; Save and Play reuses the Phase 0 code.
- Icons are drawn with `CCDrawNode` lines in code (`ui/Icons.cpp`), so they need no image files and recolor for every state. They can be swapped for 64 px images later.
- The layout follows the screen size in points, checked every frame, instead of listening to `WindowResizeEvent`.
- `HitTest` uses the real mouse position, since Editor Touch API rotates touch points with the camera. A press on Carbon's UI outside a button does nothing until it is released.
- No hover highlight or tooltips yet.
- The bindings' `m_playtestPauseBtn` is the editor's pause button (pressing it opened the pause menu), and vanilla's playtest button itself starts, pauses and resumes a playtest. The playtest and stop buttons are found by Node ID (`playtest-button`, `stop-playtest-button`), with the members as fallback.

### Phase 3 — Context menu

1. On right click over an object, select it if needed and open `ContextMenu` at the cursor, clamped inside the screen. On right click over empty space, open the same menu with only Paste, disabled when the clipboard is empty. Keep the screen point and its world position.
2. Items in order, with dividers: Deselect (`onDeselectAll`), Go To Layer (`onGoToLayer`) · Copy (`onCopy`), Paste, Duplicate (`onDuplicate`) · Copy Values (`onCopyState`), Paste State (`onPasteState`), Paste Color (`onPasteColor`). Show each item's keybind on the right in `textSecondary`.
3. Paste at cursor: read `GameManager::m_editorClipboard`, call `pasteObjects(str, false, false)`, move the result with `repositionObjectsToCenter(objects, worldPoint, true)`, then select the pasted objects. Check that undo removes them in one step.
4. Close on Esc, on any click outside, and when the selection changes.

**Done when:** every item works on one object and on a multi-selection, the empty-space menu pastes, and pasting lands centered on the cursor.

**Status: done (26 Nov 2026).** Every check above passed in game, and the Geode log of the test session showed no Carbon warnings or errors.

**Implementation notes (26 Nov 2026):**

- Paste at cursor copies vanilla's own Paste (read from the 2.2091 binary): sound 111, `pasteObjects(clipboard, false, false)`, the build-stats note, then `repositionObjectsToCenter(objects, getGridSnappedPos(worldPoint), false)`. Vanilla passes `false`, and the flag has no effect on Windows; `repositionObjectsToCenter` moves each object by the point minus `getGroupCenter`.
- `pasteObjects` already selects the pasted objects and records the paste as one undo step, so Carbon doesn't select them again (that would add a second undo step).
- Every other item calls vanilla's handler (`onDeselectAll`, `onGoToLayer`, `onCopy`, `onDuplicate`, `onCopyState`, `onPasteState`, `onPasteColor`), so sounds and undo stay vanilla. Vanilla's edit buttons are never disabled, only dimmed, so Carbon greys rows by the rules the handlers check: a selection for most items, the clipboard for Paste, exactly one object for Copy Values, and a copied state (`LevelEditorLayer::m_copyStateObject`) for Paste State and Paste Color.
- `onCopyState` reads only `m_selectedObject`. When the one selected object sits in `m_selectedObjects` instead, the bridge moves it to `m_selectedObject` first, which changes neither the selection nor undo.
- Keybinds come from GD's keybind manager (`chordsForAction`, first keyboard chord), shown with Geode's `Keybind::toString`.
- Right-clicking any object of the selection keeps the selection; any other object is selected first. Right clicks do nothing while the left button is held.
- Closing uses Geode's raw `MouseInputEvent`, which arrives before the touch it causes. Any press outside the menu closes it, a left press that closes it does nothing else, and a right press reopens it where it was pressed. Esc closes it and vanilla never sees that key press. It also closes when the selection changes (checked every frame), when a playtest starts and when the window is resized.
- The menu opens down and to the right of the cursor, flips at the screen edges, and its `CCMenu` takes touches ahead of the rail and layer bar, so rows that overlap them still work.
- Hover highlight is fed by InputRouter from `MouseMoveEvent`, so the menu reads no raw input.
- After testing, the rail's link and unlink buttons got a short accent pulse on click (`IconButton::setPulseOnClick`), since linking shows nothing on the rail itself.

### Phase 4 — Object catalog and names

1. `ObjectCatalog` reads `EditorUI::m_createButtonBars` after `init`. Each `EditButtonBar` holds `CreateMenuItem`s with `m_objectID`; each bar becomes a category named after its build tab (block, outline, slope, hazard, 3d, portal, monster, pixel, collectible, icon, deco, sawblade, trigger, custom). The custom bar becomes the Saved section. Check this with Editor Tab API installed too, since it rebuilds the tab bars (Phase 0 findings).
2. `ObjectNames` downloads `objects.csv` and `version` from GDObjectNames with `web::WebRequest`, caches the file in the mod's save directory, and re-downloads when the remote version is higher. Missing names fall back to "Object <id>".
3. Build a search index once per editor session: lower-case name, name without spaces, words, and the ID as text.
4. Ranking: exact name, then a name that starts with the query, then a word that starts with it, then substring, then ID match. Since Space closes the drawer, "movetrig" must match "Move Trigger" through the no-space form.

**Done when:** typing `move` lists Move Trigger first, and the index builds in under 50 ms on a mid-range PC (log the time).

**Status: done (26 Nov 2026).** Every check above passed in game, with Editor Tab API on and off (3,927 objects in 13 build tabs either way): `move` and `movetrig` both list Move Trigger first, the catalog reads in under 1 ms and the index builds in 1.4–1.75 ms. The first launch downloaded object names version 4 (3,987 names), and later launches found the cache up to date. The Geode logs showed no Carbon warnings or errors. The first build counted the custom tab's four buttons as saved objects (10 instead of the save file's 6), which was fixed (see the second note) and passed on retest.

**Implementation notes (26 Nov 2026):**

- `EditorBridge::buildTabs` reads `m_createButtonBars`: one bar per build tab, the custom tab included (index 13, also `m_customTabBar`), each holding its buttons for every page in `m_buttonArray`. Editor Tab API replaces vanilla's `setupCreateMenu` but fills the same array with `EditorTab`s, an `EditButtonBar` subclass with the same fields, so one path covers both.
- The custom tab's own buttons (new, delete, move up, move down, in `m_customTabControls`) are `CreateMenuItem`s whose `m_objectID` vanilla never sets, so it holds garbage (Tinker resets them to 0 for the same reason). The first build counted them as 4 saved objects; the bridge now skips them by identity. Saved objects have negative IDs, their keys in `GameManager::m_customObjectDict` (`getNextUniqueObjectKey` hands out -1, -2, …), so the bridge keeps negative IDs in the custom tab and positive IDs everywhere else.
- Categories are named by tab index, with Node IDs' names as keys (`block` to `custom`) and titles for the drawer: Blocks, Outlines, Slopes, Hazards, 3D, Portals, Monsters, Pixel Art, Collectibles, Icons, Decoration, Sawblades, Triggers, Saved. Saved sorts last.
- The catalog is read on the first frame after the editor opens, once every mod's `EditorUI::init` hook has built its tabs. Saving a new custom object changes vanilla's custom tab after that, so Phase 5 should re-read the catalog when it opens the drawer.
- Saved objects stay out of the search index, since GDObjectNames has no names for them.
- `ObjectNames` loads `object-names.csv` and `object-names-version.txt` from the save directory when the mod loads, then fetches `version` from `raw.githubusercontent.com/Alphalaneous/GDObjectNames/main` and downloads `objects.csv` when the remote version is higher or nothing is cached. The CSV has one `id,name` row per object, no header and CRLF line ends (version 4: 3,987 rows, highest ID 4539). A failed check logs at info when a cache exists and as a warning when none does; search then finds objects by ID only.
- The index keeps one key per object (the name's letters and digits in lower case, so the lower-case and no-space forms in one), where each word starts in it, and the ID as text. Queries are normalized the same way, so case, spaces and punctuation never matter.
- The tiers are the plan's. "A word that starts with it" means the key from the start of any later word, so `movetrig` also finds Area Move Trigger. Within a tier, a match that ends where a word ends comes first (`color` puts Color Trigger before Colored Square), then vanilla's tab order (`trigger` lists Color, Move, Stop, Pulse, Alpha, Toggle). The ID tier matches the whole ID only.
- Objects without a name (one in version 4: 3663) are found by ID, not by their "Object <id>" fallback.
- If names arrive after the index was built (first launch, editor opened before the download finished), `CarbonEditor::search` rebuilds it on the next search.
- Search returns one ranked list. With a query, Phase 5 groups results by section, so it must order the sections by their best match to keep Move Trigger first.
- Measured outside the game with the same code and data on the development PC: the index builds in about 1 ms for 3,927 objects, and a search takes about 0.1 ms.
- The object background passed to `getCreateBtn(id, bg)` varies inside a tab (4 or 5 in the outline, hazard, deco and sawblade tabs, per Editor Tab API's copy of vanilla's tables), so Phase 5 can't assume one background per tab. Tinker reads each button's background from a `bg` user object it attaches to the button.
- The sample searches logged when the editor opens are Phase 4's in-game check. Phase 5 removes them once the drawer shows results.

### Phase 5 — Item drawer

1. Space opens the drawer and focuses its `geode::TextInput`; Space again closes it. Esc clears the search, then closes. Consume Space in the input so it never types.
2. Sections are collapsible, in this order: Favorites (open by default, always first), then one per catalog category, ending with Saved (vanilla's custom objects, where the custom tab sat). Favorites are object IDs stored in saved values.
3. With a query, show only matching objects, grouped by section, sections with no match hidden.
4. Build every cell once when the drawer is first opened, as vanilla builds all its create buttons when the editor opens. Log how long it takes. Switch to creating cells only for the rows on screen if that build or scrolling measurably stutters.
5. Icons: create the vanilla button through `EditorUI::getCreateBtn(id, bg)` and reuse its sprite, so icons match vanilla. Hover shows a tooltip with the name and ID.
6. Clicking a cell arms it (accent outline and fill) and puts vanilla in Build mode with that ID. Clicking the armed cell again, or the Deselect shortcut, disarms and returns to Edit mode. Right click on a cell toggles favorite.
7. Paint-place: MB1 drag while armed lets vanilla build-mode swipe place along the path. Vanilla needs Shift held (or its swipe toggle) for this; Carbon needs no modifier. Force vanilla swipe on only for the duration of the drag, so a plain MB1 drag places multiple objects.

**Done when:**

- Space, `m`, `o`, `v`, `e`, click the result, click the canvas places a Move Trigger.
- Dragging while armed places one object per grid cell, with a single undo step per drag.
- Favorites survive a game restart.
- Scrolling the full catalog stays at the game's frame rate.

**Status: done (26 Nov 2026).** Every check above passed in game. The first build worked except that right-clicking a cell didn't add it to Favorites; the second fixed that and added arrow keys, section search and keybind settings, and all of it passed. Making every cell on the first open took 88–136 ms for 3,933 cells, so cells are still all made at once (step 4). Two later changes (closing the drawer disarms, Ctrl+V pastes at the mouse; the last notes below) also passed in game.

**Implementation notes (26 Nov 2026):**

- Carbon doesn't store what is armed; it reads it from vanilla. An object is armed while vanilla is in Build mode, and the armed object is vanilla's `m_selectedObjectIndex`. Arming calls `toggleMode(m_buildModeBtn)`, then sets the index (Phase 0's spike); disarming returns to Edit mode. If a keybind changes vanilla's mode or build object, the drawer follows on the next frame.
- Paint-place doesn't force vanilla's swipe on (step 7). Read from the 2.2091 binary: vanilla's build swipe calls `clickOnPosition` once per mouse sample, so a fast drag skips cells, and each placement records its own undo step (`New`, after a `Select` step when something was selected, from `onCreate`). Instead, Carbon owns the press:
  - It places at once where the button went down.
  - As the mouse moves, it calls `clickOnPosition` at points at most half a grid cell apart along the path, so every cell crossed gets an object. `onCreateObject` skips a cell that already holds the same object.
  - When the button comes up, the stroke's steps become one `Paste` step holding every placed object (the kind vanilla's Paste records), so one undo takes the stroke back. A stroke that placed nothing leaves no step.
- Placing runs vanilla's own click placement, so grid snapping, sounds, selecting the placed object (and copying a selected object's values onto one of the same kind) stay vanilla. When vanilla shows an alert instead of placing (locked layer, object limit), the stroke stops, so it doesn't open one per cell. Nothing is placed while the mouse is over Carbon's UI. A click on a visible vanilla rotate, scale or transform control still goes to the control.
- Space toggles the drawer only when the editor has the keyboard: no popup is open over it (GD sends keys only to the newest handler in `CCKeyboardDispatcher::m_pHandlers`), no other text field is typing, and no playtest is running, since Space jumps there. In the search field Space closes the drawer. The field accepts only letters and digits, so Space never types (search ignores everything else anyway).
- While the search field has focus, Geode sends keys to the field instead of the editor, except Esc and Enter, so typing never fires editor shortcuts. Carbon takes Enter there: it arms the best match. This is an addition to the plan.
- Esc closes the innermost thing first: the context menu, then the drawer (clearing a search before closing), then the armed object. Only then does vanilla see it and pause. This is Phase 7's Esc order, done here because arming arrived in this phase.
- The Deselect shortcut disarms through a hook on `EditorUI::handleAction`, after vanilla's `DeselectAll` runs.
- The drawer is a clipped list in one `CCMenu`, with only the cells in view visible. The wheel over the drawer scrolls it smoothly (Geode's `ScrollWheelEvent`, routed by InputRouter) instead of zooming the canvas. Alpha's UI Pack's `AdvancedScrollLayer` isn't used, because it reads the wheel through its own mouse delegate, outside InputRouter and alongside the editor's own wheel zoom.
- Icons come from `getCreateBtn(id, bg)`, or `menuItemFromObjectString` for saved objects, which `getCreateBtn` can't make. Only the button's picture is kept. Both functions also file the new button in a list vanilla walks (`m_createButtonArray`, `m_customObjectButtonArray`), so Carbon takes its copies back out. `bg` is read from vanilla's own button for the object: `buildTabs` compares its background texture with `GJ_button_01.png` to `GJ_button_06.png`, so no hook is needed.
- Opening the drawer re-reads the catalog and remakes only the sections that changed, usually Saved.
- With a query, sections are ordered by their best match (ties keep the usual order, Favorites first), matches are best first inside each, and sections without matches are hidden. Saved objects have no names, so Saved never matches. Headers don't collapse while searching.
- Collapsed sections last for the editor session, as in the plan's state. Favorites are kept under `favorites` in the mod's saved values and saved on every change.
- Tooltips appear after 0.35 s on a cell, then at once while moving between cells. They show the name, the ID and the right-click hint; saved objects show "Saved object".
- The first open logs how long making every cell took ("Drawer: made N object cells ..."), which settles step 4.
- Phase 4's sample searches are gone from the log.

Added after the first in-game test (requested then):

- Right-clicking a cell is taken from Geode's raw `MouseInputEvent` press, then stopped there. The first build waited for the right click to arrive as an editor touch, and it never toggled a favorite.
- Arrow keys in the search field move a highlight through the objects (a white outline). The first Down or Right lands on the first object shown, Left and Right run on through the rows, Up and Down keep the column, and Up from the top row goes back to the field. The list scrolls to keep the highlight in view, its tooltip shows at once, and Enter arms it. Without a highlight, Enter arms the first object shown while searching. The arrows no longer move the text cursor in the field.
- A query that names a section (its title or key: "triggers", "deco", "3d", "saved", "fav") shows the whole section, ahead of the sections matched by object names. Titles match whole, by their start, or by a later word's start, never in the middle, so one letter doesn't bring in most sections. This also makes saved objects searchable as a group.
- Carbon's keys are now Geode keybind settings (`mod.json`, category `editor`), which GD's own keybind menu lists in its Mods tab and its Editor tab: Toggle item drawer (Space), Close or disarm (Escape), Save and play (Ctrl+Enter, Phase 7's step 1 pulled forward), Previous layer (F1) and Next layer (F2). A setting's handler stops the key when Carbon acts, so vanilla never sees it. Toggle and Close also work in the search field (`allow-in-text-inputs`), except that a toggle key the field would type (a plain letter or digit) types instead. Enter and the arrows in the search field stay fixed keys.
- Previous and Next layer replace vanilla's Group Down and Group Up keybinds (actions 20064 and 20063, the arrow keys by default), as asked: the `handleAction` hook drops those two actions and reports them handled.

Added after the second in-game test (requested then):

- An object is armed only while the drawer is open. Dismissing the drawer (its keybind, or Close or disarm once the search is empty) disarms too, so building ends without a separate key. Enter in the search field arms and leaves the drawer open. When a playtest starts, the drawer steps aside without disarming and comes back when the playtest stops.
- Ctrl+V (vanilla's Paste keybind, whatever it is bound to) pastes centered on the mouse, through the same paste as the context menu, so it records one undo step. With the mouse on Carbon's UI or outside the window, or during a playtest, vanilla's own Paste runs, centered on the screen.

### Phase 6 — Right settings panel (MVP)

1. The panel shows the current selection. With nothing selected it shows the level name and object count.
2. Sections appear only when they apply, always in this order: Object-specific, Groups, Colors, Layers, Advanced.
3. **Object-specific:** the object's name and ID; for triggers and special objects, an "Open settings" button that activates vanilla's hidden Edit Object button (`m_editObjectBtn->activate()`), so every trigger is usable from day one.
4. **Groups:** group chips with remove; an add field with "next free". Write through the vanilla group logic (`SetGroupIDLayer`), not raw fields, so undo and multi-object edits behave like vanilla. Spike first: create the layer hidden, drive `onAddGroup` and `onRemoveFromGroup`, then dispose it. If that misbehaves, call `addToGroup` and `removeFromGroup` on each object and create the undo step yourself.
5. **Layers:** editor layer, editor layer 2, Z layer and Z order as inline fields, using the same bridge pattern.
6. **Colors and Advanced:** read-only summaries plus a button that opens the vanilla popup (activate the hidden `m_editHSVBtn`, `m_editSpecialBtn` or `m_editObjectBtn`; activating vanilla's own buttons keeps their enable rules).
7. Multi-selection shows a value when all objects share it and an em dash when they differ; typing a value applies it to all.

**Done when:** editing groups and layers inline matches the vanilla popups' results, and undo reverts each edit in one step.

**Status: done (26 Nov 2026).** Every check passed in game:
- With nothing selected, the panel shows the level summary. With a selection, the sections come in order, and values the selected objects don't share show an em dash.
- Adding groups (by ID, with Next free) and removing them (with a chip's cross), on one object and on several, gives the same result as vanilla's Edit Group popup. So do the layer fields and the Z layer buttons.
- GD's undo takes back each panel edit in one step, and redo brings it back.
- Every popup button opens its vanilla popup.
- The Geode log of the test session (four editor sessions) showed no Carbon warnings or errors.

**Implementation notes (26 Nov 2026):**

- Vanilla can't undo group or layer edits. Its undo steps (`UndoCommand`) only cover placing, deleting, pasting, transforms and selections, its object snapshot (`GameObjectCopy`) holds only position, rotation, flip and scale, and its Edit Group popup records no step at all (read from the 2.2091 binary). So the hidden-popup spike (step 4) was replaced by reading what `SetGroupIDLayer`'s handlers run, and Carbon records its own undo step:
  - `PropertyUndo` is an `UndoObject` subclass that holds each changed object's state before and after the edit: its groups in order, the groups it is the parent of, both editor layers, Z layer and Z order. Its command is 0. Vanilla's undo handler (`LevelEditorLayer::handleAction`) skips commands it doesn't know but still moves them between its undo and redo lists, so the step stays in order with vanilla's own, and GD's undo and redo keybinds work unchanged.
  - A hook on `LevelEditorLayer::handleAction`, which vanilla's undo and redo both go through, applies the step just before vanilla moves it. Undo takes back only what the edit changed, so changes made since in vanilla's popups (which record no step) stay.
  - One edit is one step, however many objects it changes. Objects it left as they were stay out of the step, and an edit that changed nothing records nothing.
- What vanilla's Edit Group popup runs, and so the panel too:
  - Add a group: `GameObject::addToGroup(id)`, then `LevelEditorLayer::addToGroup(object, id, false)` if the object took it. The object refuses an 11th group, a group it is already in, and IDs outside 1–9999.
  - Remove a group: `removeFromGroup` on the object and on the layer. Vanilla takes two clicks for a group the object is the parent of (the first only calls `removeGroupParent`); the panel does both at once.
  - Editor layer, editor layer 2, Z layer and Z order are plain field writes. Z layer leaves objects whose layer is fixed (`m_zFixedZLayer`) alone. Every edited object gets `m_updateParents`, so the editor moves it to the node for its layer.
  - On close the popup refreshes the object info label, calls `resetToggledGroupsAndObjects()` if groups changed, and sets `m_groupsChanged`. The panel does the same after each edit, undo and redo.
  - Next free is `getNextFreeGroupID` with nothing excluded, as `EditorUI::editGroup` asks. The panel's Next free adds that group at once instead of filling the field.
- Undo puts a group back in its old place in the object's list (adding appends, so the list is reordered once it holds the same groups again) and gives back its group parent (`setGroupParent`).
- Popups, as read from the binary (the plan's guesses at which button opens what were partly wrong):
  - Object: Open settings presses vanilla's Edit Object button (`m_editObjectBtn`), enabled by `editButtonUsable()`, the check vanilla dims it by. It opens a trigger's or special object's settings, or the color popup for other objects. Special settings, shown when `editButton2Usable()`, presses Edit Special (`m_editSpecialBtn`), which opens the extra settings of dash rings, teleports, smart blocks, item IDs, particles and a few more.
  - Colors: Edit colors opens the color popup (`CustomizeObjectLayer`) directly, as `editObject` does for colorable objects, so it opens colors even for objects whose Edit Object opens something else (text objects). Live edit presses vanilla's color button (`m_editHSVBtn`), which opens the live color or HSV overlay.
  - Advanced: Extra and Extra 2 open the object options popups (`SetupObjectOptionsPopup`, `SetupObjectOptions2Popup`) as the Edit Group popup's Extra buttons do, with the sound vanilla plays for them. Edit Special doesn't open these.
  - Groups: Edit group presses vanilla's Edit Group button, for what the panel doesn't show (group parents, order and channel).
- The Advanced section lists the options that are on: On, or an em dash when only some selected objects have it.
- Group chips: a group only some selected objects are in is outlined instead of filled, and a group a selected object is the parent of has a semibold number. Hovering a chip explains both. Only the chip's cross removes the group.
- Fields: Enter confirms, Esc cancels, and clicking elsewhere confirms. Up and Down change the value by 1 (Shift: 10). Enter in the group ID field adds the group and keeps the field ready for the next. Close or disarm (Esc) cancels a field edit before it closes the drawer. Ranges: groups 1–9999, editor layers 0–9999, Z order −9999 to 9999.
- The panel reads the selection again when it changes, after each edit, undo or redo, when a popup closes, and every 0.25 s for selections of up to 2,000 objects, so changes from vanilla's popups and Paste State show. It is remade only when what it shows changes, so painting doesn't remake it for every object placed.
- Inter's converted font had only ASCII and the bullet. `mod.json` now asks for the em dash, en dash, ellipsis, middle dot and multiplication sign too (`charset`).
- The drawer now ends at the panel, the layer bar sits at the panel's edge, and the context menu opens only left of the panel. During a playtest the panel shows but its controls are off.

Changed after the in-game test (requested on 27 Nov 2026; passed in game on 27 Nov 2026, after the fix below for stepping through stacks). Some notes above describe the first version; these replace them where they differ:

- **Sizes:** the panel is 100 pt wide (was 130) and the drawer 87 pt tall, one row of objects less (was 110).
- **Dragging numbers**, as in DaVinci Resolve: pressing a panel number and dragging it sideways changes it by 1 per 3 points (10 with Shift). A click without a drag starts typing instead. The fields take no clicks of their own: InputRouter tells a drag from a click (gestures `FieldPress` and `FieldDrag`), and a field only becomes a text box while typing. During a drag every selected object shows the change at once, and the drag records one undo step when it ends. Objects that differed each move by the same amount, and the field shows that amount (`+3`). An undo pressed during a drag ends the drag first and takes it back.
- **Context menu:** Go To Layer now comes before Deselect. Its rows are generic items now, so the panel can open it with rows of its own.
- **Groups:**
  - The Edit group button is gone. A GroupID offset field takes its place: vanilla's per-level Group ID offset (`LevelSettingsObject::m_nextFreeID`), which `getNextFreeGroupID` starts from (read from the binary), from 0 to 9999. It is a level setting, so it has no undo step, as in vanilla.
  - Right-clicking the Groups section opens a menu with Copy Groups and Paste Groups. Copy copies every group the panel shows. Paste adds them to each selected object, as one undo step, keeping each object's own groups up to vanilla's limit of 10. The copied groups last while the game runs, so they can go to another level.
  - Clicking a chip (not its cross) makes the object the group's parent, or takes that away. It works with one object selected, as vanilla's Add Group Parent (`onAddGroupParent`) does. Carbon calls `setGroupParent` and then `promoteGroupParent`, so the object becomes the group's first parent in one click, where vanilla needs two presses when the group already has another parent. A parent's chip is drawn in the accent orange instead of the semibold number.
- **Flow Control**, a new section below Layers. Each edit is plain field writes in vanilla too (read from the binary), and all are undoable, through the same undo step as groups and layers:
  - Channel: only shown for triggers vanilla can order (`canBeOrdered`), as in the Edit Group popup's `updateOrderChannel`. It sets `m_channelValue`, and a changed channel sets `m_spawnOrderObjectsChanged`, as the popup does when it closes.
  - Enter Channel (`m_enterChannel`) and Material (`m_objectMaterial`): every object. These are the Extra 2 popup's properties 343 and 446.
  - Control ID (`m_controlID`, property 534): only triggers (class type Effect) have one.
  - Tick boxes for Don't Fade, Don't Enter, No Touch and Hide, the Extra popup's toggles. A click turns the option on for every selected object, or off when all have it on already. No Touch takes the object out of its section, changes it and puts it back, as vanilla's `onDisableObject` does. The Advanced section no longer lists these four.
- **Object section removed.** Double-clicking an object opens its own settings instead: Edit Object for triggers, Edit Special for objects that have it, and Edit Object for the rest, which is the color popup for plain blocks. A double-click is a second click within Windows' double-click time at the same spot (4 points). It opens the object the first click started from, so double-clicking the selected object of a stack opens that object, not the one the first click cycled to.
- **Marquee:** it now draws under Carbon's UI (z order 90, below the shell's 100).

Changed after the second in-game test (requested on 27 Nov 2026; passed in game on 27 Nov 2026):

- **Double-click only on single objects.** Quick clicks on a stack step through it again, as before the first change; only an object with nothing stacked under it opens its settings on a double-click. To reach a stacked object's settings, step to it, then use Go To Layer or double-click it there. The rule about which object of a stack opens is gone.
- **Double-click while armed.** The first click places the armed object as usual. A second click within the double-click time at the same spot, when the first one landed on an object, places nothing: the first click's placement is taken back (vanilla's undo of that one step, which is also removed from the redo list) and the object that was under it opens its settings. The armed object stays armed.
- **Search arms its best match** (with no query too, since the third test). While the drawer's search has a query, its best match is highlighted and armed, so a click on the canvas places it at once. Space reopens the drawer with the last search and arms its best match again. The arrow keys arm the object they highlight, and Enter still arms it.
- **Toggle UI button** at the bottom of the rail (an eye). It hides all of Carbon's UI but itself, so the level fills the screen; the drawer steps aside as for a playtest and keeps the armed object, the panel drops a field being typed in, and the context menu closes. Pressing it again brings everything back.
- **Advanced is gone.** Its options are tick boxes now, in two new sections after Flow Control, and its Extra and Extra 2 buttons went too, since Flow Control and these sections hold what those popups set:
  - Visual Options: No Effects, High Detail, No Glow, No Particles, No Audio Scale, Scale Stick.
  - Gameplay Options: Group Parent, Area Parent, Don't Boost X and Y, Passable, Non-Stick X and Y, Extra Sticky, Ice Block, Grip Slope, Extended Collision, and for triggers only Single PTouch and Center Effect.
  - Every toggle in vanilla's Extra popup is a plain field write (read from the binary), except No Touch and Extended Collision, which take the object out of its section and put it back (`onDisableObject`, `onExtendedCollision`). Single PTouch and Center Effect are trigger fields, which vanilla sets only on class type Effect. Group Parent here is the object's own flag, vanilla's Extra toggle, apart from the per-group parent that clicking a chip sets.
  - All of them share one undo step type with the panel's other edits. A tick box whose label doesn't fit half the row takes a row of its own.

Changed after the third in-game test (requested on 27 Nov 2026; passed in game on 27 Nov 2026):

- **Space arms something with no search too:** the first favorite, or the basic block (ID 1) when there are no favorites. Clearing the search arms it again. It is highlighted where it shows, and armed even when its section is collapsed.
- **The panel slides away with nothing selected**, in 0.12 s like the drawer, and slides back on the next selection. It keeps the last selection's contents while it slides out, takes no input then, and drops a field being typed in. The level summary it used to show with nothing selected is gone. The canvas follows the slide, the layer bar keeps to the canvas's top right, and the drawer and context menu use the panel's width only while the panel shows: the drawer narrows as the panel starts sliding in and widens once it's gone, so the two never overlap. With Carbon's UI hidden, the panel slides away too.

**Unified Colors** (requested on 27 Nov 2026; passed in game on 27 Nov 2026). Colors were redone, with the old way kept behind a setting. In the test session's Geode log, Carbon wrote its three Unified Colors lines (a level that already used channels 1 to 4, Set up unified colors pressed in it, and the same level reopened, already set up) and no warnings or errors. Geode's one error about the setting, "not found in savedata", comes once, the first time a new setting loads; the setting is saved since.

- **The setting:** Use unified colors, on by default, read when the editor opens, like Use Carbon Editor. With it off, the Colors section works as before.
- **The idea:** every color comes from four channels Carbon keeps fixed, plus the object's own HSV, so the player never manages channels. Channel 1 is red (255, 0, 0), 2 is red with blending, 3 is black and 4 is black with blending. GD multiplies saturation and brightness, and red has both at full, so on red the hue, saturation and brightness sliders give the color itself. HSV can't change black, so black takes no HSV. Black is still useful: a color pulse on a group reaches its black objects, and black with blending draws nothing (an invisible detail, or a pulse from black).
- **Setting up channels 1 to 4:** when the editor opens, Carbon sets them up in a level that doesn't use them yet: each is unset (GD's white), no object is on one, no color or pulse trigger aims at or copies one, and no channel copies one. A level whose channels are already set up stays as it is.
- **Levels that already use channels 1 to 4** keep them. Their Colors section works the default way, with a note and a Set up unified colors button. The button asks first, since undo can't take it back.
- **The lock:** while Unified Colors is on for a level, Carbon puts back a channel that something changed (vanilla's color popups, the level's color settings) once no popup is open over the editor. It leaves the channels alone during a playtest.
- **Where Carbon writes the channels** (read from the 2.2091 binary): objects draw with the editor's own copy of the level's channels, which `LevelEditorLayer::updateGameObjects` makes again every frame (`transferDefaultColors`). So Carbon writes the level's channels (`LevelSettingsObject::m_effectManager`), as vanilla's channel popup does: `ColorAction::m_fromColor`, `m_blending`, no player color, full opacity, no copying.
- **The Colors section**, with Unified Colors on for the level, shows Base and then Detail. Vanilla's color popup names them with `GameObject::getRelativeSpriteColor`, so an object's only color can be its Detail. Each has:
  - Base: a red box and a black box. The picked one has the accent outline, and the red box shows the color the sliders make.
  - Hue (−180 to 180), Saturation and Brightness (0.00 to 1.00). Each is a slider drawn as the colors it runs through, plus a number that drags and takes typing like the panel's other numbers. A press on a slider sets the value there, and dragging moves it. Every selected object shows the change at once, and the press is one undo step. The sliders grey out while black or a fixed color is picked.
  - Tick boxes: Blending, Light Background, Player Color 1 and Player Color 2. The last three are GD's channels 1007, 1005 and 1006, one at a time and without HSV. While one is on, the boxes, the sliders and Blending grey out. Taking it away leaves plain red.
- **An object still on its default color** counts as unified with nothing picked: neither box is picked, and the sliders show its HSV. Its first change moves it onto red, or onto black for the black box. Picking black, Light Background or a player color drops the HSV.
- **Other channels:** a selected object with a color on any other channel gets "Not compatible with Unified Colors" in place of the controls, with the Edit colors and Live edit buttons, which open vanilla's popups. Those buttons show only there, and when Unified Colors is off.
- **Undo:** every color change is one panel undo step, which now holds each changed color's channel and HSV. Undo and redo work as they do for groups and layers.
- **What Carbon writes to an object's color** (read from the 2.2091 binary): the same as vanilla's color popup. `CustomizeObjectLayer::updateSelected` sets the channel (`GJSpriteColor::m_colorID`) and `m_updateParents`, so the editor moves the object to the batch for its blending, and `hsvPopupClosed` sets the HSV. Carbon then runs `updateHSVState`. The editor draws both from these fields every frame.
- **GD's HSV** (`GameToolbox::transformColor`): hue is added and wraps at 360. Saturation and brightness multiply, or add when absolute, and are kept between 0.0001 and 1. Carbon reads absolute values as the same multiplier on red and writes plain multipliers.
- Number fields can show decimals now: saturation and brightness to two.

**Transform, snapping and Common Colors** (requested on 28 Nov 2026; passed in game on 28 Nov 2026, after the fixes noted below for Center and the new edge wrap and warp keybind):

- **Transform**, a new first section, for every selection:
  - X and Y: the selection's center, in GD units (30 per block, so a block in the first column sits at X 15, on the ground row at Y 105). It is vanilla's center (`EditorUI::getGroupCenter`, absolute): the middle of the box around the objects, or the one object's position. Typing moves the whole selection so its center lands there. Dragging moves it 1 unit per step (10 with Shift).
  - Rotation (-180 to 180 degrees, clockwise as GD turns), Scale X and Scale Y (0.01 to 100). Values the objects don't share show an em dash. Typing sets every object to the value; dragging changes each by the same amount, 1 degree or 0.01 per step (ten times that with Shift). Vanilla's scale control stops at 0.5 and 2 (4 for triggers), but its transform control and the level format take any scale.
  - Scale X and Scale Y have a padlock between them, on a bracket while locked. Locked, a change to one scale changes the other in proportion. It starts locked.
  - With several objects selected, a Pivot row picks Center or Each, starting on Center. Center turns and scales the objects as one around vanilla's center (the selection's middle, or its group parent when exactly one selected object has Group Parent on), as vanilla's rotate and scale controls do, so a structure keeps its shape. A drag always does, by how far it moved (a scale drag on objects whose scales differ scales them all by one factor, measured from their average scale). A typed value needs one value the objects share, within 0.01 degree or 0.001 of scale, and otherwise sets each object in place. Each turns and scales every object around its own center. *(The first build needed exactly equal rounded values for drags too, so Center fell back to Each as soon as one object differed; fixed after the first test, 28 Nov 2026.)*
  - Dragging a Transform number (or any panel number) past the window's left or right edge doesn't stop the value: the cursor jumps to the other edge and the drag goes on, as in Blender. The pivot and the lock are kept between game sessions (the mod's saved values).
  - What Carbon writes (read from the 2.2091 binary): moves go through `EditorUI::moveObject`, which keeps objects inside the level (x from -3000 to 240000, y from -3000 to 2490 or 30090) and files them in their new section. Turns write what `rotateObjects` writes: `setRotation`, or both `setRotationX` and `setRotationY` and `m_isDirty` for a skewed object; Center also turns the positions around the pivot. Scales write what `scaleObjects` writes: `GameObject::updateCustomScaleX` and `Y`, with the object's pixel scale. The scale the section shows is `m_scaleX` over `m_pixelScaleX`, as vanilla's scale control reads it (`GameObjectEditorState::loadValues`). Rotations stay from -180 to 180, which also keeps vanilla from cutting a rotation past 360 to whole degrees, as `rotateObjects` does.
  - Undo is vanilla's own Transform step (`EditorUI::createUndoObject`), which keeps every selected object's position, rotation, flip and scale (`GameObjectCopy`). Its second argument leaves the step out of the undo list when true, although the bindings name it `addToList`. A typed value records one step. A drag makes the step when it begins and lists it when it ends, if anything changed, so the whole drag is one step.
  - During a playtest the section shows em dashes and doesn't read the selection's center, since `getGroupCenter` also re-syncs each object's start position (`GameObject::updateStartPos`).
- **Snapping:** the canvas context menu over an object ends with a fourth group, Snap to Grid and Snap to Half Grid. Each moves every selected object, as one vanilla Transform undo step. They show no keybind, since vanilla has no action for them.
  - Snap to Grid puts each object where vanilla's free-move snap would (`EditorUI::ccTouchEnded`): the object's position without its own offset in a cell (`offsetForKey`, turned and flipped with the object by `GameToolbox::getRelativeOffset`) snaps to its cell's center (`getGridSnappedPos`: the grid layer's cell size, rows counted from the ground at 90 units), and the offset goes back on. For the objects vanilla snaps that way (`isSpecialSnapObject`), `applySpecialOffset` flips the offset to the nearer side. The bindings swap that function's two point names: the first is the offset, the last the snapped point.
  - Snap to Half Grid does the same on half-cell steps: a cell's center, the middle of its sides, or its corners. A full block ends on the grid or half a block off it.
- **Common Colors**, a row that opens and closes at the end of the Colors section. It starts closed in every editor session, like the drawer's sections.
  - It lists the 10 colors the most objects in the open level use, on their Base or Detail, most used first. With Unified Colors on for the level, these are the colors it offers, as it writes them: red with its hue, saturation and brightness, black, Light Background and the player colors, red and black with or without blending. Otherwise every channel an object picked, with its HSV. Colors still on their object's default never count.
  - The list is read again when the row opens, when the selection changes and when the level's color mode does, never after a click on one, so the boxes stay where they are.
  - Each box shows its color as the editor draws it now (`GJEffectManager::activeColorForIndex`, with the HSV applied by `GameToolbox::transformColor`). A blending color has a light corner. Hovering a box names the color, with its HSV, blending, and how often the level uses it.
  - A click sets the color as every selected object's Base, or as the only color of an object whose one color is its Detail. Shift-click sets the Detail. Either is one panel undo step. The boxes sit outside the panel's menu, so InputRouter tells the panel about presses and Shift (Architecture rule 2), as it does for the sliders.
  - It shows under the "Not compatible" message too, so objects on other channels can be put on a unified color.
- **Toggle warp controls**, a new keybind setting (key 2 by default): it shows vanilla's warp control (its transform control) for the selection, or hides it, through `EditorUI::activateTransformControl`, which toggles it the way vanilla's Warp button does (read from the 2.2091 binary). The key is the editor's whenever it has the keyboard, so GD's own action on it doesn't run there.

**Move control and top bar** (requested on 28 Nov 2026; passed in game on 28 Nov 2026, with the fixes, the Tools and View menus and the rename below):

- **Four canvas controls, one at a time:** Transform (Carbon's move control, key 1), Warp (2), Rotate (3) and Scale (4), each a keybind setting and a top bar button that lights up while its control shows. Each opens on the selection and closes when pressed again, or when nothing is selected (as vanilla's do). Opening one closes the others; one of vanilla's opening some other way (its own keybinds) closes the move control. `CarbonEditor::toggleControl` switches them.
  - Vanilla's: `activateTransformControl` toggles the warp control itself. `activateRotationControl` and `activateScaleControl` only show theirs (each closes the warp control), so Carbon hides them with `deactivateRotationControl` and `deactivateScaleControl`, and closes rotate before showing scale and the other way round. The rotate control follows the selection the way vanilla's moves make it (`moveObjectCall`): Carbon sets `m_canActivateControls` and calls `activateRotationControl` again after selection changes and transforms.
- **The move control** (`MoveControl`): a red arrow along the level's X axis, a green one along Y and a square where they meet, at the selection's center (the Transform section's X and Y), turned with the camera. Dragging an arrow moves the selection along its axis; dragging the square moves it anywhere; with Shift held, by whole grid cells. A hovered or dragged handle shows in the accent. It draws on the canvas under Carbon's UI and takes presses before vanilla's controls, also while an object is armed. Each drag is one vanilla Transform undo step (`beginTransformDrag`, `dragMove`, `endTransformDrag`), and an undo pressed during it ends it first.
- **The top bar** runs across the whole top of the screen, 20 points high, with the rail below it (the first build had it right of a full-height rail). Left: pause and settings, which left the rail. Right: the four control buttons, then the editor layer controls (previous, layer, next, lock, all layers), which moved there from the canvas's top right corner. The settings panel now starts below it, the canvas below it too, and the canvas context menu never covers it. It hides with the rest of Carbon's UI.
- **Tools and View menus** (requested on 28 Nov 2026, brought forward from After the MVP), right after pause and settings on the top bar. Each opens as a dropdown below its button (in the context menu), and clicking its button again closes it.
  - **Tools** holds the commands of vanilla's Editor Commands window (its toolbox), grouped: Regroup, Build Helper, Create Loop, Create Gradient, Create Extras; Align X and Y, Distribute X and Y; Select All, Select All Left, Select All Right; New Group X and Y; Copy + Color, Paste + Color; Unlock Layers, Reset Unused, Uncheck Portals. Each runs what `EditorCommandsPopup::onCommand` runs for it (read from the 2.2091 binary): `dynamicGroupUpdate` (true for Regroup, false for Build Helper), `createLoop`, `createGradientFromSelection`, `createRockBases`, `alignObjectsOnAxis`, `alignObjects`, `selectAll`, `selectAllWithDirection`, `assignNewGroups`, `doCopyObjects(true)`, `doPasteObjects(true)`, clearing `m_lockedLayers`, `resetUnusedColorChannels` and `uncheckPortals`. The ones that work on a selection are greyed out without one, and Paste + Color without anything copied.
  - **View** lists the options of vanilla's View tab as ticks, named as vanilla's own "On" and "Off" notes name them. A click toggles one through `EditorUI::toggleViewOption` with the tag vanilla's button passes (`setupViewMenu`), and the menu stays open; `getViewButtonState` gives the ticks. Object Info is left out, since Carbon hides that label.
- **Typed layers and a lock key** (requested on 28 Nov 2026; passed in game on 28 Nov 2026):
  - The layer bar's layer number is a number field like the panel's: a click starts typing (InputRouter routes the press, as for the panel), Enter or a click elsewhere goes to the layer typed (0 to 9999), Esc cancels, and Up and Down step it. It shows "All" while every layer shows. Going to a layer does what vanilla's next and previous layer buttons do (read from the 2.2091 binary): it sets `LevelEditorLayer::m_currentLayer`, then calls `EditorUI::updateGroupIDLabel`.
  - **Toggle layer lock**, a new keybind setting (F4 by default), presses the layer bar's lock button, which locks or unlocks the layer that shows. Vanilla disables that button while all layers show, so the key then does nothing.
- **Lucide icons** (requested on 28 Nov 2026; passed in game on 28 Nov 2026): the rail, the top bar's leave (the pause menu) and settings buttons, the layer bar's lock, unlock and all layers, and the panel's scale lock use Lucide icons (`resources/icons`, ISC license in `LICENSE-lucide.txt`, which the package carries too). They are white, so `IconButton` tints them as it colored its drawn icons (`createIconSprite`); icons without an image (chevrons, search, the menus' tick) stay drawn, and a missing image falls back to its drawn shape. Geode treats each image as the high-quality one and makes the smaller ones from it, so the images are 96 pixels square (the rail's 9 points are 36 pixels at high quality; the first 24-pixel exports looked soft). Lucide's PNG downloads are black: after adding or replacing one, run `python tools/whiten-icons.py`, which turns every icon in `resources/icons` white and flags any under 72 pixels.
- **Overlap fixed after the second test:** the panel's contents scroll up past its top, and drew over the top bar. The top bar now draws above the panel, the panel's menu takes only presses inside the panel (`PanelMenu`), so a button scrolled under the top bar can't be clicked there, and tooltips stay below the top bar.
- **Crash fixed after the first test:** `EditorUI::activateScaleControl` reads the scale mode from its sender's tag (45 for the uniform scale, 46 for X and Y apart, as vanilla's ShowScale and ShowScaleXY keybinds pass it, read from the 2.2091 binary), so the Scale control crashed when Carbon passed no sender. Carbon now passes a plain node tagged 45, as that keybind does. The warp and rotate handlers never read their sender.
- `geode.node-ids` 1.24.0 is now the tested version (`mod.json` and `src/main.cpp`).
- CMake updated the bindings to `f857ef35` while building. Since `05dfd04e`, the changes are other platforms' addresses and object IDs named in inline code; nothing Carbon uses changed.

### Phase 7 — Hardening and release

1. Shortcuts: add Carbon's `keybind` settings (category `editor`): Toggle drawer (Space), Save and Play (Ctrl+Enter). Filter vanilla actions in `handleAction` as described in Architecture. *(Phase 5 added the keybind settings, with Close or disarm and the two layer keybinds; Phase 7 added the filter list, see the notes.)*
2. Esc order: close context menu, then drawer, then disarm, then vanilla pause. *(Done in Phase 5.)*
3. Test with GD's 2.2091 editor windows (Find Object, Grid Settings, Move Step, Editor Commands; all `EditorWindowPopup` subclasses) open: they must stay on top of Carbon UI and receive their clicks. *(Code for it in Phase 7, see the notes; the test in game is left.)*
4. Optional: list tabs from Editor Tab API's `getAllTabs()` as extra drawer sections so other mods' tabs are not lost. *(Built in Phase 7, see the notes.)*
5. Write `about.md` with the controls table and add a logo. Carbon stays a personal mod (see Overview), so there is no Geode Index submission. *(Left for later, as asked on 28 Nov 2026.)*

**Done when:** a full session (open, build, playtest, save, exit, reopen) produces no warnings in the Geode log and no crash.

**Status: built (28 Nov 2026), not yet tested in game.** Steps 1, 3 and 4 below build without errors and the package is installed. The checks at the end of these notes, and the full session above, are left.

**Implementation notes (28 Nov 2026):**

- **Action filter** (`InputRouter::takeVanillaAction`, step 1). The hook on `EditorUI::handleAction` drops `CreateMode`, `EditMode`, `DeleteMode`, `ViewMode` (20027–20030), `FreeMove` (20050), `Swipe` (20051) and `Spacebar` (20069), next to Phase 5's `GroupUp` and `GroupDown`, and reports them handled, so they do nothing. Read from the 2.2091 binary:
  - `Spacebar` only sets `m_spaceSwiping` (vanilla's swipe while Space is held).
  - During a playtest, `EditorUI::handleAction` passes every action but its own pause and playtest ones to `UILayer::handleAction`, which handles only the gameplay actions (10001–10032). So dropping editor actions never stops Space from jumping: that is `Player1Jump`, which still gets through.
  - `EditorPause` (20067) is taken while Carbon has something to close: it runs Close or disarm's order (context menu, a field being typed in, the drawer, the armed object), and only with nothing to close does vanilla pause. With the default keys this changes nothing, since Close or disarm (Escape) runs first and stops the key when it closes something. It matters when vanilla's pause key is bound elsewhere. Repeats and the release follow the press; vanilla tells repeats apart the same way (`CCKeyboardDispatcher::getLastRepeat`).
  - `DeselectAll` still passes through and disarms (Phase 5). Undo, redo, copy, paste, duplicate, delete, flips, rotations and moves pass through as before.
- **Editor windows** (step 3), read from the 2.2091 binary:
  - `EditorUI::toggleWindow(id)` opens window 1 (Editor Commands, `onEditorCommands`), 3 (Find Object, `onFindObject`), 4 (Grid Settings, `onGridSizeIndicator`) and 5 (Move Step, `onDpadStep`), or closes it when it is open. Only Editor Commands and Find Object have keybinds (`OpenCommandMenu`, `FindObject`). The other two open from vanilla buttons Carbon hides, so the top bar's **View menu now lists Find Object, Grid Settings and Move Step** after the view options, each ticked while open (`EditorBridge::toggleWindow`, `isWindowOpen`). They are off during a playtest. Editor Commands was in the list too until 28 Nov 2026, when it was taken out as asked: the Tools menu holds its commands.
  - **Drawing:** `EditorWindowPopup::show` sets `m_ZOrder` to 90, and `SetupTriggerPopup::show` adds the window to the running scene (no `m_scene` is set). `LevelEditorLayer::init` adds the `EditorUI` to itself at z 100, and Carbon's UI lives inside the `EditorUI`. So every window draws above all of Carbon's UI, with no change needed.
  - **Clicks:** windows register at touch priority -501 (`FLAlertLayer::registerWithTouchDispatcher`), ahead of Carbon's menus (-128, the context menu -129). `EditorWindowPopup::beginTouch` takes the presses inside the window's frame: its size at its scale around `m_windowPosition`, plus 6 points on every side. Carbon's raw mouse handling ran ahead of that, so under a window (`EditorBridge::isOverEditorWindow`, the same frame) Carbon now takes no hover, wheel, right click (Favorites, panel menus), painting or paste at the mouse. A left or right press inside a window that reaches the editor anyway does nothing on the canvas; the middle button still pans.
  - **Keys:** a window adds the newest keyboard handler, and its `keyDown` and `handleAction` pass keys and actions on to the editor unless one of its own fields has focus. `EditorBridge::isFrontmost` now counts the editor's own windows as the editor, so Carbon's keys (Space, Escape, 1 to 4, the layer keys) keep working while a window is open, as vanilla's do. A window field that is typing still has the keys: it shows as a text input delegate, which Carbon already checks.
  - The window fields Carbon reads (`m_editorUI`, `m_windowWidth`, `m_windowHeight`, `m_windowScale`, `m_windowPosition`, `m_windowID`) sit at the offsets the window's own code uses (checked with a throwaway `static_assert`).
- **Editor Tab API** (step 4) is now an optional dependency (`"required": false` in `mod.json`). Its functions are Geode event exports, so Carbon links nothing and gets empty results when it isn't loaded. It was built against 3.0.0-beta.5 first. The installed copy is 3.0.0-beta.6 since Allium came in, and `src/main.cpp` now names beta.6 as tested; its headers are the same as beta.5's. `core/ModTabs` is the only place that calls it. From Editor Tab API's source:
  - `getAllTabs()` holds vanilla's build tabs (`block` to `custom`) in the Build mode, `edit`, `delete` and `view` in the other three modes, and every tab other mods make. Mods' tab IDs carry their mod's prefix (`"name"_spr`).
  - Vanilla's build tabs are also vanilla's create bars, which the catalog reads. Tabs made with `Mode::createTab` are not added to `m_createButtonBars`, so mods' tabs were missing from the drawer.
  - The Edit tab's items are the 11 transform buttons Editor Tab API makes for it (tags 37–47, `flip-x-button` to `warp-button`), plus whatever mods add with `addItem`. The Delete tab holds its own UI, so its items are only what mods add. The View tab holds vanilla's 22 view buttons, since `setupViewMode` moves vanilla's view menu into it (the first build missed this, and its second test showed a "View Tab" section of vanilla's view buttons).
- **What the drawer shows** after Saved, read again every time it opens:
  - One section per tab other mods made, titled with the mod's name (and the tab's own name when the mod has several).
  - Then "Edit Tab", "Delete Tab" and "View Tab" sections for what mods added to those vanilla tabs. Art Importer, installed on the development PC, adds its button to the Edit tab (its DLL calls `getMode`, `getTab`, `getNode`, `addItem` and `createEditButton`), so it shows under "Edit Tab".
  - Vanilla's own buttons in those three tabs are left out, since Carbon's own UI replaces them. One kind is any button whose handler is code in GD's executable: vanilla's view buttons all call `EditorUI::onViewButton`, set by `createViewButton` (read from the 2.2091 binary), while mods' buttons call into their own DLL or Geode's. The other is the Edit tab's transform buttons: Editor Tab API makes those itself, so their handlers are in its DLL, and its tags and names give them away.
  - Objects in those tabs are ordinary object cells: arming, favorites and tooltips as usual. Search finds them by name only when the catalog has them too.
  - Every other menu item becomes a button cell. It draws the mod's own button where it sits (`NodeMirror`, which visits the hidden node in the cell's place, so it is never moved, Architecture rule 3), and a click presses it (`activate`, if it is enabled). Button cells can't be armed or made favorites. The arrow keys highlight them without arming, Enter presses a highlighted one, and a search shows them when it names their section. Their tooltip gives the button's node ID as a name ("Button" without one; `-button`, `-btn` and `-toggle` dropped) and where it came from.
  - Tabs that hold their own UI instead of items (`isItemless`) can't become cells. Carbon logs each once at info.
  - The log names the tabs the drawer found ("Drawer: other mods' editor tabs: …") on the first open and whenever they change.
- **Other mods' canvas tools** (added on 28 Nov 2026, after Allium "did nothing" in the first try; the log of that session shows the drawer had found its tab):
  - Editor Touch API (read from its source) gets every touch first and sends `TouchBegin`. Its own listener (priority 0, after Carbon's) is the only caller of `EditorUI::ccTouchBegan`: it calls it virtually, through every mod's hook on it, into its own version of vanilla's touch code, which never calls the original. So when Carbon stops a left press, no mod's hook on the editor's touches runs.
  - Allium (`alk.allium` 1.0.13, BSL-1.0, read from its source) makes a Build-mode tab of nine buttons: gift, pan, five brush toggles (line, curve, free, polygon, text), settings and finalize. A brush toggle adds a `BrushDrawer` named `alk.allium/brush-drawer` to the level's object layer, and Allium's hook on `EditorUI::ccTouchBegan` (and Moved and Ended) draws with every touch while it is there. Its toggles are `MenuItemTogglerExtra`, a `CCMenuItemSpriteExtra` whose state is private, so only that node shows that a brush is on.
  - `core/ModTabs` keeps a table of such tools by that node (`modToolHasCanvas`; Allium's is the only entry). While one is in the object layer and nothing is armed, `InputRouter` lets left presses on the canvas through (Propagate, `Gesture::None`), so they reach Allium's hook, and their moves and release follow. An armed object still places as usual. Right clicks, the middle button and Carbon's UI stay Carbon's.
  - Pressing a drawer button that turns such a tool on disarms, so the next click on the canvas draws. Pressing the same toggle again takes the tool away, and the canvas is Carbon's again.
  - Button cells no longer require the button to be in the node tree (a tab may keep the buttons of pages it isn't showing out of it), for drawing or for pressing.
- **Changed after the second test** (29 Nov 2026: Allium "works a little bit until it doesn't"; the log showed no errors, four editor sessions, and the drawer finding Allium's tab each time):
  - The drawer arms something on its own each time it opens and whenever its search changes (the best match, or the first favorite or basic block), and an armed object goes ahead of the tool. So after the drawer opened again, or its search changed or was cleared, clicks on the canvas placed objects instead of drawing.
  - Now, while a canvas tool is on, the drawer arms only what the player picks: a click on an object, Enter, the arrow keys. A picked object still goes ahead of the tool, and putting it away (Esc, clicking it again, closing the drawer) gives the canvas back to the tool.
  - Carbon no longer cancels vanilla's camera drag while a canvas tool has the canvas. Allium's own panning (its pan toggle, or its keybind held, Space by default) hands its touches to vanilla for that. Before, it did nothing, so with Allium's pan toggle on, the canvas seemed dead.
  - Ruled out: Allium's Space keybind and Carbon's drawer key. Geode sends a key's release to every keybind that saw its press, even while a text field has focus, so Allium's pan can't be left stuck on. Allium's Text brush registers as a text input target, so Carbon's keys stay quiet while it types.
  - The log now says who gets the canvas's left clicks whenever that changes: "Canvas: left clicks are Carbon's", "… go to another mod's canvas tool (an Allium brush is on)", or "… place the armed object, ahead of another mod's canvas tool".

**Still to check in game:**

- The full session in "Done when", with Editor Tab API and Art Importer installed as they are.
- **Filter:** in GD's keybind menu (Editor tab), bind Build Mode, Delete Mode, Free Move or Swipe to a spare key. In the editor, the key does nothing. Holding Space and dragging never swipes. Space still jumps in a playtest.
- **Pause key:** bind GD's pause to another key, then open the drawer and press it. The drawer closes first, and only a second press pauses.
- **Windows:** open each of the three from the View menu (and Editor Commands with its keybind, if it has one), over the panel, the drawer and the canvas:
  - The window draws above Carbon's UI and takes its clicks, wheel and right clicks.
  - Nothing of Carbon's highlights under it.
  - Space, 1 to 4 and Escape still work while it is open, except while typing in its field.
  - Escape with nothing of Carbon's open pauses, as vanilla does.
  - Ctrl+V with the mouse over a window pastes at the screen's center.
- **Tabs:** open the drawer and scroll to its end (or search "allium" or "edit"):
  - An "Allium Drawing Tool" section shows Allium's nine buttons as they look in its tab, with tooltips (Line, Curve…).
  - An "Edit Tab" section shows Art Importer's button; clicking it starts Art Importer.
  - The log line "Drawer: other mods' editor tabs: …" lists both, and no View Tab.
- **Allium:** with an object armed, click Line in the drawer. The object disarms, and dragging on the canvas draws Allium's line; Finalize turns it into objects. With the brush on, close and reopen the drawer, type a search and clear it: drawing keeps working, and nothing is armed until you pick an object. Picking one places it instead of drawing, and Esc gives the canvas back to the brush. Click Line again: clicks select and lasso as usual. The log's "Canvas:" lines follow along.
- With Editor Tab API turned off, the extra sections are gone and nothing else changes.

### Select tool and rail changes (requested on 8 Dec 2026)

Asked for on 8 Dec 2026, with four questions answered then: where the Select tool opens, how the Basic tab's number filters work, how much the Code tab helps, and which conditions an object listed twice follows. Built in three parts, each tested in game before the next starts:

1. **Rail and number drags.** *Passed in game (8 Dec 2026).*
2. **The Select window and its Basic tab**, with the query language underneath, since the Basic tab writes it. *Passed in game (8 Dec 2026).* Asked for after its test: a Camera option that moves to what a query found, or zooms to fit it. *Passed in game (8 Dec 2026).*
3. **The Code tab and saved queries.** *Built (8 Dec 2026), not yet tested in game.*

**Part 1:**

- **Rail order:** Save and Play, Playtest, Stop, Music (Save and Play and Music swapped places). In the link group, the link controls toggle now comes first, above Link and Unlink.
- **Link and Unlink** are greyed out while link controls are off (vanilla's `m_linkControlsDisabled`), so they take no click and don't flash. With link controls on they follow vanilla's enable rules, as before. GD's own link keybinds are unchanged.
- **Dragging a panel number** hides the cursor and holds it in the middle of the game window: each mouse move adds to the drag, and the cursor goes back to the middle, so the value keeps changing however far the mouse goes. On release the cursor shows again where the press began. This replaces the jump to the window's other edge (Phase 6, Transform). While a number is dragged, nothing else of Carbon's lights up under the hidden cursor.

**Checked in game (part 1, passed on 8 Dec 2026):**

- The rail shows Save and Play, Playtest, Stop, Music, then the link toggle, Link, Unlink (the link controls show only when they are on in GD's editor settings).
- With the link toggle off, Link and Unlink are grey and clicking them does nothing; with it on, they work and flash.
- Dragging any panel number (X, a layer, a hue) far to either side keeps changing it, with no cursor showing and no jump. The cursor comes back where the press began, and Shift still steps by 10. A short click still starts typing.

**The Select tool (parts 2 and 3):**

- **Opening:** a Select button on the top bar, right of View, opens a floating window in Carbon's style with two tabs, Basic and Code. It stays open while the player works: it is dragged by its title and closes with its × or Close or disarm (Esc), and the canvas and panel keep working around it.
- **Running:** Execute runs the query, with Replace (the selection becomes the matches) or Add (the matches join the selection). A run is one vanilla selection undo step, and it selects only what a marquee could (nothing on a locked layer, and only what vanilla's `canSelectObject` accepts). The window says how many objects were selected. Its Camera choice (Off, Move or Zoom) then moves the camera to what the run found, or moves and zooms to fit it; saved queries run from the top bar follow the same choice.
- **Saving:** Save keeps the query under a name, across levels and restarts (the mod's saved values). Saved queries show on the top bar right of Select, by name; those that don't fit go into a More dropdown. A click runs one with Replace, Shift-click with Add. Right-click opens a menu with Delete, Copy code and Edit code, which opens the Code tab with it (saving keeps its name).
- **Basic tab:** these filters, and only these, each ignored while empty: Group ID; Base and Detail hue, saturation and brightness; X; Y; Rotation; Scale X; Scale Y; Blending (any, yes or no); Editor layer (either of the object's two); Z layer; Enter Channel; Material. Number filters have From and To fields: one filled matches that value, both match the range. Filters combine with AND. The tab writes the query language below, so a Basic query can be saved too.
- **Code tab:** a multi-line editor (Geode's `TextInput` in multiline mode, with a monospace font) that colors keywords, names, numbers, strings and comments, underlines an error and shows its message, and suggests what can come next as the player types (tabs, object names after `tab.`, aliases, properties, IS options), accepted with Tab.

**The query language** (the request's example, with its three slips fixed: a missing comma after `AS n`, the parenthesis opening after AND, and `o.group IS no_audio_scale` read as `o IS no_audio_scale`):

```sql
SELECT outlines.thick_outline_inner_corner AS t,
       slopes.neon_outline_slope AS n,
       outlines AS o
WHERE base_color.hue = 25
  AND base_color = "red"
  AND IS blending
  AND t.group = 123
  AND (n.group = 123 OR n.group = 124)
  AND o.group != 123
  AND o IS no_audio_scale
```

- **SELECT** lists sets of objects, separated by commas, each with an optional alias (`AS`): a build tab (`outlines`), one object kind in a tab (`outlines.outline_inner_corner`), or `*` for every object in the level. A query without SELECT means `*`. Tabs are the drawer's sections, by title or Node IDs' key, singular or plural (`outline`, `outlines`, `pixel_art`, `deco`, `3d`). There is no `saved` tab: placed saved objects are ordinary objects. Object names are GDObjectNames' names in snake_case ("Outline Inner Corner" is `outline_inner_corner`); the names are unique (version 4 checked on 8 Dec 2026). The example's names are placeholders.
- **The most specific entry wins:** an object follows the conditions of the most specific entry that lists it. An object kind beats its tab, and a tab beats `*`, so in the example inner corners follow t's conditions only, and o means the other outlines. Entries equally specific both apply: the object is selected if it passes either. The result is every entry's matches together.
- **Aliases in WHERE:** a condition that names an alias applies only to that alias's objects. For other objects it drops out of its AND or OR, so `t.group = 1 OR n.group = 2` means t objects in group 1 and n objects in group 2. A condition without an alias applies to every object.
- **Operators:** `=`, `!=` (or `<>`), `<`, `<=`, `>`, `>=`, `BETWEEN a AND b`, `IN (a, b, …)`, `AND`, `OR`, `NOT` and parentheses; `IS option`, `alias IS option` and `IS NOT option`. IS is optional: `hide`, `t.hide` and `NOT hide` mean `IS hide`, `t IS hide` and `IS NOT hide`. `--` starts a comment that runs to the end of the line. Keywords work in any case, strings take single or double quotes.
- **Groups:** `group = 5` (or `groups`) is "in group 5", and `group != 5` is "not in group 5". `BETWEEN`, `IN`, `<` and `>` match an object with any group that fits.
- **Properties:** `id`, `x`, `y`, `rotation`, `scale_x`, `scale_y`, `group`; `base_color` and `detail_color` (`red`, `black`, `light_bg`, `player_1`, `player_2`, `default`, or a channel number) and their `hue`, `saturation` and `brightness` (`base_color.hue` and `base_color_hue` are the same); `editor_layer` (either of the two), `editor_layer_1`, `editor_layer_2`; `z_layer` (`b5` to `b1`, `t1` to `t4`), `z_order`; `channel`, `enter_channel`, `material`, `control_id`.
- **IS options:** every tick box in the panel (`dont_fade`, `dont_enter`, `no_touch`, `hide`, `no_effects`, `high_detail`, `no_glow`, `no_particles`, `no_audio_scale`, `scale_stick`, `group_parent`, `area_parent`, `dont_boost_x`, `dont_boost_y`, `single_ptouch`, `passable`, `non_stick_x`, `non_stick_y`, `extra_sticky`, `extended_collision`, `center_effect`, `ice_block`, `grip_slope`), plus `blending`.
- **Either color, unless one is named** (changed on 8 Dec 2026, after part 3's first test): `blending`, `color`, `hue`, `saturation` and `brightness` without a color mean either of the object's colors, as groups do (one matching is enough, and `!=` needs neither to match). `base_color IS blending` and `detail_color IS blending` (or `base_color.blending`) name one; so do `base_color.hue` and `detail_color = red`. An alias can lead: `t.base_color IS blending`. The Basic tab's Blending filter means either color now; its hue, saturation and brightness rows stay the Base's and the Detail's.
- **Numbers** match as the panel rounds them: X, Y and rotation to 0.01, scale to 0.001, hue to whole degrees, saturation and brightness to 0.01.

**Part 2 notes (8 Dec 2026):**

- **The engine** is `src/query`, with no GD code in it, so it builds and runs outside the game: `Syntax` reads the text (tokens, then SELECT's entries and WHERE's conditions), `Query` looks the names up against a catalog of the build tabs and object names (`CarbonEditor::queryCatalog`, saved objects left out) and evaluates objects, and `BasicQuery` turns the Basic tab's filters into a query. Its tests, `tests/query_test.cpp` (150 checks: errors, the request's example, aliases, groups, colors, layers, rounding, the Basic tab's code), build with clang-cl outside the mod (the file's first lines give the command) and pass. The engine runs a three-entry query on 100,000 objects in under 2 ms.
- **Decided while building:**
  - A value an object doesn't have is unknown, as SQL's NULL: a trigger's colors, Channel on objects that can't be ordered, Control ID on objects that aren't triggers. Neither `=` nor `!=` selects such an object, and NOT keeps it unknown, so `detail_color.hue != 0` only finds objects with a Detail.
  - For groups and `editor_layer`, one matching value is enough, and `!=`, NOT BETWEEN and NOT IN need none to match.
  - `editor_layer` reads an editor layer 2 of 0 as none, as vanilla's `LevelEditorLayer::validGroup` does (read from the 2.2091 binary).
  - Without AS, an entry goes by its last name, as in SQL: `SELECT outlines WHERE outlines.group = 1`. An alias can't be a property or option name, and a name two entries go by is refused where it's used.
  - More spellings: `main` and `main_color` for the Base (the request's word), `sat` and `bright`, `object_id`, `layer`, and `base_color.blending` for `blending`.
  - Errors say what is wrong and how to write it, and suggest the closest name (by edits, or the shortest name that contains what was typed). The request's three slips get errors of their own.
- **What a run selects** (`EditorBridge::runQuery`): every object of the level that matches and that a marquee could select: on the editor layer shown (`validGroup`), on no locked layer (`isLayerLocked`, for both layers), and let through by vanilla's select filter (`canSelectObject`). Matches that fail those are only counted, and the window says how many are on hidden or locked layers. A run that matches nothing leaves the selection as it was. Otherwise `selectMany` replaces or adds, which is one vanilla selection undo step with vanilla's marquee sound. Each run logs a "Select:" line with the query, the counts and the time.
- **The window** (`ui/select/SelectWindow`), 210 points wide: a title bar with Basic, Code (greyed out until part 3) and a cross; the filters in two columns (the right one under Base and Detail headings, with Blending as Any, Yes and No); a row of Z layer buttons (B5 to T4, any of them); a status line; Replace and Add, Clear and Execute. It opens centered under the top bar, is dragged by its title bar inside the screen (below the top bar, right of the rail), and keeps its place and its Replace or Add between sessions (saved values `select-window-left`, `select-window-top`, `select-add`). It draws above the panel and the drawer and below the context menu, and steps aside during a playtest and while Carbon's UI is hidden.
- **Its fields** are the panel's number fields: a drag changes them (with the hidden cursor), a click starts typing, Enter, Esc, Up and Down work as in the panel, and confirming an empty field clears the filter (`NumberField`'s `onClear`). A drag from an empty field starts at the filter's usual value (scale and saturation at 1).
- **Input:** a press on the window never reaches what is under it. The panel's and drawer's menus skip presses the window covers, and so does the drawer's search field, which takes touches ahead of every menu (`CoverableInput`, a Geode `TextInput` subclass). Hover, the wheel and right clicks do nothing under it. Esc closes, in order: the context menu, a field being typed in (panel, layer, window), the window, the drawer, the armed object.

**Checked in game (part 2, passed on 8 Dec 2026):**

- Select on the top bar, right of View, opens and closes the window and lights up while it's open. The window shows Basic lit and Code grey.
- Group ID 5 and Execute selects every object in group 5; From and To make a range; X, Rotation, Scale, Editor layer, Enter Channel and Material filter the same way; the Z layer buttons and Blending narrow it; the hue, saturation and brightness filters match what the panel shows for Unified Colors objects.
- Replace replaces the selection, Add adds to it, and one undo takes back one Execute. Nothing matching changes nothing and says so.
- Viewing one editor layer or locking one, the status line counts the matches it couldn't select.
- The title bar drags the window, it stays on the screen, and its place survives a restart.
- Clicks, the wheel and right clicks on the window never reach the panel, the drawer, its search field or the canvas under it.
- Its fields drag (with the hidden cursor), type, clear when emptied, and take Enter, Esc, Up and Down.
- Esc closes the window (after cancelling a field being typed in). During a playtest it steps aside and comes back after.
- The Geode log shows a "Select:" line per Execute and no warnings.

**The Camera option** (asked for on 8 Dec 2026, after part 2's test; passed in game on 8 Dec 2026):

- A Camera row under the Z layer buttons: **Off**, **Move** or **Zoom**, kept between sessions (saved value `select-camera`). After a run that finds something, Move puts what it found in the middle of the free canvas at the zoom in use, and Zoom also zooms so all of it fits. Zoom zooms out as far as that takes and in no closer than 100%, or the zoom already in use when that is closer, so one small object doesn't fill the screen. A run that finds nothing leaves the camera alone. With Add, the camera goes to what the run found, not to the whole selection.
- **Where it frames** (`Shell::framingArea`): the canvas as it is once the panel shows (it slides in for any selection), above the drawer when that is open, and, where the Select window covers the canvas, the side of the window (left, right, below or above) that fits the found objects' shape best. A side narrower than 40 points isn't used. The objects end up 14 points or more inside that area.
- **What it frames** (`EditorBridge::boundsOf`): the box around the objects' pictures and positions. Objects sit in batch nodes at the object layer's origin, so their boxes are in the level already.
- **Moving the camera** (`EditorBridge::glideCamera`): the zoom goes through vanilla's `EditorUI::updateZoom`, which zooms around the screen's center, keeps the camera in the level (`constrainGameLayerPosition(-100, -100)`) and rescales vanilla's canvas controls to match, then Carbon's pan puts the objects in place. Vanilla's zoom buttons keep the zoom from 0.1 to 10, in steps of 0.1 (read from the 2.2091 binary: `zoomIn`, `zoomOut`, `updateZoom`), and so does Carbon. The camera glides there in 0.3 s, easing out, with the zoom changing by the same factor each frame. It first works out where vanilla will let the camera stop (going there and back before anything draws), so the glide ends exactly there. Panning or zooming during the glide, or a playtest starting, stops it where it is.

**Checked in game (the Camera option, passed on 8 Dec 2026):**

- With Camera on Move, Execute centers what was found in the free canvas and keeps the zoom; on Zoom, it also fits it in view, zooming out for a big set and in to 100% for a small one (no closer than the zoom in use if that was closer); on Off, the camera stays.
- With the window in the middle of the screen, what was found lands beside it, not under it; with the panel sliding in, not under the panel; with the drawer open, above it.
- The glide is smooth, and wheel zooming or a middle-button pan during it takes over at once.
- A query that finds nothing doesn't move the camera, and the choice survives a restart.

**Part 3 notes (8 Dec 2026):**

- **The Code tab's editor** (`ui/select/CodeEditor`) is Geode's `TextInput` in multiline mode, without wrapping or a character filter, up to 8,000 characters, filling the Basic tab's place. Opening the Code tab with nothing in it fills it with the Basic tab's query.
  - **Colors:** `query::highlight` reads the text leniently: a string missing its quote runs to the end of its line, and an unknown character is a symbol. It sorts every piece as a keyword, property, option, name, number, string, comment or symbol, and the editor gives each letter its color (`theme::code…`) through the label's `setCharColor`. Geode's field sends its change event once its label holds the new text, so the colors are set right after each change.
  - **Errors:** the query is checked 0.35 s after the last change, so errors don't flash while typing. The first error is underlined in red, and the status line says "Line L, column C:" and the message. Execute and Save check at once.
  - **Keys:** the field's own (arrows, Home and End, Shift to select, Ctrl+A, C, X, pasting, a right click for Geode's text menu). InputRouter adds Tab (a tab character, which Geode's label draws four spaces wide, or the suggestion), Ctrl+Enter (Execute), Ctrl+Space (suggestions) and Esc: the list first, then typing, then the window. The wheel scrolls it three lines a notch.
  - **Fixed after the first test (8 Dec 2026):** the caret didn't show at the start of a line, since Geode's field clips at its edge and the text started right on it; the text now starts a point in. Tab typed two spaces; it types a tab now.
- **Suggestions** (`query::suggest`, the list is `ui/select/SuggestionList`):
  - **What it offers:** tabs after SELECT or a comma, a tab's objects after its dot, AS and WHERE after an entry; where a condition starts, the aliases, properties, options, IS and NOT; after `alias.`, the properties and options; after `base_color.` or `detail_color.`, hue, saturation, brightness and blending; options after IS; color names or Z layers in a color's or `z_layer`'s comparison, BETWEEN or IN; and AND, OR, BETWEEN, IN, NOT and IS after a condition.
  - **Order:** names that start with what's typed first, shorter first, then (from two letters on) names that contain it; eight at most.
  - **When it shows:** once something is typed, right after a dot or IS, or on Ctrl+Space. The list sits under the word (above its line near the window's bottom). Up and Down move its highlight, Tab, Enter or a click take one, and Esc closes it. After one is taken, it waits for the next change.
  - **Clicking a row** leaves the keyboard with the editor (`CoverableInput::setPassThrough`).
- **Saving:** Save turns the status line into a field for the name. Enter or Save again keeps the query, and Esc gives up. A query that doesn't compile isn't kept. A name already used (in any case) replaces that query where it is. They live in the saved values `saved-query-names` and `saved-query-codes` (`data/SavedQueries`), saved at once.
- **Edit code** opens the Code tab with the query, and the status line says which. Save then fills in its name, so Enter keeps it (another name saves a copy).
- **The top bar** has a button per saved query right of Select, in the order they were saved, their names cut at 18 characters.
  - **Overflow:** those that don't fit go into "+N", whose rows run them and open the same right-click menu.
  - **Running:** a click runs a query with Replace and Shift-click with Add (InputRouter tells the top bar whether Shift was down when the button went down), with the window's Camera choice. A note under the button says what it did for 2.5 s, and the window's status line says it too.
  - **The right-click menu** has Edit code, Copy code (to the clipboard) and Delete. Context menu rows can now carry rows of their own for a right click (`ContextMenu::Item::rightClick`).
- **Font:** the editor uses Inter. Windows comes with Cascadia Mono, but its copy is under Microsoft's terms; Cascadia's and JetBrains Mono's open-licensed (OFL) copies are on GitHub, so a monospace font waits until downloading one is approved.
- The engine's tests (`tests/query_test.cpp`) now cover the colors, the suggestions, error positions and either-color conditions too: 223 checks, all passing.

**Still to check in game (part 3):**

- The Code tab opens with the Basic tab's query, colored: keywords orange, properties blue, options purple, numbers green, strings tan, comments grey.
- Typing `SELECT out` offers outlines; `outlines.` lists its objects; `WHERE o.gr` offers group; `IS ` lists options; `base_color = r` offers red. Up and Down, Tab, Enter and a click take one; Esc closes the list; Ctrl+Space opens it.
- A mistake (`WHERE grup = 1`) gets a red underline and "Line 2, column 7: 'grup' isn't a property. Did you mean group?" shortly after typing stops; fixing it clears both.
- Tab writes two spaces, Ctrl+Enter executes, the wheel scrolls, right click opens the text menu, and copy and paste work.
- Save asks for a name; Enter keeps it and its button shows right of Select; a broken query isn't saved; the same name replaces the old one.
- On the top bar: a click runs a query (with the Camera choice), Shift-click adds, and a note says what happened. Right click: Edit code opens it in the Code tab and Save keeps its name; Copy code copies it; Delete removes its button. With many saved queries, "+N" lists the rest, and right-clicking a row there opens the same menu.
- The saved queries survive a restart.
- After the fixes: the caret shows at the start of every line; Tab types a tab; `blending` finds objects with either color blending, `base_color IS blending` only the Base's, and `base_color IS ` suggests only blending.

### After the MVP

- Per-trigger panel UIs, starting with the most used: Move, Color, Alpha, Toggle, Spawn, Rotate, Pulse. Use RobTop's editor guide for each property and drive values through the vanilla popup's `valueChanged(property, value)` so undo stays vanilla.
- Selection tool (replacing the delete tab): filters by ID, group, color and layer. *(Planned as the Select tool since 8 Dec 2026, see above.)*
- View tool (replacing the view tab): the toggles vanilla keeps in its view tab.
- Moving objects: Blender-style drag sliders for X, Y, rotation and scale, with step buttons. *(The Transform section does this since 28 Nov 2026, Phase 6; step buttons are left.)*
- Zoom to cursor, accent selection tint.

## Spike results

Run in game on 26 Nov 2026 with the spike build (keys F5–F9 in the editor). Results come from the Geode log and in-game checks. The spike code was deleted afterwards. It is still in commit `c388ed4` (`src/spikes/Spikes.cpp`), where Phase 2 can reuse the Save and Play call and the font sizing.

| Spike | Result |
|---|---|
| Input | **Pass.** Editor Touch API's `TouchBegin` arrives for left, right and middle clicks on the canvas, and `getButton()` reports the right button. Geode's `MouseInputEvent` also reports all three, so the fallback path works too. Clicks that never reach the canvas show up only as a `MouseInputEvent`. |
| Hidden modes | **Pass.** Mode numbers, from the mode buttons' tags: Delete = 1, Build = 2, Edit = 3, View = 4. With the whole bottom toolbar hidden, `toggleMode(m_buildModeBtn)` plus `m_selectedObjectIndex = 1` places a block on every canvas click, and `toggleMode(m_editModeBtn)` selects again. `m_toolbarHeight` is 92 pt. Three clicks with the toolbar hidden logged a mouse press but no `TouchBegin`, most likely inside that bottom strip, so Phase 2 step 3 is needed. |
| Save and Play | **Pass.** `EditorPauseLayer::create(m_editorLayer)`, added to the scene invisibly, then `onSaveAndPlay(nullptr)`, saves and opens the level in play mode. Tested three times; the scene always switched. No fallback needed. |
| Font | **Pass at 1080p and 1440p; the size table stands.** At 4.38 px/pt (a 2490 × 1401 window, close to the 2560 × 1440 target), every size is crisp. At 3.25 px/pt (≈1080p), 4.5 pt is clean and 3.8 pt readable. At 2.50 px/pt (a 1424 × 801 window), 3.8 pt breaks up ("Small" reads "Smal"), because the 64 px atlas is shrunk about 6.7× with no mipmaps. If small windows matter later, generate the font nearer its display size. Tested only at texture quality High. |

### Phase 0 findings

- **Exact dependency pins are impossible.** Geode v6 rejects any dependency version in `mod.json` that is not `>=` or `*` (`ModMetadataImpl.cpp`). `mod.json` requires `>=` the tested versions, and `src/main.cpp` logs a warning at load when a different version is loaded. This replaces "Pin exact versions in `mod.json`" in the risk table.
- **Toolchain:** CMake 4.4, clang-cl 23 (LLVM), Ninja 1.13, Geode CLI 4.0.2, SDK 6.0.0. The build installs the mod into GD automatically. The bindings it fetched are at commit `5e85a108`, the same commit this plan was read from.
- **Fonts:** Geode converts each TTF at size 64 into SD/HD/UHD variants (16/32/64 px), so one em is 16 pt at every texture quality. Inter's line height is 1.21 em.
- **`EditorPauseLayer::create` is inline on Windows.** It can be called (the bindings ship its body) but not hooked.
- **The editor switches mode right after it opens.** Every open logged a `toggleMode` to Build inside `init`, then another to Edit straight after `init` returned, probably restoring the last-used mode. Phase 1 step 6 has to force Edit mode after that, not inside `init`.
- **Editor Tab API rebuilds the build tabs** when installed, as it is on the development PC. `build-tabs-menu` becomes an `alpha::editor_tabs::TabMenu`, and every bar is an `alpha::editor_tabs::EditorTab`: `block-tab-bar`, `outline-tab-bar`, `slope-tab-bar`, `hazard-tab-bar`, `3d-tab-bar`, `portal-tab-bar`, `monster-tab-bar`, `pixel-tab-bar`, `collectible-tab-bar`, `icon-tab-bar`, `deco-tab-bar`, `sawblade-tab-bar`, `trigger-tab-bar`, `custom-tab-bar`, `edit-tab-bar`, `delete-tab-bar`, `view-tab-bar`. Phases 2 and 4 must work with and without it.
- **EditorUI's direct children** (Node IDs 1.24.0-beta.1 with Editor Tab API 3.0.0-beta.5): `object-info-label`, `background-sprite`, `position-slider`, `zoom-menu`, `spacer-line-left`, `spacer-line-right`, `layer-locked-sprite`, `toolbar-categories-menu`, `toolbar-toggles-menu`, `undo-menu`, `playback-menu`, `playtest-menu`, `link-menu`, `delete-category-menu`, `zoom-label`, `dpad-move-node`, `settings-menu`, `show-ui-menu`, `layer-menu`, `editor-buttons-menu`, `lock-layer-menu`, `build-tabs-menu`, then the tab bars above. This is the starting point for Phase 2's hide table.
- **No dependency version warnings:** the loaded dependency versions match the tested ones.

## Technical reference

Everything below was read from the 2.2091 bindings at `geode-sdk/bindings` commit `5e85a108` (26 Nov 2026) and Geode commit `ddeaa7cf` (v6.0.0). Functions marked `win inline` in the bindings are inlined on Windows: they can be called (Geode provides them) but not hooked.

### EditorUI

| Need | Function or member |
|---|---|
| Touch entry points | `ccTouchBegan`, `ccTouchMoved`, `ccTouchEnded`, `ccTouchCancelled` (virtual) |
| Keyboard actions | `virtual bool handleAction(int action, bool down, double timestamp)`, `handleEditorAction(...)`, `keyDown`, `keyUp` |
| Wheel | `virtual bool scrollWheel(float y, float x)` |
| Select | `selectObject(GameObject*, bool ignoreFilter)`, `selectObjects(CCArray*, bool ignoreFilter)`, `selectObjectsInRect(CCRect)` (inline), `canSelectObject(GameObject*)` |
| Deselect | `deselectAll()`, `deselectObject(GameObject*)`, `onDeselectAll(CCObject*)` |
| Current selection | `m_selectedObject`, `m_selectedObjects`, `getSelectedObjects()` |
| Cycle stacked objects | `getCycledObject(CCArray* objects, bool dontSkipSelected)`, `m_cycledObjectIndex`; per object `GameObject::m_cycleIndex` |
| Camera | `moveGamelayer(CCPoint offset)`, `constrainGameLayerPosition()`, `updateSlider()`, `centerCameraOnPoint(CCPoint)`, `updateZoom(float)`; 2.209 pan inertia: `updatePanDecay(float)`, `m_panVelocityX/Y`, `m_panDecayActive` |
| Modes (hidden) | `toggleMode(CCObject*)` (the sender's tag is the mode), `m_selectedMode` (1 = delete, 2 = build, 3 = edit, 4 = view), `m_selectedObjectIndex` (armed object ID), `onCreateButton(CCObject*)`; mode buttons `m_deleteModeBtn`, `m_buildModeBtn`, `m_editModeBtn`, `m_viewModeBtn` |
| Place | `createObject(int id, CCPoint)`, `onCreateObject(int id)`, `getGridSnappedPos(CCPoint)`, `m_swipeEnabled`, `m_swipeActive` |
| Clipboard | `onCopy`, `onPaste`, `onDuplicate`, `pasteObjects(std::string, bool withColor, bool noUndo)`, `repositionObjectsToCenter(CCArray*, CCPoint, bool absolute)`, `GameManager::m_editorClipboard` |
| Context menu actions | `onGoToLayer`, `onCopyState` (Copy Values), `onPasteState`, `onPasteColor` |
| Edit popups | `m_editObjectBtn`, `m_editGroupBtn`, `m_editSpecialBtn`, `m_editHSVBtn`, `editGroup(CCObject*)`, `editObjectSpecial(int)` |
| Playtest and music | `onPlaytest`, `onStopPlaytest`, `playtestStopped()`, `onPlayback`, `m_playtestBtn`, `m_playtestStopBtn`, `m_playtestPauseBtn` |
| Link controls | `onGroupSticky` (link), `onUngroupSticky` (unlink), `m_linkBtn`, `m_unlinkBtn`, `m_enableLinkBtn` |
| Layers | `m_layerPrevBtn`, `m_layerNextBtn`, `m_goToBaseBtn`, `m_currentLayerLabel`, `onLockLayer`, `onGoToBaseLayer` |
| UI refresh points to re-hide after | `updateButtons()`, `showUI(bool)`, `updateCreateMenu(bool)`, `toggleMode`, `playtestStopped()`, `resetUI()` |
| Create bars for the catalog | `m_createButtonBars` (CCArray of `EditButtonBar`, each with `m_buttonArray` of `CreateMenuItem` holding `m_objectID`), `getCreateBtn(int id, int bg)` |
| Pause menu | `onPause`, `onSettings`; `EditorPauseLayer::create(LevelEditorLayer*)`, `onSaveAndPlay`, `onSave`, `saveLevel()` |

### LevelEditorLayer and GameObject

| Need | Function or member |
|---|---|
| Hit testing | `objectAtPosition(CCPoint)`, `objectsAtPosition(CCPoint)`, `objectsInRect(CCRect, bool ignoreGroups)` |
| World layer | `m_objectLayer` (convert screen to world with `convertToNodeSpace`) |
| Layers | `m_currentLayer`, `isLayerLocked(int)` (inline), `m_lockedLayers` |
| Playtest state | `m_playbackMode`, `onPlaytest()`, `onStopPlaytest()` |
| Object fields for the panel | `m_objectID`, `m_groups`, `m_groupCount`, `addToGroup(int)`, `removeFromGroup(int)`, `m_editorLayer`, `m_editorLayer2`, `m_zLayer`, `m_zOrder`, `m_baseColor`, `m_detailColor`, `m_isHighDetail`, `m_isDontFade`, `m_isDontEnter`, `m_hasNoGlow`, `m_isNoTouch`, `m_isPassable`, `m_isHide`, `m_isTrigger`, `m_classType` |
| Vanilla edit popups | `SetGroupIDLayer::create(GameObject*, CCArray*)` with `onAddGroup`, `onRemoveFromGroup`, `onZLayer`; `SetupTriggerPopup::valueChanged(int property, float value)`, `updateValue`, `getValue` |
| 2.209 editor windows | `EditorWindowPopup` subclasses: `EditorCommandsPopup`, `FindObjectPopup`, `GridSettingsLayer`, `MoveStepPopup`; `EditorUI::toggleWindow(int)` |

### Vanilla editor action IDs to filter

From the `GJActionID` enum in the bindings' `Enums.hpp`; handled by `EditorUI::handleAction`.

| Action | ID | Carbon |
|---|---|---|
| `DeselectAll` | 20006 | Pass through, also disarm |
| `CreateMode`, `EditMode`, `DeleteMode`, `ViewMode` | 20027–20030 | Drop |
| `FreeMove` | 20050 | Drop |
| `Swipe` | 20051 | Drop |
| `EditorPause` | 20067 | Drop while Carbon has something to close |
| `Spacebar` (swipe modifier) | 20069 | Drop; Space belongs to the drawer |
| Undo, Redo, Copy, Paste, Duplicate, DeleteSelected, FlipX/Y, Rotate…, Move… | 20001–20005, 20035–20048, 20095–20110 | Pass through |

### Geode v6 APIs

- **Mouse and keys:** `geode::MouseInputEvent` (`MouseInputData::Button::Left/Right/Middle/Button4/Button5`), `MouseMoveEvent`, `ScrollWheelEvent`, `KeyboardInputEvent`, `geode::cocos::getMousePos()`, all in `Geode/utils/Keyboard.hpp`.
- **Listening:** `node->addEventListener(Event(), callback)` ties a listener to a node's life; return `ListenerResult::Stop` to swallow.
- **Keybind settings:** `"type": "keybind"`, `"category": "editor"`, read with `listenForKeybindSettingPresses` or `KeybindSettingPressedEventV3`. See the settings docs.
- **UI:** `geode::Label` (replaces `CCLabelBMFont`), `geode::TextInput` (rewritten in v6: `unfocus()`, `setAlignment`, callbacks instead of a delegate), `NineSlice`, `ScrollLayer`, `Scrollbar`, `Toggler`, `Button`, `SliderNode`, `Popup`, `WindowResizeEvent`.
- **Files:** `asp::fs` replaces `std::filesystem`; `getSaveDir()` returns `asp::fs::Path`.
- Migration notes for anything copied from v5 examples: migrate-v6 in the Geode docs.

### Node IDs Carbon keeps

`music-playback-button`, `playtest-button`, `stop-playtest-button`, `link-button`, `unlink-button`, `enable-link-button`, `prev-layer-button`, `next-layer-button`, `layer-index-label`, `lock-layer-button`, `all-layers-button`, `settings-button`, `pause-button`.

Carbon hides these too and draws its own buttons that activate them, so vanilla's enable rules and states keep working. Every other child of `EditorUI` is hidden, including `toolbar-categories-menu`, `toolbar-toggles-menu`, `editor-buttons-menu`, `build-tabs-menu`, `edit-tab-bar`, `delete-category-menu`, `view-tab-bar`, `undo-menu`, `zoom-menu`, `dpad-move-node` and `position-slider`.

## Risks and testing

The biggest risk is building on three beta dependencies that change almost daily; the second is vanilla quietly re-showing hidden UI. Both are contained by the single-bridge and single-router rules.

| Risk | Effect if it happens | Mitigation |
|---|---|---|
| Editor Touch API or Alpha's UI Pack changes or breaks (both beta, updated within the last week) | Input stops working after a dependency update | Require `>=` the tested versions (Geode rejects exact pins) and log a warning at load when a different version is loaded; keep all input behind `InputRouter`; fallback is direct `EditorUI::ccTouch*` hooks |
| Vanilla shows a hidden node again | Vanilla buttons reappear over Carbon UI | Vanilla nodes live in one invisible container, so their own visibility doesn't matter (Phase 2); the fallback re-hides after every known refresh point |
| A GD or Geode update changes member names or signatures | Compile errors or crashes | Only `EditorBridge` touches vanilla; rebuild against new bindings and fix one file |
| Small text looks soft | Panel and drawer look unprofessional | Phase 0 font spike; raise sizes before building screens |
| Object-name download fails (offline, GitHub down) | Search finds nothing by name | Use the cached file, fall back to IDs, and ask Alphalaneous for permission to bundle the CSV |
| Save and Play through a hidden pause layer fails | Button does nothing or crashes | Phase 0 spike; fallback saves and opens `PlayLayer` directly |
| Driving vanilla edit popups headlessly misbehaves | Group or layer edits lose undo | Fallback writes fields directly and records its own undo step |
| Players rely on Space for vanilla swipe | Confusion after installing | State it in `about.md`; Space is listed in Carbon's keybinds and can be rebound |
| 2.209 editor windows open under Carbon UI | Windows cannot be clicked | Read from the binary in Phase 7: windows sit in the running scene at z 90, above the editor layer that holds Carbon's UI, and take their presses first; Carbon leaves the mouse under them alone. Still to test in game |
| Code reused from Tinker or Silly API without its notices | License violation | Carbon is GPL-3; keep the original copyright notices in every copied file |

### Test checklist for every release

- [ ] Open and close the editor 5 times in a row with no crash or leaked nodes (DevTools tree is clean after exit).
- [ ] On a large level (50,000+ objects): marquee over 5,000 objects, scroll the full drawer, pan across the whole level; frame rate stays at the game's cap.
- [ ] Every context-menu item, then undo and redo it.
- [ ] Locked editor layers are never selected by click, marquee or click-cycling.
- [ ] Playtest from the start and from a start position; stop, pause; Carbon input is inactive during playtest.
- [ ] Window resize, fullscreen toggle and texture reload: Carbon UI rebuilds in the right place.
- [ ] GD's own keybind menu: rebinding Undo or Delete still works with Carbon on.
- [ ] With `enabled` off: the vanilla editor is unchanged.
- [ ] With Editor Tab API, Node IDs and DevTools loaded together: no errors in the Geode log.

## Open questions

Eight questions were answered on 26 Nov 2026 and one on 28 Nov 2026; they are now part of the plan. One remains, and it blocks nothing.

### Still open

- **Bundling object names.** Ask Alphalaneous whether `objects.csv` may ship inside Carbon so search works offline on first launch. Until then Carbon downloads it at runtime. This only matters if the file would go into the public repo or a build shared with others.

### Answered

- **Developer name and mod ID** (28 Nov 2026): the developer is Inspire and the mod ID `inspire.carbon-editor`, replacing the placeholder `yourname.carbon-editor`. Geode keeps each mod's settings and saved data under its ID, so Carbon's saved data was copied from the old ID's folder to the new one, and the old `.geode` was taken out of GD's mods folder so both don't load. Changing the ID again would reset them.

| Question | Answer | Where the plan changed |
|---|---|---|
| Paint-place gesture | MB1 + drag while armed, no Shift | Spec table, Phase 5 |
| Right click on empty space | A menu with only Paste, pasting at the cursor | Spec table, Architecture, Phase 3 |
| Click on empty space | Deselects when nothing is armed; places when armed | Spec table |
| Lasso shape | Rectangle | Phase 1, After the MVP |
| Favorites and Saved | Two sections: Favorites first; Saved at the end, where vanilla's custom tab sat | Phase 4, Phase 5, layout wireframe |
| License | GPL-3.0, recommended default | Phase 0, Dependencies, Risks |
| Keyboard nudge in the MVP | Stays on, with no setting to turn it off | Decisions |
| Release | A personal mod, not submitted to the Geode Index (it rejects mods that are mostly AI-written) | Overview, Phase 7 |

**Why GPL-3.0:** Tinker and Silly API, the two closest open-source editor mods, are GPL-3, so this choice lets Carbon reuse their code legally, as long as their copyright notices stay in copied files. In return, anyone who reuses Carbon's code must publish theirs under GPL-3 too. MIT is the usual alternative if you want no conditions on reuse, but then no Tinker or Silly API code can be copied in.

## Sources

Repositories were cloned and read at their latest commit on 26 Nov 2026; index data comes from the Geode index API the same day.

- geode-sdk/geode: v6.0.0 changelog and headers (`Keyboard.hpp`, `ui/*`)
- geode-sdk/bindings: 2.2091 `GeometryDash.bro` and `Enums.hpp`
- geode-sdk/docs: migrate-v6, events, settings, resources, C++ tools, SDK
- geode-sdk/NodeIDs: `src/EditorUI.cpp`
- Geode index API: editor, API and developer-tagged mods for 2.2091 on Windows
- Tinker and its source
- Editor Touch API and its source
- Alpha's UI Pack, Alpha's Geode Utils, Editor Tab API, GDObjectNames
- Silly API
- Custom Keybinds
- Lasso Select, Smooth Editor Panning, Editor Hotbar
- RobTop's Geometry Dash Editor Guide: opened (200 pages, created 15 Apr 2025); its text could not be extracted, so no trigger details in this plan come from it
- Inter typeface: SIL Open Font License 1.1
- The Carbon Editor design doc, screenshots and mockup
