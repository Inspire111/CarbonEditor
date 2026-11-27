#pragma once

#include <Geode/Geode.hpp>

#include <optional>
#include <vector>

namespace carbon {
    // A horizontal track for one hue, saturation or brightness value, drawn as the colors it runs
    // through, with a knob at the value. It takes no clicks of its own: InputRouter tells its owner
    // when it is pressed and dragged (PLAN.md, Architecture rule 2).
    class ColorSlider : public cocos2d::CCNode {
    public:
        static ColorSlider* create(float width);

        // The colors the track runs through from left to right, evenly spread (two at least).
        void setGradient(std::vector<cocos2d::ccColor3B> colors);
        // Where the knob is, from 0 at the left end to 1 at the right. None hides it, for objects
        // whose values differ.
        void setFraction(std::optional<float> fraction);
        void setEnabled(bool enabled);
        bool isEnabled() const { return m_enabled; }
        void setHovered(bool hovered);

        // The fraction of the track a screen x falls at, 0 to 1.
        float fractionAt(float screenX);

    private:
        bool init(float width);
        void redraw();
        float inset() const;

        cocos2d::CCDrawNode* m_drawing = nullptr;
        std::vector<cocos2d::ccColor3B> m_colors;
        std::optional<float> m_fraction;
        bool m_enabled = true;
        bool m_hovered = false;
    };
}
