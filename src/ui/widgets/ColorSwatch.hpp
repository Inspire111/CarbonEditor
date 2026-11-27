#pragma once

#include <Geode/Geode.hpp>

#include <functional>

namespace carbon {
    // A box filled with one color: the Colors section's red and black bases. It is a menu item, so
    // the CCMenu holding it handles its clicks; its owner feeds it hover. The picked one has the
    // accent outline (PLAN.md, palette: active toggle).
    class ColorSwatch : public cocos2d::CCMenuItem {
    public:
        static ColorSwatch* create(cocos2d::ccColor3B fill, std::function<void()> onClick);

        void setFill(cocos2d::ccColor3B fill);
        void setPicked(bool picked);
        void setHovered(bool hovered);

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(cocos2d::ccColor3B fill, std::function<void()> onClick);
        void redraw();

        cocos2d::CCDrawNode* m_drawing = nullptr;
        std::function<void()> m_onClick;
        cocos2d::ccColor3B m_fill{};
        bool m_picked = false;
        bool m_hovered = false;
    };
}
