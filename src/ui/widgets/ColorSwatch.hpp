#pragma once

#include <Geode/Geode.hpp>

#include <functional>

namespace carbon {
    // A box filled with one color: the Colors section's red and black bases, and Common Colors. It
    // is a menu item, so a CCMenu holding it handles its clicks; its owner feeds it hover. The
    // picked one has the accent outline (PLAN.md, palette: active toggle). Common Colors' boxes sit
    // outside any menu, since a click there needs Shift (PLAN.md, Architecture rule 2): InputRouter
    // tells the panel, which shows the press with setPressed.
    class ColorSwatch : public cocos2d::CCMenuItem {
    public:
        // A size of zero is the base boxes' size.
        static ColorSwatch* create(cocos2d::ccColor3B fill, std::function<void()> onClick, cocos2d::CCSize size = {0.f, 0.f});

        void setFill(cocos2d::ccColor3B fill);
        void setPicked(bool picked);
        void setHovered(bool hovered);
        // A blending color gets a light corner: blending adds its color to what is behind it, so
        // black with blending shows nothing at all.
        void setBlending(bool blending);
        void setPressed(bool pressed);

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(cocos2d::ccColor3B fill, std::function<void()> onClick, cocos2d::CCSize size);
        void redraw();

        cocos2d::CCDrawNode* m_drawing = nullptr;
        std::function<void()> m_onClick;
        cocos2d::ccColor3B m_fill{};
        bool m_picked = false;
        bool m_hovered = false;
        bool m_blending = false;
    };
}
