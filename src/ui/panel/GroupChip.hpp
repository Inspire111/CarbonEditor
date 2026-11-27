#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

namespace carbon {
    class Panel;

    // One group in the panel's Groups section: its ID and a cross that removes it. Clicking the
    // rest of the chip makes the object the group's parent, drawn in the accent. The whole chip is
    // a menu item, so the panel's CCMenu handles its clicks; the panel decides from the hover point
    // InputRouter gave it whether a click landed on the cross.
    class GroupChip : public cocos2d::CCMenuItem {
    public:
        // partial: only some selected objects are in the group. parent: a selected object is the
        // group's parent.
        static GroupChip* create(Panel* owner, int group, bool partial, bool parent);

        int group() const { return m_group; }
        bool isPartial() const { return m_partial; }
        bool isParent() const { return m_parent; }
        // The cross, in the chip's own space.
        cocos2d::CCRect crossRect() const;
        void setHover(bool overChip, bool overCross);

        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(Panel* owner, int group, bool partial, bool parent);
        void redraw();

        Panel* m_owner = nullptr;  // the panel holding this chip, which outlives it
        int m_group = 0;
        bool m_partial = false;
        bool m_parent = false;
        bool m_overChip = false;
        bool m_overCross = false;
        cocos2d::CCDrawNode* m_drawing = nullptr;
        geode::Label* m_label = nullptr;
    };
}
