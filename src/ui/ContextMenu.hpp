#pragma once

#include "core/EditorBridge.hpp"

#include <Geode/Geode.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace carbon {
    class ContextMenuRow;

    // The right-click menu. On the canvas (PLAN.md, Phase 3) it holds every edit action over an
    // object, in four groups (the last snaps to the grid), and only Paste over empty space; the
    // settings panel opens it with rows of its own. Each row shows its keybind on the right. InputRouter opens and closes it
    // and feeds it the mouse position for hover.
    class ContextMenu : public cocos2d::CCNode {
    public:
        struct Item {
            std::string text;
            std::string shortcut;
            std::function<bool()> enabled;  // asked every frame while the menu is open
            std::function<void()> run;
            bool endsGroup = false;         // a divider follows the row
        };

        static ContextMenu* create(EditorBridge& bridge);

        // The part of the screen the canvas menu may cover (in points), so it never opens over
        // the panel.
        void setArea(cocos2d::CCRect const& area) { m_area = area; }
        // The canvas menu, with a corner at screenPoint (in points, not rotated with the camera).
        // worldPoint is the same point in the level, where Paste centers what it pastes.
        void openEditMenu(cocos2d::CCPoint screenPoint, cocos2d::CCPoint worldPoint, bool onObject);
        // A menu of these rows. anywhere: it may cover the panel, which opens it.
        void open(cocos2d::CCPoint screenPoint, std::vector<Item> items, bool anywhere);
        void close();
        bool isOpen() const { return m_open; }
        bool contains(cocos2d::CCPoint screenPoint);

        // Highlights the row under this screen point.
        void hover(cocos2d::CCPoint screenPoint);
        // Runs every frame: keeps rows enabled as their items allow, and closes the menu when the
        // selection changes or a playtest starts.
        void refresh();

        // Runs a row's item and closes the menu. Called by the rows.
        void runItem(std::size_t index);

    private:
        explicit ContextMenu(EditorBridge& bridge);
        bool init() override;
        void raiseTouchPriority();
        void build();

        EditorBridge& m_bridge;
        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        // Made again on each open, never on close: the row being clicked closes the menu.
        std::vector<Item> m_items;
        std::vector<ContextMenuRow*> m_rows;
        std::vector<cocos2d::CCLayerColor*> m_dividers;

        bool m_open = false;
        cocos2d::CCRect m_area;  // empty until the shell lays it out: the whole screen
        EditorBridge::SelectionStamp m_selection;
    };
}
