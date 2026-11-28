#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <string>

namespace carbon {
    // A row that opens and closes what is below it: a chevron (right while closed, down while
    // open) and a title, like the drawer's section headers. It is a menu item, so the CCMenu holding
    // it handles its clicks; its owner feeds it hover.
    class Disclosure : public cocos2d::CCMenuItem {
    public:
        static Disclosure* create(std::string const& title, float width, std::function<void()> onClick);

        void setOpen(bool open);
        void setHovered(bool hovered);

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(std::string const& title, float width, std::function<void()> onClick);
        void redraw();

        cocos2d::CCDrawNode* m_drawing = nullptr;
        geode::Label* m_title = nullptr;
        std::function<void()> m_onClick;
        bool m_open = false;
        bool m_hovered = false;
    };
}
