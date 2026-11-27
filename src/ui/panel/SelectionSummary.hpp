#pragma once

#include "core/ObjectState.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace carbon {
    class EditorBridge;

    // The selection as the settings panel shows it (PLAN.md, Phase 6, step 7): a value where
    // every selected object agrees, and none where they differ, which the panel shows as an em
    // dash. Two summaries compare equal when the panel would look the same.
    struct SelectionSummary {
        std::size_t count = 0;  // selected objects

        // With nothing selected.
        std::string levelName;
        int levelObjects = 0;

        // Object
        std::optional<int> objectID;
        bool anyTrigger = false;

        // Groups, in the order they first appear in the selection.
        struct Group {
            int id = 0;
            std::size_t holders = 0;  // selected objects in the group
            std::size_t parents = 0;  // selected objects that are its parent
            bool operator==(Group const&) const = default;
        };
        std::vector<Group> groups;

        // Layers. zLayer and zOrder are what the objects draw with, their default or their own.
        std::optional<int> editorLayer;
        std::optional<int> editorLayer2;
        std::optional<int> zLayer;
        bool zLayerDefault = false;    // every selected object draws on its default Z layer
        std::size_t zLayerFixed = 0;   // selected objects whose Z layer vanilla never changes
        std::optional<int> zOrder;

        // Colors, over the selected objects whose color can change.
        struct Color {
            std::size_t changeable = 0;
            std::optional<int> channel;
            std::size_t defaults = 0;  // of those, how many use their default channel
            std::size_t hsv = 0;       // and how many have an HSV adjustment
            bool operator==(Color const&) const = default;
        };
        Color base;
        Color detail;

        // How many selected objects have each option on.
        std::array<std::size_t, kObjectOptionCount> options{};

        // Which of vanilla's popups would open for the selection.
        bool canEditObject = false;
        bool canEditSpecial = false;
        bool canEditColors = false;

        bool playtesting = false;

        bool operator==(SelectionSummary const&) const = default;
    };

    SelectionSummary summarize(EditorBridge& bridge);
}
