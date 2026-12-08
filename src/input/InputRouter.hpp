#pragma once

#include "core/CarbonEditor.hpp"
#include "input/CursorLock.hpp"
#include "input/Gesture.hpp"
#include "ui/MoveControl.hpp"
#include "ui/panel/Panel.hpp"
#include "ui/select/SelectWindow.hpp"

#include <Geode/Geode.hpp>
#include <alphalaneous.editor-touch-api/EditorTouch.hpp>

#include <chrono>
#include <functional>
#include <optional>
#include <unordered_set>
#include <vector>

namespace carbon {
    class ContextMenu;
    class Drawer;
    class EditorBridge;
    class HitTest;
    class LassoOverlay;
    class TopBar;

    // Every editor mouse and keyboard event goes through here and becomes a gesture (PLAN.md,
    // Architecture rule 2). It listens to Editor Touch API's events ahead of the API's own
    // listeners, which hand left clicks to vanilla's touch code, and to Geode's raw mouse, wheel
    // and key events for what the context menu, the drawer and the panel need.
    class InputRouter {
    public:
        InputRouter(
            EditorBridge& bridge, CarbonEditor& editor, HitTest const& hitTest, LassoOverlay* lasso, MoveControl* moveControl,
            ContextMenu* menu, Drawer* drawer, Panel* panel, TopBar* topBar, SelectWindow* selectWindow
        );

        // The listeners capture `this`.
        InputRouter(InputRouter const&) = delete;
        InputRouter& operator=(InputRouter const&) = delete;

        // A vanilla editor action from GD's keybinds, after vanilla ran it (EditorUI::handleAction).
        void onVanillaAction(int action, bool down);
        // Runs a vanilla editor action Carbon does its own way, before vanilla would. True if
        // Carbon took it, so vanilla never runs it.
        bool takeVanillaAction(int action, bool down);

    private:
        // Runs an action when one of Carbon's keybind settings goes down (they show in GD's keybind
        // menu). The action says whether it took the key; if it did, vanilla sees neither the key
        // nor its repeats. With `repeats`, holding the key runs the action again.
        void bindKeybind(char const* setting, bool repeats, std::function<bool(geode::Keybind const&)> action);
        bool onToggleDrawer(geode::Keybind const& keybind);
        bool onClose();
        bool onSaveAndPlay();
        bool onLayerKey(bool next);
        // Keys 1 to 4: the canvas controls.
        bool onToggleControl(EditorControl control);
        bool onToggleLayerLock();
        // Vanilla's EditorPause action: Carbon takes it while it has something to close.
        bool takePause(bool down);
        // A press on the move control's handle drags the selection along it.
        void beginMoveDrag(MoveControl::Handle handle);
        void moveDragTo(cocos2d::CCPoint screenPoint);
        // The number pressed (m_field or m_selectField) starts being dragged. False when it can't.
        bool beginFieldDrag();
        void dragField();
        // A number's drag ended or was cut short: it ends for its owner, and the cursor shows again
        // where the drag began.
        void endFieldDrag();

        bool onTouchBegin(alpha::editor_touch::TouchAction& ret, alpha::dispatcher::Touch* touch);
        bool onTouchMoved(alpha::dispatcher::Touch* touch);
        bool onTouchEnded(alpha::dispatcher::Touch* touch);
        bool onTouchCancelled(alpha::dispatcher::Touch* touch);

        // Raw mouse, wheel and key events, which arrive before the touch events they cause.
        bool onMouseButton(geode::MouseInputData& data);
        void onMouseMoved();
        bool onScroll(double notches);
        // Enter and the arrow keys in the drawer's search field and the panel's fields.
        bool onFieldKey(geode::KeyboardInputData& data);
        // Whether a key goes to the editor itself: no popup is open over it, and no text field
        // (other than the drawer's search) is typing.
        bool editorHasKeyboard() const;
        // Whether the mouse at this screen point is for Carbon's UI to hover, scroll or right-click:
        // no popup is open over the editor, and none of the editor's windows covers the point.
        bool mouseIsCarbons(cocos2d::CCPoint screenPoint) const;

