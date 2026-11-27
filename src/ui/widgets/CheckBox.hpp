#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <string>

namespace carbon {
    // A tick box with a label. It is a menu item, so the CCMenu holding it handles its clicks; its
    // owner feeds it hover and decides what a click does. Mixed is for a selection where only some
    // objects have the option on.
    class CheckBox : public cocos2d::CCMenuItem {
    public:
        enum class State { Off, On, Mixed };

        static CheckBox* create(std::string const& text, std::function<void()> onClick);

        void setState(State state);
        void setHovered(bool hovered);

        void setEnabled(bool enabled) override;
        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(std::string const& text, std::function<void()> onClick);
        void redraw();

        cocos2d::CCDrawNode* m_drawing = nullptr;
        geode::Label* m_label = nullptr;
        std::function<void()> m_onClick;
        State m_state = State::Off;
        bool m_hovered = false;
    };
}
