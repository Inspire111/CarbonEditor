#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace carbon {
    // The object options the panel shows as tick boxes: the ones in Flow Control, then Visual
    // Options, then Gameplay Options, in the order the panel lists them. All are vanilla's Extra
    // popup's toggles.
    enum class ObjectFlag {
        // Flow Control
        DontFade,
        DontEnter,
        NoTouch,
        Hide,
        // Visual Options
        NoEffects,
        HighDetail,
        NoGlow,
        NoParticles,
        NoAudioScale,
        ScaleStick,
        // Gameplay Options
        GroupParent,
        AreaParent,
        DontBoostX,
        DontBoostY,
        SinglePTouch,  // triggers only
        Passable,
        NonStickX,
        NonStickY,
        ExtraSticky,
        ExtendedCollision,
        CenterEffect,  // triggers only
        IceBlock,
        GripSlope,
        Count,
    };
    constexpr std::size_t kObjectFlagCount = static_cast<std::size_t>(ObjectFlag::Count);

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
        // Flow Control. Channel is only kept for triggers that can be ordered, and Control ID only
        // for triggers; other objects keep 0.
        int channel = 0;
        int enterChannel = 0;
        int material = 0;
        int controlID = 0;
        // The tick-box options, by ObjectFlag. The trigger-only ones stay off on other objects.
        std::array<bool, kObjectFlagCount> flags{};

        bool operator==(ObjectState const&) const = default;
    };

    // The number values the panel edits on objects.
    enum class ObjectValue {
        EditorLayer,
        EditorLayer2,
        ZOrder,
        Channel,
        EnterChannel,
        Material,
        ControlID,
    };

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
        bool orderable = false;    // a trigger with a channel (vanilla's canBeOrdered)
        bool hasControlID = false; // a trigger, which has a Control ID
        ObjectState state;
        int zLayer = 0;            // the layer it draws on: its own, or its default
        int zOrder = 0;            // the same for its Z order
        bool zLayerFixed = false;  // vanilla never changes its Z layer
        ObjectColor base;
        ObjectColor detail;
    };
}
