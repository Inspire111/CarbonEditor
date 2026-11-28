#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <string>

namespace carbon {
    // A button with a text label. It is a menu item, so the CCMenu holding it handles its touches;
    // its owner feeds it hover. "Active" marks the option that is chosen now, in accentSoft.
    class TextButton : public cocos2d::CCMenuItem {
    public:
        // A width of 0 fits the text.
        static TextButton* create(std::string const& text, std::function<void()> onClick, float width = 0.f);

        // The width that fits the text, padding included.
        float naturalWidth() const;
        void setWidth(float width);
        void setHovered(bool hovered);
        void setActive(bool active);
        // Runs when the button is pressed, before the click (which comes on release).
        void setOnPress(std::function<void()> onPress) { m_onPress = std::move(onPress); }

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(std::string const& text, std::function<void()> onClick, float width);
        void redraw();

        cocos2d::CCDrawNode* m_background = nullptr;
        geode::Label* m_label = nullptr;
        std::function<void()> m_onClick;
        std::function<void()> m_onPress;
        bool m_hovered = false;
        bool m_active = false;
    };
}
