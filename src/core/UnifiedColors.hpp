#pragma once

#include "core/ObjectState.hpp"

#include <cstdint>

namespace carbon {
    class EditorBridge;

    // Unified Colors (PLAN.md, Phase 6 changes): every color comes from four channels the level
    // keeps fixed, plus the object's own HSV adjustment, so the player never manages channels.
    // Channel 1 is pure red, 2 red with blending, 3 black and 4 black with blending. GD multiplies
    // saturation and brightness, and red has both at full, so on red hue, saturation and brightness
    // give any color exactly. Black stays black (it has no brightness to multiply), so it takes no
    // HSV. Light Background and the two player colors are GD's own channels, as they are.
    namespace unified {
        constexpr int kRed = 1;
        constexpr int kRedBlending = 2;
        constexpr int kBlack = 3;
        constexpr int kBlackBlending = 4;
        constexpr int kPlayer1 = 1005;
        constexpr int kPlayer2 = 1006;
        constexpr int kLightBG = 1007;

        struct RGB {
            std::uint8_t r = 255;
            std::uint8_t g = 255;
            std::uint8_t b = 255;
            bool operator==(RGB const&) const = default;
        };

        // The four channels, as Unified Colors sets them in every level it uses.
        struct Channel {
            int id;
            RGB color;
            bool blending;
        };
        constexpr Channel kChannels[] = {
            {kRed, {255, 0, 0}, false},
            {kRedBlending, {255, 0, 0}, true},
            {kBlack, {0, 0, 0}, false},
            {kBlackBlending, {0, 0, 0}, true},
        };

        // What a color is under Unified Colors. Unset: still on the object's own default, with
        // nothing picked yet. Other: a channel Unified Colors doesn't use.
        enum class Kind { Unset, Red, Black, Player1, Player2, LightBG, Other };
        Kind kindOf(ObjectColor const& color);
        // Channels 2 and 4.
        bool isBlending(int channel);

        // The sliders, in the panel's whole units: hue in degrees, saturation and brightness in
        // hundredths.
        enum class Slider { Hue, Saturation, Brightness };
        constexpr Slider kSliders[] = {Slider::Hue, Slider::Saturation, Slider::Brightness};
        struct Sliders {
            int hue = 0;
            int saturation = 100;
            int brightness = 100;
            bool operator==(Sliders const&) const = default;
        };
        struct Range {
            int min;
            int max;
        };
        Range range(Slider slider);
        int get(Sliders const& sliders, Slider slider);
        void set(Sliders& sliders, Slider slider, int value);

        // What red with this HSV adjustment shows, as slider values. GD's absolute saturation and
        // brightness add to red's full ones, so they read as the same multiplier.
        Sliders slidersOf(ColorState const& state);
        // The color red with these slider values shows, as GD draws it (GameToolbox::transformColor).
        RGB colorOf(Sliders const& sliders);

        // Edits. Each takes a color as it is and returns it changed; one it doesn't apply to comes
        // back as it was.
        // Red with these values, as plain multipliers. A color with nothing picked moves onto red.
        ColorState withSliders(ObjectColor const& color, Sliders const& sliders);
        // The red or black base, keeping blending. Black drops the HSV, which it can't show.
        ColorState pickRed(ObjectColor const& color);
        ColorState pickBlack(ObjectColor const& color);
        // Blending on or off, keeping the base. A color with nothing picked moves onto red.
        ColorState withBlending(ObjectColor const& color, bool on);
        // Light Background or a player color, plain. Taking it away again leaves plain red.
        ColorState pickFixed(ObjectColor const& color, int channel);
        ColorState dropFixed(ObjectColor const& color);
    }

    // Keeps channels 1 to 4 of the open level as Unified Colors needs them, for one editor session.
    // Only EditorBridge touches the level.
    class UnifiedColors {
    public:
        enum class State {
            Off,         // the setting is off, so colors work the default way
            Active,      // channels 1 to 4 are set up and kept that way
            NeedsSetup,  // the level already uses channels 1 to 4 for something else
        };

        // Reads the setting, which takes effect when the editor opens, like Use Carbon Editor.
        explicit UnifiedColors(EditorBridge& bridge);

        // When the editor is ready: sets up a level that doesn't use channels 1 to 4 yet, and
        // leaves one that does as it is.
        void start();
        State state() const { return m_state; }
        // Sets channels 1 to 4 up in a level that used them (the panel's button, after it asked).
        void setUp();
        // Every frame: puts back a channel something changed (vanilla's color popups, the level's
        // color settings), once no popup is open over the editor.
        void enforce();

    private:
        bool isSetUp(unified::Channel const& channel) const;
        void write(unified::Channel const& channel);

        EditorBridge& m_bridge;
        bool m_enabled;
        State m_state = State::Off;
    };
}
