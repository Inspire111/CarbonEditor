# Carbon Editor

A Windows-only Geode mod that replaces Geometry Dash's level editor UI with a mode-less, keyboard-and-mouse editor.

**The full spec and build plan is [PLAN.md](PLAN.md). Read it before starting any work.**

## Targets

- Geode SDK **6.0.0**, Geometry Dash **2.2091**, **Windows only**
- Build: CMake + Ninja + clang (LLVM), via the Geode CLI (`geode build`)
- GD install: `C:\Program Files (x86)\Steam\steamapps\common\Geometry Dash`

## How to work

- Build **one phase at a time** (PLAN.md, "Implementation phases"). Don't start the next phase until the current one passes its "Done when" checks. Those checks run in game, so the user has to try them. Ask them to, and don't mark a phase done on your own.
- Record Phase 0 spike results in the "Spike results" table in PLAN.md.
- **The bindings are the authority.** Before using any GD function or member, confirm its signature in `geode-sdk/bindings` for 2.2091 (the copy the Geode SDK installs, under `%GEODE_SDK%`). PLAN.md names functions; the bindings decide. Functions marked `win inline` can be called but not hooked.
- For Geode v6 APIs, check the SDK headers. Examples written for v5 often don't work on v6 (see migrate-v6).

## Architecture rules (do not break)

1. **One bridge to vanilla.** Only `EditorBridge` calls `EditorUI` / `LevelEditorLayer` functions.
2. **One input router.** All mouse and keyboard input goes through `InputRouter`. UI widgets never read raw input.
3. **Hide, never delete, vanilla UI.** Vanilla stays in Edit mode (3) when nothing is armed and in Build mode (2) when an item is armed.
4. Every Carbon hook must respect the `enabled` setting (read once when the editor opens). With it off, the vanilla editor runs untouched.
5. All colors, sizes and font names live in `Theme.hpp`.

## Dependencies

Pin exact versions in `mod.json`: `geode.node-ids` 1.24.0-beta.1, `alphalaneous.editor-touch-api` 1.0.0-beta.4, `alphalaneous.alphas-ui-pack` 1.5.0-beta.2. Incompatible: `alphalaneous.tinker`, `undefined0.lasso-select`.

## Licensing

Carbon is GPL-3.0. Code copied from Tinker or Silly API (GPL-3) must keep its original copyright notices. Never vendor code or data from Editor Touch API, Alpha's UI Pack or GDObjectNames, since they have no license. Use them only as mod dependencies or downloads.

## Open items

- Mod ID: use `yourname.carbon-editor` until the developer name is decided. Changing it after release resets players' data.
