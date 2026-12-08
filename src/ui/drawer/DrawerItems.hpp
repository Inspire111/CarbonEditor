#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <cstddef>
#include <string>

namespace carbon {
    class Drawer;

    // Draws another node in its own box, scaled to fit and centered, without moving it: the drawer
    // shows other mods' buttons this way, while the buttons stay in their own tabs (hidden with
    // vanilla's UI) and keep working there (PLAN.md, Architecture rule 3). It draws the node as
    // it looks at the time (a toggle's state too), and nothing while the node itself is hidden.
    class NodeMirror : public cocos2d::CCNode {
    public:
        static NodeMirror* create(cocos2d::CCNode* target, float size);
        void visit() override;

    private:
        geode::Ref<cocos2d::CCNode> m_target;
    };

    // One object in the drawer: vanilla's build-tab button for it, with Carbon's hover, armed and
    // favorite marks drawn over it. A menu item, so the drawer's CCMenu handles its clicks.
    class ObjectCell : public cocos2d::CCMenuItem {
    public:
        // icon is vanilla's button picture; null draws the object ID instead.
        static ObjectCell* create(Drawer* owner, int objectID, cocos2d::CCNode* icon);
        // A button another mod put in an editor tab (core/ModTabs): the cell shows it as it looks
        // there, and clicking the cell presses it. name and note are for the tooltip.
        static ObjectCell* createButton(Drawer* owner, cocos2d::CCMenuItem* button, std::string name, std::string note);

        // 0 for a button, which can't be armed or made a favorite.
        int objectID() const { return m_objectID; }
        bool isButton() const { return m_button != nullptr; }
        cocos2d::CCMenuItem* button() const { return m_button.data(); }
        std::string const& buttonName() const { return m_buttonName; }
        std::string const& buttonNote() const { return m_buttonNote; }

        void setHovered(bool hovered);
        void setArmed(bool armed);
        void setFavorite(bool favorite);
        // The arrow keys' highlight, which Enter arms.
        void setHighlighted(bool highlighted);

        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(Drawer* owner, int objectID, cocos2d::CCNode* icon);
        void redraw();

        Drawer* m_owner = nullptr;  // the drawer holding this cell, which outlives it
        int m_objectID = 0;
        geode::Ref<cocos2d::CCMenuItem> m_button;  // another mod's button, for a button cell
        std::string m_buttonName;
        std::string m_buttonNote;
        cocos2d::CCDrawNode* m_overlay = nullptr;
        bool m_hovered = false;
        bool m_armed = false;
        bool m_favorite = false;
        bool m_highlighted = false;
    };

    // A section's title row: a chevron, the title and how many objects it holds. Clicking it
    // collapses or expands the section, except while searching.
    class SectionHeader : public cocos2d::CCMenuItem {
    public:
        static SectionHeader* create(Drawer* owner, std::size_t section, std::string const& title);

        void setWidth(float width);
        void setCount(std::size_t count);
        // Collapsible headers show a chevron; expanded points it down.
        void setState(bool collapsible, bool expanded);
        void setHovered(bool hovered);

        void selected() override;
        void unselected() override;
        void activate() override;

    private:
        bool init(Drawer* owner, std::size_t section, std::string const& title);
        void redraw();

        Drawer* m_owner = nullptr;  // the drawer holding this header, which outlives it
        std::size_t m_section = 0;
        cocos2d::CCDrawNode* m_drawing = nullptr;
        geode::Label* m_title = nullptr;
        geode::Label* m_count = nullptr;
        std::size_t m_countValue = static_cast<std::size_t>(-1);
        bool m_collapsible = true;
        bool m_expanded = true;
        bool m_hovered = false;
    };
}
