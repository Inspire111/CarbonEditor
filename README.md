# Carbon Editor

A [Geode](https://geode-sdk.org) mod for Geometry Dash 2.2091 (Windows) that replaces the mobile-first level editor UI with a mode-less, keyboard-and-mouse editor inspired by desktop creative tools like DaVinci Resolve and Blender.

> **Status:** early development (Phases 0–4 of 7 done). The new mouse controls and the right-click menu work, and vanilla's UI is replaced by Carbon's left rail and layer bar. Object search, with names downloaded from [GDObjectNames](https://github.com/Alphalaneous/GDObjectNames), is built and waits for the item drawer, which is next.

Carbon is a personal project and isn't published on the Geode Index, so you build it from source.

## Planned MVP

- **No modes.** Arming an item in the drawer decides what the left mouse button does: select when nothing is armed, place when something is. Dragging while armed places one object per grid cell, no Shift needed.
- **Mouse controls.** Middle-drag pans, drag from empty space draws a marquee, Shift adds to the selection, clicking the selected object again cycles through stacked objects.
- **Item drawer.** Space opens a searchable drawer with every object, favorites and saved objects.
- **Right-click menu.** Copy, paste at cursor, duplicate, copy/paste state and color, go to layer.
- **Settings panel.** A right-side panel for the selection's groups, layers, colors and trigger settings.
- **Stripped UI.** Vanilla buttons are hidden, not removed, so GD's own logic and undo keep working.
- **Escape hatch.** A setting turns Carbon off and gives you the vanilla editor back.

See [PLAN.md](PLAN.md) for the full spec and build plan.

## Requirements

- Geometry Dash 2.2091 on Windows
- Geode 6.0.0
- [Node IDs](https://geode-sdk.org/mods/geode.node-ids), [Editor Touch API](https://geode-sdk.org/mods/alphalaneous.editor-touch-api) and [Alpha's UI Pack](https://geode-sdk.org/mods/alphalaneous.alphas-ui-pack), installed automatically as dependencies
- Not compatible with Tinker or Lasso Select

## Building

You need CMake 3.29+, LLVM (clang), Ninja, the Visual Studio 2022 Build Tools (for the Windows SDK) and the [Geode CLI](https://docs.geode-sdk.org/getting-started/geode-cli) 4.0.0+ with the Geode SDK 6.0.0 installed.

```powershell
cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

The build installs the mod into your GD mods folder (set by `geode config setup`).

## License

GPL-3.0
