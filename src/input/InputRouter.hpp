#pragma once

#include "input/Gesture.hpp"

#include <Geode/Geode.hpp>
#include <alphalaneous.editor-touch-api/EditorTouch.hpp>

#include <vector>

namespace carbon {
    class ContextMenu;
    class EditorBridge;
    class HitTest;
    class LassoOverlay;

    // Every editor mouse event goes through here and becomes a gesture (PLAN.md, Architecture
    // rule 2). It listens to Editor Touch API's events ahead of the API's own listeners, which
    // hand left clicks to vanilla's touch code, and to Geode's raw mouse and key events for what
    // the context menu needs.
    class InputRouter {
    public:
        InputRouter(EditorBridge& bridge, HitTest const& hitTest, LassoOverlay* lasso, ContextMenu* menu);

        // The listeners capture `this`.
        InputRouter(InputRouter const&) = delete;
        InputRouter& operator=(InputRouter const&) = delete;

    private:
        bool onTouchBegin(alpha::editor_touch::TouchAction& ret, alpha::dispatcher::Touch* touch);
        bool onTouchMoved(alpha::dispatcher::Touch* touch);
        bool onTouchEnded(alpha::dispatcher::Touch* touch);
        bool onTouchCancelled(alpha::dispatcher::Touch* touch);

        // Raw mouse and key events, which arrive before the touch events they cause.
        bool onMouseButton(geode::MouseInputData& data);
        bool onEscape(geode::KeyboardInputData& data);

        void click(cocos2d::CCPoint world);
        void pressObject(cocos2d::CCPoint world);
        void openContextMenu(cocos2d::CCPoint touchPoint);
        bool anySelected(std::vector<GameObject*> const& stack) const;
        cocos2d::CCRect lassoRect(cocos2d::CCPoint touchPoint) const;
        void updateLasso(cocos2d::CCPoint touchPoint);
        void finishLasso(cocos2d::CCPoint touchPoint);
        void resetLeft();

        EditorBridge& m_bridge;
        HitTest const& m_hitTest;
        LassoOverlay* m_lasso;  // child of the EditorUI, which outlives this router
        ContextMenu* m_menu;    // the same

        Gesture m_gesture = Gesture::None;
        cocos2d::CCPoint m_start;       // touch point where the left button went down
        cocos2d::CCPoint m_startWorld;  // the same point in the level

        bool m_panning = false;
        cocos2d::CCPoint m_panLast;

        bool m_leftDown = false;         // the left button is held, wherever it was pressed
        bool m_rightOwned = false;       // Carbon took the current right-button touch
        bool m_leftClosedMenu = false;   // the current left press closed the menu, so it does nothing else
        bool m_escapeOwned = false;      // Esc closed the menu; its repeats and release stay Carbon's

        std::vector<geode::ListenerHandle> m_listeners;
    };
}
