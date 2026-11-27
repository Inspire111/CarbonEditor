#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace carbon {
    // What the settings panel edits on one object (PLAN.md, Phase 6). EditorBridge reads it and
    // writes it through vanilla's own logic, and a panel undo step holds one from before the edit
    // and one from after it.
    struct ObjectState {
        std::vector<int> groups;        // in the object's own order, which vanilla keeps
        std::vector<int> parentGroups;  // the groups the object is the parent of, a subset of groups
        int editorLayer = 0;
        int editorLayer2 = 0;
        int zLayer = 0;  // the object's own ZLayer value; 0 draws it on its default layer
        int zOrder = 0;  // its own Z order; 0 uses its default

        bool operator==(ObjectState const&) const = default;
    };

    // The object options vanilla's Extra popups set, in the order the panel lists them.
    enum class ObjectOption {
        DontFade,
        DontEnter,
        NoEffects,
        GroupParent,
        AreaParent,
        HighDetail,
        NoGlow,
        NoTouch,
        Passable,
        Hide,
        NonStickX,
        NonStickY,
        ExtraSticky,
        IceBlock,
        GripSlope,
        ScaleStick,
        DontBoostX,
        DontBoostY,
        NoParticles,
        NoAudioScale,
        ExtendedCollision,
        Count,
    };
    constexpr std::size_t kObjectOptionCount = static_cast<std::size_t>(ObjectOption::Count);

    // One of an object's two colors.
    struct ObjectColor {
        bool changeable = false;  // the player may pick its channel (vanilla's canChange checks)
        int channel = 0;          // the channel it uses now: its own, or its default
        bool isDefault = true;    // it uses its default channel
        bool hsv = false;         // it has an HSV adjustment
    };

    // What the panel shows about one object.
    struct ObjectFacts {
        int objectID = 0;
        bool trigger = false;
        ObjectState state;
        int zLayer = 0;            // the layer it draws on: its own, or its default
        int zOrder = 0;            // the same for its Z order
        bool zLayerFixed = false;  // vanilla never changes its Z layer
        ObjectColor base;
        ObjectColor detail;
        std::array<bool, kObjectOptionCount> options{};
    };
}
