#pragma once

#include "core/EditorBridge.hpp"

#include <Geode/Geode.hpp>

#include <vector>

namespace carbon {
    class ContextMenuRow;

    // The right-click menu (PLAN.md, Phase 3). Over an object it holds every edit action, in
    // three groups; over empty space it holds only Paste. Each row shows the action's GD keybind
    // on the right. InputRouter opens and closes it and feeds it the mouse position for hover.
    class ContextMenu : public cocos2d::CCNode {
    public:
        static ContextMenu* create(EditorBridge& bridge);

        // The part of the screen it may cover (in points), so it never opens over the panel.
        void setArea(cocos2d::CCRect const& area) { m_area = area; }
        // Opens with a corner at screenPoint (in points, not rotated with the camera), on the side
        // that keeps it inside its area. worldPoint is the same point in the level, where Paste
        // centers what it pastes.
        void open(cocos2d::CCPoint screenPoint, cocos2d::CCPoint worldPoint, bool onObject);
        void close();
        bool isOpen() const { return m_open; }
        bool contains(cocos2d::CCPoint screenPoint);

        // Highlights the row under this screen point.
        void hover(cocos2d::CCPoint screenPoint);
        // Runs every frame: keeps rows enabled as vanilla allows, and closes the menu when the
        // selection changes or a playtest starts.
        void refresh();

        // Runs a row's action and closes the menu. Called by the rows.
        void runAction(EditorBridge::EditAction action);

    private:
        explicit ContextMenu(EditorBridge& bridge);
        bool init() override;
        void raiseTouchPriority();
        void layout(bool onObject);

        EditorBridge& m_bridge;
        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        std::vector<ContextMenuRow*> m_rows;               // in menu order
        std::vector<cocos2d::CCLayerColor*> m_dividers;    // between the three groups

        bool m_open = false;
        cocos2d::CCRect m_area;  // empty until the shell lays it out: the whole screen
        cocos2d::CCPoint m_worldPoint;
        EditorBridge::SelectionStamp m_selection;
    };
}
