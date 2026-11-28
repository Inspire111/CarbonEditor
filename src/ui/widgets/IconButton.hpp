#pragma once

#include "ui/Icons.hpp"

#include <Geode/Geode.hpp>

#include <functional>

namespace carbon {
    // A square button with one icon. It is a menu item, so the CCMenu holding it handles its
    // touches. "Active" tints it (accent by default) to show a state that is on.
    class IconButton : public cocos2d::CCMenuItem {
    public:
        static IconButton* create(Icon icon, float size, std::function<void()> onClick);

        void setIcon(Icon icon);
        // The icon's drawing box (theme::iconSize until set), for buttons smaller than the rail's.
        void setIconSize(float size);
        void setActive(bool active);
        void setActiveColor(cocos2d::ccColor3B color);
        // Flash the button in the accent color on each click, for actions that show no other
        // result on the button itself.
        void setPulseOnClick(bool pulse) { m_pulseOnClick = pulse; }

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(Icon icon, float size, std::function<void()> onClick);
        void redraw();
        // Makes the icon's image again after the icon or its size changed.
        void updateSprite();
        void update(float dt) override;

        cocos2d::CCDrawNode* m_drawing = nullptr;
        cocos2d::CCSprite* m_sprite = nullptr;  // the icon's image, tinted; null for drawn icons
        bool m_pulseOnClick = false;
        float m_pulse = 0.f;  // 1 right after a click, fading to 0
        Icon m_icon = Icon::Play;
        float m_size = 0.f;
        float m_iconSize = 0.f;
        bool m_active = false;
        cocos2d::ccColor3B m_activeColor;
        std::function<void()> m_onClick;
    };
}
