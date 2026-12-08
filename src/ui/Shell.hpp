#pragma once

#include <Geode/Geode.hpp>

#include <unordered_set>

namespace carbon {
    class CarbonEditor;
    class ContextMenu;
    class Drawer;
    class EditorBridge;
    class LeftRail;
    class Panel;
    class SelectWindow;
    class TopBar;

    // Carbon's screen layout. It hides vanilla's editor UI by moving it into one invisible
    // container (nothing is deleted, and vanilla keeps its pointers), and lays out Carbon's own
    // UI around the canvas: the top bar across the top, the rail on the left below it, the
    // settings panel on the right below the top bar, and the drawer along the bottom between them.
    // The Select window floats above the panel and the drawer when it is open.
    class Shell : public cocos2d::CCNode {
    public:
        static Shell* create(EditorUI* ui, EditorBridge& bridge, CarbonEditor& editor);

        // The screen area not covered by Carbon's UI, in points.
        cocos2d::CCRect canvasRect() const { return m_canvas; }
        // Where to show something of this shape (in level units) when the camera moves to it: the
        // canvas as it is once the panel shows (it slides in for any selection), and in it the free
        // side of the Select window that fits the shape best, inset from its edges. In points.
        cocos2d::CCRect framingArea(cocos2d::CCSize content);
        // Whether a screen point (in points, not rotated with the camera) is on Carbon's UI.
        bool contains(cocos2d::CCPoint screenPoint) const;

        ContextMenu* contextMenu() const { return m_contextMenu; }
        Drawer* drawer() const { return m_drawer; }
        Panel* panel() const { return m_panel; }
        TopBar* topBar() const { return m_topBar; }
        SelectWindow* selectWindow() const { return m_selectWindow; }

        // Hides Carbon's UI, all but the rail's button that shows it again.
        void setUIHidden(bool hidden);
        bool isUIHidden() const { return m_uiHidden; }

    private:
        Shell(EditorUI* ui, EditorBridge& bridge, CarbonEditor& editor);
        bool init() override;
        void update(float dt) override;

        // Moves vanilla's UI nodes into the hidden container, including ones vanilla or other
        // mods add after the editor opened.
        void hideVanillaUI();
        bool shouldHide(cocos2d::CCNode* node) const;
        void layout(cocos2d::CCSize screen);
        void layoutBesidePanel();
        void updateCanvas();

        EditorUI* m_ui;
        EditorBridge& m_bridge;
        CarbonEditor& m_editor;
        cocos2d::CCNode* m_vanillaUI = nullptr;
        LeftRail* m_rail = nullptr;
        TopBar* m_topBar = nullptr;
        ContextMenu* m_contextMenu = nullptr;
        Drawer* m_drawer = nullptr;
        Panel* m_panel = nullptr;
        SelectWindow* m_selectWindow = nullptr;
        bool m_uiHidden = false;
        float m_panelReserved = -1.f;  // the screen width kept for the panel, laid out for
        cocos2d::CCSize m_screen;
        cocos2d::CCRect m_canvas;
        std::unordered_set<cocos2d::CCNode*> m_reportedNodes;
    };
}