        // Who takes left presses on the canvas, as the last one found it: Carbon, another mod's
        // canvas tool (core/ModTabs), or an armed object ahead of such a tool. Logged on change.
        enum class CanvasOwner { Carbon, Tool, ArmedOverTool };
        void noteCanvasOwner(CanvasOwner owner);

        void click(cocos2d::CCPoint world);
        // The second click of a double-click while an object is armed.
        void armedDoubleClick();
        void pressObject(cocos2d::CCPoint world);
        void openContextMenu(cocos2d::CCPoint touchPoint);
        bool anySelected(std::vector<GameObject*> const& stack) const;
        cocos2d::CCRect lassoRect(cocos2d::CCPoint touchPoint) const;
        void updateLasso(cocos2d::CCPoint touchPoint);
        void finishLasso(cocos2d::CCPoint touchPoint);
        void beginPaint(cocos2d::CCPoint touchPoint);
        void paintTo(cocos2d::CCPoint touchPoint);
        void resetLeft();

        EditorBridge& m_bridge;
        CarbonEditor& m_editor;
        HitTest const& m_hitTest;
        LassoOverlay* m_lasso;  // child of the EditorUI, which outlives this router
        MoveControl* m_moveControl;  // the same
        TopBar* m_topBar;       // the same
        ContextMenu* m_menu;    // the same
        Drawer* m_drawer;       // the same
        Panel* m_panel;         // the same
        SelectWindow* m_selectWindow;  // the same

        Gesture m_gesture = Gesture::None;
        cocos2d::CCPoint m_start;       // touch point where the left button went down
        cocos2d::CCPoint m_startWorld;  // the same point in the level

        bool m_panning = false;
        cocos2d::CCPoint m_panLast;

        cocos2d::CCPoint m_paintLast;  // the touch point painting has reached
        bool m_paintMoved = false;     // the press moved past the drag threshold
        bool m_paintStopped = false;   // vanilla showed an alert instead of placing

        // Whose number is pressed or dragged: the panel's (m_field) or the Select window's (m_selectField).
        enum class FieldOwner { Panel, SelectWindow };
        FieldOwner m_fieldOwner = FieldOwner::Panel;
        Panel::Field m_field = Panel::Field::AddGroup;
        SelectWindow::Field m_selectField;
        float m_fieldStartX = 0.f;     // where the mouse was then, on the screen
        float m_fieldDistance = 0.f;   // how far the drag has moved sideways, in points
        // Hides and holds the cursor while a number is dragged, so the drag goes on past the
        // window's edges. Without it (the game's window not in front) the drag reads the mouse.
        CursorLock m_cursorLock;
        std::size_t m_swatch = 0;      // the Common Colors box pressed
        MoveControl::Handle m_moveHandle = MoveControl::Handle::Both;  // the move control handle dragged
        cocos2d::CCPoint m_moveStartWorld;  // where its drag began, in the level

        // The last click on an object, which a second one soon after at the same spot makes a
        // double-click. While armed, also the object that was under the click before it placed one.
        struct LastClick {
            std::chrono::steady_clock::time_point time;
            cocos2d::CCPoint point;
        };
        std::optional<LastClick> m_lastClick;
        struct PaintClick {
            std::chrono::steady_clock::time_point time;
            cocos2d::CCPoint point;
            GameObject* target = nullptr;  // only compared with objects found again, never used blindly
        };
        std::optional<PaintClick> m_lastPaintClick;
        GameObject* m_paintTarget = nullptr;        // what was under the current paint press
        GameObject* m_doubleClickTarget = nullptr;  // the same for an armed double-click's first click

        bool m_leftDown = false;         // the left button is held, wherever it was pressed
        bool m_rightOwned = false;       // Carbon took the current right-button touch
        bool m_leftClosedMenu = false;   // the current left press closed the menu, so it does nothing else
        bool m_pauseTaken = false;       // Carbon took the current press of vanilla's pause key
        CanvasOwner m_canvasOwner = CanvasOwner::Carbon;
        std::unordered_set<int> m_ownedKeys;  // field keys whose press Carbon took; their repeats and release are Carbon's too

        std::vector<geode::ListenerHandle> m_listeners;
    };
}
