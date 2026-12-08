# Carbon Editor

A Windows-only Geode mod that replaces Geometry Dash's level editor UI with a mode-less, keyboard-and-mouse editor.

**The full spec and build plan is [PLAN.md](PLAN.md). Read it before starting any work.**

**Status:** Phases 0–6 done (26 Nov 2026). The changes requested after Phase 6's test also passed in game (27 Nov 2026, PLAN.md Phase 6). So did Unified Colors (27 Nov 2026, PLAN.md Phase 6). So did Transform, snapping and Common Colors (28 Nov 2026, PLAN.md Phase 6). So did the move control, the top bar and its Tools and View menus (28 Nov 2026, PLAN.md Phase 6). So did typed layers and the layer lock key (28 Nov 2026, PLAN.md Phase 6). So did the Lucide icons (28 Nov 2026, PLAN.md Phase 6). Phase 7 (hardening and release) is built (28 Nov 2026): the vanilla action filter, the editor windows, and Editor Tab API's tabs as drawer sections. Its in-game test is left (PLAN.md Phase 7, "Still to check in game"), and `about.md` and the logo are left for later. The Select tool and rail changes were asked for on 8 Dec 2026 (PLAN.md, "Select tool and rail changes", which holds the query language's spec), in three parts: part 1 (rail order, link buttons, number drags) passed in game (8 Dec 2026); so did part 2 (the Select window, its Basic tab and the query engine in `src/query`). So did its Camera option (move or zoom to what a query found). Part 3 (the Code tab, suggestions and saved queries on the top bar) is built and its in-game test is left.

Carbon is a personal mod. It won't be submitted to the Geode Index, which rejects mods that are mostly AI-written, so don't add index-submission steps.

## Targets

- Geode SDK **6.0.0**, Geometry Dash **2.2091**, **Windows only**
- GD install: `C:\Program Files (x86)\Steam\steamapps\common\Geometry Dash`

## Build

```powershell
cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

The build packages the mod and installs the `.geode` into GD's mods folder, so a GD restart picks it up. Close GD before building.

- **Bindings** (the authority for GD signatures), available after configure: `build/_deps/bindings-src/bindings/2.2091/GeometryDash.bro`. Inline bodies are in `.../2.2091/inline/`.
- **Dependency headers:** `build/geode-deps/<mod-id>/`, included as `<mod-id/Header.hpp>`.
- **Geode SDK headers:** `%GEODE_SDK%\loader\include\Geode`.
- **Game logs** (read these to check in-game results): `<GD install>\geode\logs\`, newest file.

## How to work

- Build **one phase at a time** (PLAN.md, "Implementation phases"). Don't start the next phase until the current one passes its "Done when" checks. Those checks run in game, so the user has to try them. Ask them to, and don't mark a phase done on your own.
- Phase 0's spike results and findings (PLAN.md, "Spike results") shape Phases 1–4. Check them before starting a phase.
- Record each phase's in-game results in PLAN.md, the way Phase 0 did.
- **The bindings are the authority.** Before using any GD function or member, confirm its signature in `geode-sdk/bindings` for 2.2091 (the copy the Geode SDK installs, under `%GEODE_SDK%`). PLAN.md names functions; the bindings decide. Functions marked `win inline` can be called but not hooked.
- For Geode v6 APIs, check the SDK headers. Examples written for v5 often don't work on v6 (see migrate-v6).

## Architecture rules (do not break)

1. **One bridge to vanilla.** Only `EditorBridge` calls `EditorUI` / `LevelEditorLayer` functions.
2. **One input router.** All mouse and keyboard input goes through `InputRouter`. UI widgets never read raw input.
3. **Hide, never delete, vanilla UI.** Vanilla stays in Edit mode (3) when nothing is armed and in Build mode (2) when an item is armed.
4. Every Carbon hook must respect the `enabled` setting (read once when the editor opens). With it off, the vanilla editor runs untouched.
5. All colors, sizes and font names live in `Theme.hpp`.

## Conventions

- **Editor Touch API listeners** use priority -1000, so they run before the API's own listeners (priority 0), which hand left clicks to vanilla. Return `ListenerResult::Stop` for touches Carbon owns.
- **Vanilla mode numbers** (`m_selectedMode`): 1 delete, 2 build, 3 edit, 4 view.
- **Selection changes** go through `EditorBridge`, which records vanilla's selection undo step, plays vanilla's selection sound and refreshes the editor's buttons and info label.
- **Include paths** are relative to `src/` (`#include "core/EditorBridge.hpp"`).

## Dependencies

Tested versions: `geode.node-ids` 1.24.0, `alphalaneous.editor-touch-api` 1.0.0-beta.4, `alphalaneous.alphas-ui-pack` 1.5.0-beta.2. Geode rejects exact pins in `mod.json` (only `>=` or `*`), so `mod.json` requires `>=` these, and `src/main.cpp` logs a warning when a different version is loaded. Update both when you test against a new version. Incompatible: `alphalaneous.tinker`, `undefined0.lasso-select`.

Optional: `alphalaneous.editortab_api` 3.0.0-beta.6 (`"required": false`, `mod.json` asks for `>=v3.0.0-beta.5`), whose functions are Geode event exports, so Carbon links nothing and works without it. Only `src/core/ModTabs.cpp` calls it. The build fetches its headers into `build/geode-deps` like the others. `core/ModTabs` also lists other mods' canvas tools that need the canvas's left clicks (Allium's brushes so far).

## Licensing

Carbon is GPL-3.0. Code copied from Tinker or Silly API (GPL-3) must keep its original copyright notices. Never vendor code or data from Editor Touch API, Alpha's UI Pack, Editor Tab API or GDObjectNames, since they have no license. Use them only as mod dependencies or downloads.

## Open items

- None. The developer is Inspire and the mod ID `inspire.carbon-editor` (since 28 Nov 2026; it was the placeholder `yourname.carbon-editor`). Changing the ID again would reset Carbon's saved favorites and settings.
