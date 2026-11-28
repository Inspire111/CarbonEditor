#pragma once

#include "core/ObjectState.hpp"
#include "core/UnifiedColors.hpp"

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

        // Transform, in the panel's whole units. X and Y are the selection's center, in hundredths
        // of a level unit. During a playtest none is read: triggers move the objects, and the
        // panel only shows then.
        struct Transform {
            std::optional<int> x;
            std::optional<int> y;
            std::optional<int> rotation;  // hundredths of a degree, -180 to 180
            std::optional<int> scaleX;    // thousandths
            std::optional<int> scaleY;
            bool operator==(Transform const&) const = default;
        };
        Transform transform;

        // Groups, in the order they first appear in the selection.
        struct Group {
            int id = 0;
            std::size_t holders = 0;  // selected objects in the group
            std::size_t parents = 0;  // selected objects that are its parent
            bool operator==(Group const&) const = default;
        };
        std::vector<Group> groups;
        int groupIDOffset = 0;  // the level's, where Next Free starts

        // Layers. zLayer and zOrder are what the objects draw with, their default or their own.
        std::optional<int> editorLayer;
        std::optional<int> editorLayer2;
        std::optional<int> zLayer;
        bool zLayerDefault = false;    // every selected object draws on its default Z layer
        std::size_t zLayerFixed = 0;   // selected objects whose Z layer vanilla never changes
        std::optional<int> zOrder;

        // Flow Control. Channel is over the selected triggers that can be ordered, Control ID over
        // the selected triggers.
        std::size_t orderable = 0;
        std::optional<int> channel;
        std::optional<int> enterChannel;
        std::optional<int> material;
        std::size_t triggers = 0;
        std::optional<int> controlID;
        // How many selected objects have each tick box on, by ObjectFlag. The trigger-only options
        // are over the selected triggers.
        std::array<std::size_t, kObjectFlagCount> flags{};

        // Colors, over the selected objects whose color can change.
        struct Color {
            std::size_t changeable = 0;
            std::optional<int> channel;
            std::size_t defaults = 0;  // of those, how many use their default channel
            std::size_t hsv = 0;       // and how many have an HSV adjustment

            // Unified Colors: how many are on each pick (unified::Kind), and how many blend.
            std::size_t unset = 0;
            std::size_t red = 0;
            std::size_t black = 0;
            std::size_t player1 = 0;
            std::size_t player2 = 0;
            std::size_t lightBG = 0;
            std::size_t other = 0;
            std::size_t blending = 0;
            // The slider values every color on red or still unset shares, where they do.
            std::optional<int> hue;
            std::optional<int> saturation;
            std::optional<int> brightness;

            std::size_t fixed() const { return player1 + player2 + lightBG; }
            std::optional<int> slider(unified::Slider which) const;

            bool operator==(Color const&) const = default;
        };
        Color base;
        Color detail;
        Color const& color(ColorPart part) const { return part == ColorPart::Base ? base : detail; }
        // Selected objects with a color on a channel Unified Colors doesn't use.
        std::size_t otherColors = 0;
        // How the open level takes Unified Colors; the panel sets it.
        UnifiedColors::State unified = UnifiedColors::State::Off;

        // Whether vanilla's color popup would open for the selection.
        bool canEditColors = false;

        bool playtesting = false;

        bool operator==(SelectionSummary const&) const = default;
    };

    SelectionSummary summarize(EditorBridge& bridge);
}
