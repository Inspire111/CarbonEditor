#include "input/InputRouter.hpp"

#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "input/HitTest.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/LassoOverlay.hpp"
#include "ui/LayerBar.hpp"
#include "ui/TopBar.hpp"
#include "ui/drawer/Drawer.hpp"
#include "ui/panel/Panel.hpp"

#include <alphalaneous.editor-touch-api/Events.hpp>

#include <algorithm>
#include <cmath>

using namespace geode::prelude;
using alpha::dispatcher::Touch;
using alpha::editor_touch::TouchAction;

namespace {
    // Editor Touch API's own listeners use the default priority 0, and lower values run first.
    constexpr int kPriority = -1000;

    // A press that moves further than this, in points, is a drag.
    constexpr float kDragThreshold = 4.f;

    // Paint-place gives vanilla points along the mouse's path at most this fraction of a grid
    // cell apart, so no cell it crosses is skipped, and at most this many per mouse move.
    constexpr float kPaintStepPerCell = 0.5f;
    constexpr float kMinPaintStep = 1.f;  // in level units
    constexpr int kMaxPaintSteps = 256;

    // A dragged panel number's cursor jumps across the window within this many pixels of its edge.
    constexpr LONG kWrapMargin = 2;

    // How much Up and Down change a panel field's value, and with Shift held.
    constexpr int kFieldStep = 1;
    constexpr int kFieldShiftStep = 10;

    // A second click this close to the first one, in points, is a double-click when it comes
    // within Windows' double-click time.
    constexpr float kDoubleClickDistance = 4.f;

    std::chrono::milliseconds doubleClickTime() {
        return std::chrono::milliseconds(GetDoubleClickTime());
    }

    using MouseButton = MouseInputData::Button;

    bool shiftHeld() {
        return CCKeyboardDispatcher::get()->getShiftKeyPressed();
    }
}

carbon::InputRouter::InputRouter(
    EditorBridge& bridge, CarbonEditor& editor, HitTest const& hitTest, LassoOverlay* lasso, MoveControl* moveControl,
    ContextMenu* menu, Drawer* drawer, Panel* panel, TopBar* topBar
) : m_bridge(bridge), m_editor(editor), m_hitTest(hitTest), m_lasso(lasso), m_moveControl(moveControl),
    m_menu(menu), m_drawer(drawer), m_panel(panel), m_topBar(topBar) {
    using namespace alpha::editor_touch;

    m_listeners.push_back(TouchBegin().listen([this](TouchAction& ret, Touch* touch) {
        return this->onTouchBegin(ret, touch);
    }, kPriority));
    m_listeners.push_back(TouchMoved().listen([this](Touch* touch) {
        return this->onTouchMoved(touch);
    }, kPriority));
    m_listeners.push_back(TouchEnded().listen([this](Touch* touch) {
        return this->onTouchEnded(touch);
    }, kPriority));
    m_listeners.push_back(TouchCancelled().listen([this](Touch* touch) {
        return this->onTouchCancelled(touch);
    }, kPriority));

    // MB1 never pans the camera, also in the modes Carbon still leaves to vanilla. During a
    // playtest (paused included) Carbon stays out of the way and vanilla's drag works.
    m_listeners.push_back(events::MoveCamera().listen([this](CCTouch*& touch) {
        if (m_bridge.isPlaytesting()) return ListenerResult::Propagate;
        m_bridge.suppressCameraDrag(touch);
        return ListenerResult::Stop;
    }, kPriority));

    // Geode posts these before the touches they cause, which is what closing the context menu
    // on any outside press needs. They fire for the whole game, but only act in the editor.
    m_listeners.push_back(MouseInputEvent().listen([this](MouseInputData& data) {
        return this->onMouseButton(data);
    }, kPriority));
    m_listeners.push_back(MouseMoveEvent().listen([this](int32_t, int32_t) {
        this->onMouseMoved();
        return ListenerResult::Propagate;
    }, kPriority));
    m_listeners.push_back(ScrollWheelEvent().listen([this](double, double y) {
        return this->onScroll(y);
    }, kPriority));
    // Enter and the arrows only matter while the drawer's search field or a panel field has focus.
    for (auto key : {KEY_Enter, KEY_Up, KEY_Down, KEY_Left, KEY_Right}) {
        m_listeners.push_back(KeyboardInputEvent(key).listen([this](KeyboardInputData& data) {
            return this->onFieldKey(data);
        }, kPriority));
    }

    // Carbon's keybind settings, which GD's keybind menu lists under Mods and in its Editor tab.
    this->bindKeybind("toggle-drawer", false, [this](Keybind const& keybind) {
        return this->onToggleDrawer(keybind);
    });
    this->bindKeybind("close", false, [this](Keybind const&) {
        return this->onClose();
    });
    this->bindKeybind("save-and-play", false, [this](Keybind const&) {
        return this->onSaveAndPlay();
    });
    // Keys 1 to 4 by default. "toggle-warp" keeps its first name, so a key set for it stays.
    this->bindKeybind("toggle-move", false, [this](Keybind const&) {
        return this->onToggleControl(EditorControl::Move);
    });
    this->bindKeybind("toggle-warp", false, [this](Keybind const&) {
        return this->onToggleControl(EditorControl::Warp);
    });
    this->bindKeybind("toggle-rotate", false, [this](Keybind const&) {
        return this->onToggleControl(EditorControl::Rotate);
    });
    this->bindKeybind("toggle-scale", false, [this](Keybind const&) {
        return this->onToggleControl(EditorControl::Scale);
    });
    this->bindKeybind("toggle-layer-lock", false, [this](Keybind const&) {
        return this->onToggleLayerLock();
    });
    this->bindKeybind("previous-layer", true, [this](Keybind const&) {
        return this->onLayerKey(false);
    });
    this->bindKeybind("next-layer", true, [this](Keybind const&) {
        return this->onLayerKey(true);
    });
}

void carbon::InputRouter::bindKeybind(char const* setting, bool repeats, std::function<bool(Keybind const&)> action) {
    // Whether the action took the current press, shared by the press, its repeats and its release.
    auto taken = std::make_shared<bool>(false);
    m_listeners.push_back(KeybindSettingPressedEventV3(Mod::get(), setting).listen(
        [action = std::move(action), repeats, taken](Keybind const& keybind, bool down, bool repeat, double) {
            if (!down) {
                *taken = false;
                return ListenerResult::Propagate;
            }
            if (!repeat) *taken = action(keybind);
            else if (*taken && repeats) action(keybind);
            return *taken ? ListenerResult::Stop : ListenerResult::Propagate;
        }
    ));
}

bool carbon::InputRouter::onTouchBegin(TouchAction& ret, Touch* touch) {
    auto button = touch->getButton();

    // The left press that closed the context menu does nothing else.
    if (button == MouseButton::Left && m_leftClosedMenu) {
        m_leftClosedMenu = false;
        this->resetLeft();
        m_gesture = Gesture::OverUI;
        ret = TouchAction::Swallow;
        return ListenerResult::Stop;
    }

    // Carbon's buttons and drawer cells take their own clicks through their menus. A press on a
    // panel number drags it, or starts typing in it when released where it was, and a press on a
    // color slider sets it there and drags it. A Common Colors box sets its color when released on
    // it. A click anywhere else on Carbon's UI (the rail's background, say) does nothing, in every
    // state.
    if (m_hitTest.isMouseOverCarbonUI()) {
        if (button == MouseButton::Left) {
            this->resetLeft();
            auto mouse = geode::cocos::getMousePos();
            bool playtesting = m_bridge.isPlaytesting();
            // The layer number starts typing on release, like a panel number that wasn't dragged.
            if (!playtesting && m_topBar->layers()->fieldContains(mouse)) {
                m_gesture = Gesture::LayerFieldPress;
                ret = TouchAction::Swallow;
                return ListenerResult::Stop;
            }
            auto swatch = playtesting ? std::nullopt : m_panel->commonColorAt(mouse);
            auto slider = playtesting || swatch ? std::nullopt : m_panel->sliderAt(mouse);
            auto field = playtesting || swatch || slider ? std::nullopt : m_panel->fieldAt(mouse);
            if (swatch) {
                m_gesture = Gesture::SwatchPress;
                m_swatch = *swatch;
                m_panel->pressCommonColor(*swatch);
            }
            else if (slider) {
                m_gesture = m_panel->beginSlider(*slider, mouse.x) ? Gesture::SliderDrag : Gesture::OverUI;
            }
            else if (field) {
                m_gesture = Gesture::FieldPress;
                m_field = *field;
                m_fieldStartX = mouse.x;
            }
            else {
                m_gesture = Gesture::OverUI;
            }
        }
        if (button == MouseButton::Right) m_rightOwned = true;
        ret = TouchAction::Swallow;
        return ListenerResult::Stop;
    }

    // During a playtest every click goes to vanilla, so the player still jumps.
    if (m_bridge.isPlaytesting()) return ListenerResult::Propagate;

    switch (button) {
        case MouseButton::Middle: {
            m_panning = true;
            m_panLast = touch->getLocation();
            ret = TouchAction::Swallow;
            return ListenerResult::Stop;
        }
        case MouseButton::Right: {
            m_rightOwned = true;
            ret = TouchAction::Swallow;
            // While the left button is held (dragging a marquee, pressing a menu row), a right
            // click does nothing.
            if (!m_leftDown) this->openContextMenu(touch->getLocation());
            return ListenerResult::Stop;
        }
        case MouseButton::Left: {
            // A press on the move control's handles drags the selection, as vanilla's controls
            // take their presses, also while an object is armed.
            bool armed = m_bridge.armedObjectID() != 0;
            if (armed || m_bridge.isEditMode()) {
                if (auto handle = m_moveControl->handleAt(geode::cocos::getMousePos())) {
                    this->resetLeft();
                    ret = TouchAction::Swallow;
                    this->beginMoveDrag(*handle);
                    return ListenerResult::Stop;
                }
            }

            // With an object armed, every press places it, on objects too (PLAN.md, spec table),
            // except the second press of a double-click on an object.
            if (armed) {
                this->resetLeft();
                ret = TouchAction::Swallow;
                if (m_bridge.beginTouchControls(touch->getOriginalTouch())) {
                    m_gesture = Gesture::TouchControls;
                    return ListenerResult::Stop;
                }
                auto point = touch->getLocation();
                auto first = m_lastPaintClick;
                m_lastPaintClick.reset();
                auto now = std::chrono::steady_clock::now();
                if (first && now - first->time <= doubleClickTime() && point.getDistance(first->point) <= kDoubleClickDistance) {
                    m_gesture = Gesture::ArmedDoubleClick;
                    m_start = point;
                    m_startWorld = m_bridge.toWorld(point);
                    m_doubleClickTarget = first->target;
                    return ListenerResult::Stop;
                }
                this->beginPaint(point);
                return ListenerResult::Stop;
            }

            // Vanilla keeps MB1 in its Delete and View modes, which its keybinds still reach.
            if (!m_bridge.isEditMode()) return ListenerResult::Propagate;

            this->resetLeft();
            ret = TouchAction::Swallow;

            if (m_bridge.beginTouchControls(touch->getOriginalTouch())) {
                // A vanilla rotate/scale/transform control took the touch; vanilla finishes it.
                m_gesture = Gesture::TouchControls;
                return ListenerResult::Stop;
            }

            m_gesture = Gesture::PendingClick;
            m_start = touch->getLocation();
            m_startWorld = m_bridge.toWorld(m_start);
            return ListenerResult::Stop;
        }
        default:
            return ListenerResult::Propagate;
    }
}

bool carbon::InputRouter::onTouchMoved(Touch* touch) {
    auto point = touch->getLocation();

    if (touch->getButton() == MouseButton::Right) {
        return m_rightOwned ? ListenerResult::Stop : ListenerResult::Propagate;
    }
    if (touch->getButton() == MouseButton::Middle) {
        if (!m_panning) return ListenerResult::Propagate;
        m_bridge.pan(point - m_panLast);
        m_panLast = point;
        return ListenerResult::Stop;
    }
    if (touch->getButton() != MouseButton::Left) return ListenerResult::Propagate;

    switch (m_gesture) {
        case Gesture::None:
        case Gesture::TouchControls:
            return ListenerResult::Propagate;

        case Gesture::PendingClick:
            if (point.getDistance(m_start) <= kDragThreshold) return ListenerResult::Stop;
            if (!m_bridge.objectsAt(m_startWorld).empty()) {
                m_gesture = Gesture::ObjectDrag;
                this->pressObject(m_startWorld);
            }
            else {
                m_gesture = Gesture::Lasso;
                this->updateLasso(point);
            }
            return ListenerResult::Stop;

        case Gesture::Lasso:
            this->updateLasso(point);
            return ListenerResult::Stop;

        case Gesture::Paint:
            if (!m_paintMoved) {
                if (point.getDistance(m_start) <= kDragThreshold) return ListenerResult::Stop;
                m_paintMoved = true;
            }
            // Nothing is placed under Carbon's UI, where the player couldn't see it; painting
            // picks up again where the mouse comes back onto the canvas.
            if (m_hitTest.isMouseOverCarbonUI()) m_paintLast = point;
            else this->paintTo(point);
            return ListenerResult::Stop;

        case Gesture::FieldPress: {
            // Moving sideways past the threshold turns the press into a drag of the number.
            float distance = geode::cocos::getMousePos().x - m_fieldStartX;
            if (std::abs(distance) <= theme::scrubThreshold) return ListenerResult::Stop;
            if (m_panel->beginDrag(m_field)) {
                m_gesture = Gesture::FieldDrag;
                m_panel->dragTo(distance, shiftHeld());
            }
            else {
                m_gesture = Gesture::OverUI;
            }
            return ListenerResult::Stop;
        }

        case Gesture::FieldDrag:
            m_panel->dragTo(geode::cocos::getMousePos().x - m_fieldStartX, shiftHeld());
            this->wrapFieldDragCursor();
            return ListenerResult::Stop;

        case Gesture::SliderDrag:
            m_panel->dragSlider(geode::cocos::getMousePos().x);
            return ListenerResult::Stop;

        case Gesture::MoveDrag:
            this->moveDragTo(geode::cocos::getMousePos());
            return ListenerResult::Stop;

        case Gesture::LayerFieldPress:
            return ListenerResult::Stop;

        case Gesture::SwatchPress: {
            // The box looks pressed only while the mouse is still on it.
            bool over = m_panel->commonColorAt(geode::cocos::getMousePos()) == m_swatch;
            m_panel->pressCommonColor(over ? std::optional<std::size_t>(m_swatch) : std::nullopt);
            return ListenerResult::Stop;
        }

        case Gesture::ArmedDoubleClick:
            // Moving away makes it no double-click, and nothing else either.
            if (point.getDistance(m_start) > kDragThreshold) m_gesture = Gesture::OverUI;
            return ListenerResult::Stop;

        case Gesture::ObjectDrag:
        case Gesture::OverUI:
            return ListenerResult::Stop;
    }
    return ListenerResult::Propagate;
}

bool carbon::InputRouter::onTouchEnded(Touch* touch) {
    if (touch->getButton() == MouseButton::Right) {
        if (!m_rightOwned) return ListenerResult::Propagate;
        m_rightOwned = false;
        return ListenerResult::Stop;
    }
    if (touch->getButton() == MouseButton::Middle) {
        if (!m_panning) return ListenerResult::Propagate;
        m_panning = false;
        return ListenerResult::Stop;
    }
    if (touch->getButton() != MouseButton::Left) return ListenerResult::Propagate;

    auto gesture = m_gesture;
    switch (gesture) {
        case Gesture::None:
            return ListenerResult::Propagate;

        case Gesture::TouchControls:
            m_gesture = Gesture::None;
            return ListenerResult::Propagate;

        case Gesture::PendingClick:
            m_gesture = Gesture::None;
            this->click(m_startWorld);
            return ListenerResult::Stop;

        case Gesture::Lasso:
            m_gesture = Gesture::None;
            this->finishLasso(touch->getLocation());
            return ListenerResult::Stop;

        case Gesture::Paint:
            m_gesture = Gesture::None;
            m_bridge.endStroke();
            // A click, not a drag, on an object can start a double-click.
            if (!m_paintMoved && m_paintTarget) {
                m_lastPaintClick = PaintClick{std::chrono::steady_clock::now(), m_start, m_paintTarget};
            }
            return ListenerResult::Stop;

        case Gesture::ArmedDoubleClick:
            m_gesture = Gesture::None;
            this->armedDoubleClick();
            return ListenerResult::Stop;

        case Gesture::FieldPress:
            m_gesture = Gesture::None;
            m_panel->editField(m_field);
            return ListenerResult::Stop;

        case Gesture::FieldDrag:
        case Gesture::SliderDrag:
            m_gesture = Gesture::None;
            m_panel->endDrag();
            return ListenerResult::Stop;

        case Gesture::LayerFieldPress:
            m_gesture = Gesture::None;
            if (m_topBar->layers()->fieldContains(geode::cocos::getMousePos())) m_topBar->layers()->editLayer();
            return ListenerResult::Stop;

        case Gesture::MoveDrag:
            // The whole drag is one undo step.
            m_gesture = Gesture::None;
            m_moveControl->setDragged(std::nullopt);
            m_bridge.endTransformDrag();
            return ListenerResult::Stop;

        case Gesture::SwatchPress: {
            // Released on the box it was pressed on: its color goes on the Base, or with Shift held
            // on the Detail.
            m_gesture = Gesture::None;
            m_panel->pressCommonColor(std::nullopt);
            if (m_panel->commonColorAt(geode::cocos::getMousePos()) == m_swatch) {
                m_panel->applyCommonColor(m_swatch, shiftHeld());
            }
            return ListenerResult::Stop;
        }

        case Gesture::ObjectDrag:
        case Gesture::OverUI:
            m_gesture = Gesture::None;
            return ListenerResult::Stop;
    }
    return ListenerResult::Propagate;
}

bool carbon::InputRouter::onTouchCancelled(Touch* touch) {
    if (touch->getButton() == MouseButton::Right) {
        if (!m_rightOwned) return ListenerResult::Propagate;
        m_rightOwned = false;
        return ListenerResult::Stop;
    }
    if (touch->getButton() == MouseButton::Middle) {
        if (!m_panning) return ListenerResult::Propagate;
        m_panning = false;
        return ListenerResult::Stop;
    }
    if (touch->getButton() != MouseButton::Left) return ListenerResult::Propagate;

    bool vanillaOwnsIt = m_gesture == Gesture::None || m_gesture == Gesture::TouchControls;
    this->resetLeft();
    return vanillaOwnsIt ? ListenerResult::Propagate : ListenerResult::Stop;
}

bool carbon::InputRouter::onMouseButton(MouseInputData& data) {
    bool press = data.action == MouseInputData::Action::Press;
    if (data.button == MouseButton::Left) {
        m_leftDown = press;
        // By the release, the touch that press began (if any) has already used the flag.
        if (!press) m_leftClosedMenu = false;
    }

    // Right-clicking an object in the drawer adds it to Favorites or takes it out, and
    // right-clicking the panel opens its menu where it has one. Both are taken from the raw press,
    // once, before any touch it would cause.
    if (press && data.button == MouseButton::Right && !m_leftDown && m_bridge.isFrontmost()) {
        auto mouse = geode::cocos::getMousePos();
        if (m_drawer->listContains(mouse)) {
            m_menu->close();
            m_drawer->rightClick(mouse);
            return ListenerResult::Stop;
        }
        if (m_panel->contains(mouse)) {
            m_menu->close();
            // A field being typed in keeps what was typed.
            m_panel->confirmEdit();
            auto items = m_panel->menuItemsAt(mouse);
            if (!items.empty()) m_menu->open(mouse, std::move(items), true);
            return ListenerResult::Stop;
        }
    }

    if (!press || !m_menu->isOpen()) return ListenerResult::Propagate;

    // Any press outside the menu closes it; a right press then reopens it where it was pressed.
    // While a row is held down, other buttons leave the menu alone.
    if (m_menu->contains(geode::cocos::getMousePos())) return ListenerResult::Propagate;
    if (data.button != MouseButton::Left && m_leftDown) return ListenerResult::Propagate;
    m_menu->close();
    if (data.button == MouseButton::Left) m_leftClosedMenu = true;
    return ListenerResult::Propagate;
}

void carbon::InputRouter::onMouseMoved() {
    auto mouse = geode::cocos::getMousePos();
    if (m_menu->isOpen()) {
        m_menu->hover(mouse);
        m_drawer->clearHover();
        m_panel->clearHover();
        m_topBar->clearHover();
        m_moveControl->setHovered(std::nullopt);
        return;
    }
    // Behind a popup, nothing of Carbon's lights up.
    if (m_bridge.isFrontmost()) {
        m_drawer->hover(mouse);
        m_panel->hover(mouse);
        m_topBar->hover(mouse);
        bool onCanvas = !m_hitTest.isMouseOverCarbonUI();
        m_moveControl->setHovered(onCanvas ? m_moveControl->handleAt(mouse) : std::nullopt);
    }
    else {
        m_drawer->clearHover();
        m_panel->clearHover();
        m_topBar->clearHover();
        m_moveControl->setHovered(std::nullopt);
    }
}

bool carbon::InputRouter::onScroll(double notches) {
    // Over the panel or the drawer the wheel scrolls it; anywhere else vanilla zooms or scrolls
    // the canvas.
    if (!m_bridge.isFrontmost()) return ListenerResult::Propagate;
    auto mouse = geode::cocos::getMousePos();
    float amount = static_cast<float>(notches);
    bool scrolled = m_panel->scrollWheel(mouse, amount) || m_drawer->scrollWheel(mouse, amount);
    return scrolled ? ListenerResult::Stop : ListenerResult::Propagate;
}

bool carbon::InputRouter::onFieldKey(KeyboardInputData& data) {
    using Action = KeyboardInputData::Action;
    int key = static_cast<int>(data.key);
    bool owned = m_ownedKeys.contains(key);

    // Vanilla never saw a press Carbon took, so it sees neither its repeats nor its release.
    if (data.action == Action::Release) {
        if (!owned) return ListenerResult::Propagate;
        m_ownedKeys.erase(key);
        return ListenerResult::Stop;
    }

    bool handled = false;
    auto layers = m_topBar->layers();
    if (layers->isEditing()) {
        // The layer number takes Enter, Up and Down as the panel's numbers do.
        int step = (data.modifiers & KeyboardModifier::Shift) ? kFieldShiftStep : kFieldStep;
        switch (data.key) {
            case KEY_Enter:
                if (data.action == Action::Press) layers->confirmEdit();
                handled = true;
                break;
            case KEY_Up:
                layers->stepEdit(step);
                handled = true;
                break;
            case KEY_Down:
                layers->stepEdit(-step);
                handled = true;
                break;
            default: break;
        }
    }
    else if (m_panel->isEditing()) {
        // GD hands Enter to the editor even while a text field is typing, so it is taken here:
        // it confirms what was typed. Up and Down change the value; Left and Right move the caret.
        int step = (data.modifiers & KeyboardModifier::Shift) ? kFieldShiftStep : kFieldStep;
        switch (data.key) {
            case KEY_Enter:
                if (data.action == Action::Press) m_panel->confirmEdit();
                handled = true;
                break;
            case KEY_Up:
                m_panel->stepEdit(step);
                handled = true;
                break;
            case KEY_Down:
                m_panel->stepEdit(-step);
                handled = true;
                break;
            default: break;
        }
    }
    else if (m_drawer->isSearchFocused()) {
        switch (data.key) {
            // Enter in the search field arms. Holding it arms nothing more.
            case KEY_Enter:
                if (data.action == Action::Press) m_drawer->armHighlighted();
                handled = true;
                break;
            // The arrows move the highlight through the objects instead of the text cursor.
            case KEY_Up: handled = m_drawer->moveHighlight(0, -1); break;
            case KEY_Down: handled = m_drawer->moveHighlight(0, 1); break;
            case KEY_Left: handled = m_drawer->moveHighlight(-1, 0); break;
            case KEY_Right: handled = m_drawer->moveHighlight(1, 0); break;
            default: break;
        }
    }
    if (!handled) return owned ? ListenerResult::Stop : ListenerResult::Propagate;
    m_ownedKeys.insert(key);
    return ListenerResult::Stop;
}

bool carbon::InputRouter::editorHasKeyboard() const {
    return m_bridge.isFrontmost() && !CCIMEDispatcher::sharedDispatcher()->hasDelegate();
}

bool carbon::InputRouter::onToggleDrawer(Keybind const& keybind) {
    if (m_drawer->isSearchFocused()) {
        // A letter or digit types into the search field; any other key (Space by default, which
        // the field never types) closes the drawer from there.
        bool types = !keybind.modifiers && (
            (keybind.key >= KEY_A && keybind.key <= KEY_Z) || (keybind.key >= KEY_Zero && keybind.key <= KEY_Nine)
        );
        if (types) return false;
        m_drawer->close();
        return true;
    }
    // A popup or someone else's text field gets the key, and during a playtest Space jumps.
    if (!this->editorHasKeyboard() || m_bridge.isPlaytesting()) return false;
    m_menu->close();
    m_drawer->toggle();
    return true;
}

bool carbon::InputRouter::onClose() {
    // Closes the innermost thing first: the context menu, then a panel field being typed in (its
    // value goes back), then the drawer (clearing its search before closing it), then the armed
    // object. Only then does vanilla see the key and pause.
    if (m_menu->isOpen()) {
        m_menu->close();
        return true;
    }
    if (m_panel->isEditing()) {
        m_panel->cancelEdit();
        return true;
    }
    if (m_topBar->layers()->isEditing()) {
        m_topBar->layers()->cancelEdit();
        return true;
    }
    if (!m_drawer->isSearchFocused() && !this->editorHasKeyboard()) return false;
    if (m_bridge.isPlaytesting()) return false;
    if (m_drawer->isOpen()) {
        m_drawer->escape();
        return true;
    }
    if (m_bridge.armedObjectID() != 0) {
        m_bridge.disarm();
        return true;
    }
    return false;
}

bool carbon::InputRouter::onSaveAndPlay() {
    if (!this->editorHasKeyboard() || m_bridge.isPlaytesting()) return false;
    m_bridge.saveAndPlay();
    return true;
}

bool carbon::InputRouter::onToggleLayerLock() {
    // The layer bar's lock button, which vanilla disables while every layer shows.
    if (!this->editorHasKeyboard() || m_bridge.isPlaytesting()) return false;
    m_bridge.press(EditorBridge::VanillaButton::LockLayer);
    return true;
}

bool carbon::InputRouter::onToggleControl(EditorControl control) {
    // The key is the editor's whenever it has the keyboard, so GD's own action for it never runs
    // there, also with nothing selected (then nothing happens).
    if (!this->editorHasKeyboard() || m_bridge.isPlaytesting()) return false;
    m_editor.toggleControl(control);
    return true;
}

void carbon::InputRouter::beginMoveDrag(MoveControl::Handle handle) {
    m_gesture = Gesture::MoveDrag;
    m_moveHandle = handle;
    m_moveStartWorld = m_bridge.screenToWorld(geode::cocos::getMousePos());
    m_moveControl->setDragged(handle);
    m_bridge.beginTransformDrag();
}

void carbon::InputRouter::moveDragTo(CCPoint screenPoint) {
    // Along the handle's axis, or anywhere for the square. With Shift, by whole grid cells.
    auto offset = m_bridge.screenToWorld(screenPoint) - m_moveStartWorld;
    if (m_moveHandle == MoveControl::Handle::X) offset.y = 0.f;
    if (m_moveHandle == MoveControl::Handle::Y) offset.x = 0.f;
    float cell = m_bridge.gridSize();
    if (shiftHeld() && cell > 0.f) {
        offset = CCPoint{std::round(offset.x / cell) * cell, std::round(offset.y / cell) * cell};
    }
    m_bridge.dragMove(offset);
}

bool carbon::InputRouter::onLayerKey(bool next) {
    if (!this->editorHasKeyboard() || m_bridge.isPlaytesting()) return false;
    m_bridge.press(next ? EditorBridge::VanillaButton::NextLayer : EditorBridge::VanillaButton::PrevLayer);
    return true;
}

void carbon::InputRouter::onVanillaAction(int action, bool down) {
    // The Deselect shortcut deselects (vanilla did that) and also disarms (PLAN.md, spec table).
    if (down && action == static_cast<int>(GJActionID::DeselectAll) && m_bridge.armedObjectID() != 0) {
        m_bridge.disarm();
    }
}

bool carbon::InputRouter::takeVanillaAction(int action, bool down) {
    // Group Up and Group Down are vanilla's next and previous layer keys; Carbon's Next layer and
    // Previous layer keybinds take their place.
    if (action == static_cast<int>(GJActionID::GroupUp) || action == static_cast<int>(GJActionID::GroupDown)) {
        return true;
    }

    // Vanilla's Paste centers what it pastes on the screen; Carbon's pastes at the mouse, as the
    // context menu does. With the mouse on Carbon's UI (where the paste would hide) or outside
    // the window, or during a playtest, vanilla's runs.
    if (action == static_cast<int>(GJActionID::Paste)) {
        auto mouse = geode::cocos::getMousePos();
        auto screen = CCDirector::get()->getWinSize();
        bool inWindow = mouse.x >= 0.f && mouse.y >= 0.f && mouse.x <= screen.width && mouse.y <= screen.height;
        if (m_bridge.isPlaytesting() || !inWindow || m_hitTest.isMouseOverCarbonUI()) return false;
        if (down) m_bridge.run(EditorBridge::EditAction::Paste, m_bridge.screenToWorld(mouse));
        return true;
    }
    return false;
}

void carbon::InputRouter::openContextMenu(CCPoint touchPoint) {
    auto world = m_bridge.toWorld(touchPoint);
    auto stack = m_bridge.objectsAt(world);
    // Right-clicking the selection keeps it; right-clicking any other object selects it first.
    if (!stack.empty() && !this->anySelected(stack)) m_bridge.selectOnly(stack.front());
    m_menu->openEditMenu(geode::cocos::getMousePos(), world, !stack.empty());
}

bool carbon::InputRouter::anySelected(std::vector<GameObject*> const& stack) const {
    return std::any_of(stack.begin(), stack.end(), [this](GameObject* object) {
        return m_bridge.isSelected(object);
    });
}

void carbon::InputRouter::click(CCPoint world) {
    auto stack = m_bridge.objectsAt(world);
    auto lastClick = m_lastClick;
    m_lastClick.reset();

    if (stack.empty()) {
        // Shift-clicking empty space keeps the selection.
        if (!shiftHeld()) m_bridge.deselectAll();
        return;
    }

    if (shiftHeld()) {
        m_bridge.toggle(stack.front());
        return;
    }

    // A second click soon after the first, at the same spot, opens the object's own settings, but
    // only on an object with nothing stacked under it: on a stack, quick clicks step through it.
    // A third click starts over.
    auto now = std::chrono::steady_clock::now();
    bool quick = lastClick && now - lastClick->time <= doubleClickTime() && m_start.getDistance(lastClick->point) <= kDoubleClickDistance;
    if (quick && stack.size() == 1) {
        m_bridge.selectOnly(stack.front());
        m_bridge.openObjectSettings();
        return;
    }
    m_lastClick = LastClick{now, m_start};

    // Clicking the only selected object again selects the one behind it, as in vanilla, and
    // wraps back to the top after the bottom one. Any other click selects the top object.
    auto current = std::find(stack.begin(), stack.end(), m_bridge.soleSelection());
    if (current != stack.end() && std::next(current) != stack.end()) {
        m_bridge.selectOnly(*std::next(current));
    }
    else {
        m_bridge.selectOnly(stack.front());
    }
}

void carbon::InputRouter::armedDoubleClick() {
    // The first click placed the armed object over the one double-clicked; that placement is taken
    // back, and the object that was there opens its settings. The armed object stays armed.
    auto target = m_doubleClickTarget;
    m_doubleClickTarget = nullptr;
    m_bridge.takeBackLastStroke();
    auto stack = m_bridge.objectsAt(m_startWorld);
    if (stack.empty()) return;
    bool stillThere = std::find(stack.begin(), stack.end(), target) != stack.end();
    m_bridge.selectOnly(stillThere ? target : stack.front());
    m_bridge.openObjectSettings();
}

void carbon::InputRouter::pressObject(CCPoint world) {
    // Dragging from an object moves nothing. It keeps the selection when the drag starts on a
    // selected object, so a later move tool can drag it, and otherwise selects as a click would.
    m_lastClick.reset();
    auto stack = m_bridge.objectsAt(world);
    if (this->anySelected(stack)) return;

    if (shiftHeld()) {
        m_bridge.toggle(stack.front());
    }
    else {
        m_bridge.selectOnly(stack.front());
    }
}

CCRect carbon::InputRouter::lassoRect(CCPoint touchPoint) const {
    auto end = m_bridge.toWorld(touchPoint);
    return {
        std::min(m_startWorld.x, end.x),
        std::min(m_startWorld.y, end.y),
        std::abs(end.x - m_startWorld.x),
        std::abs(end.y - m_startWorld.y),
    };
}

void carbon::InputRouter::updateLasso(CCPoint touchPoint) {
    auto rect = this->lassoRect(touchPoint);
    m_lasso->show({
        m_bridge.toScreen({rect.getMinX(), rect.getMinY()}),
        m_bridge.toScreen({rect.getMaxX(), rect.getMinY()}),
        m_bridge.toScreen({rect.getMaxX(), rect.getMaxY()}),
        m_bridge.toScreen({rect.getMinX(), rect.getMaxY()}),
    });
}

void carbon::InputRouter::finishLasso(CCPoint touchPoint) {
    m_lastClick.reset();
    m_lasso->hide();
    m_bridge.selectMany(m_bridge.objectsInRect(this->lassoRect(touchPoint)), shiftHeld());
}

void carbon::InputRouter::beginPaint(CCPoint touchPoint) {
    // What was under the press before anything is placed, for a double-click.
    auto under = m_bridge.objectsAt(m_bridge.toWorld(touchPoint));
    m_paintTarget = under.empty() ? nullptr : under.front();
    m_gesture = Gesture::Paint;
    m_start = touchPoint;
    m_paintLast = touchPoint;
    m_paintMoved = false;
    m_bridge.beginStroke();
    // The press places at once, so a click places one object.
    m_paintStopped = !m_bridge.placeAt(touchPoint);
}

void carbon::InputRouter::paintTo(CCPoint touchPoint) {
    // Disarmed mid-stroke (Esc, the Deselect shortcut): nothing more is placed.
    if (m_paintStopped || m_bridge.armedObjectID() == 0) return;

    // Vanilla places one object per grid cell, at each point it is given. Points along the path
    // at most half a cell apart give every cell the mouse crossed its object, however fast it moved.
    float distance = m_bridge.toWorld(m_paintLast).getDistance(m_bridge.toWorld(touchPoint));
    float step = std::max(m_bridge.gridSize() * kPaintStepPerCell, kMinPaintStep);
    int steps = std::clamp(static_cast<int>(std::ceil(distance / step)), 1, kMaxPaintSteps);

    auto from = m_paintLast;
    m_paintLast = touchPoint;
    for (int i = 1; i <= steps; ++i) {
        auto point = from + (touchPoint - from) * (static_cast<float>(i) / static_cast<float>(steps));
        if (!m_bridge.placeAt(point)) {
            m_paintStopped = true;
            return;
        }
    }
}

void carbon::InputRouter::wrapFieldDragCursor() {
    // The game's window is the foreground one while its button is held.
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId()) return;
    RECT client;
    POINT cursor;
    if (!GetClientRect(window, &client) || !GetCursorPos(&cursor)) return;
    POINT left{client.left, client.top};
    POINT right{client.right, client.bottom};
    ClientToScreen(window, &left);
    ClientToScreen(window, &right);
    LONG width = right.x - left.x;
    if (width <= 4 * kWrapMargin) return;

    // At one edge (or past it, in a window), the cursor jumps to just inside the other one.
    LONG target = 0;
    if (cursor.x >= right.x - kWrapMargin) target = left.x + kWrapMargin + 1;
    else if (cursor.x < left.x + kWrapMargin) target = right.x - kWrapMargin - 2;
    else return;
    if (!SetCursorPos(target, cursor.y)) return;

    // The drag measures from where it began. Moving that point by the jump keeps the value going;
    // the next mouse move reports the cursor where it landed.
    float pointsPerPixel = CCDirector::get()->getWinSize().width / static_cast<float>(width);
    m_fieldStartX += static_cast<float>(target - cursor.x) * pointsPerPixel;
}

void carbon::InputRouter::resetLeft() {
    if (m_gesture == Gesture::Lasso) m_lasso->hide();
    if (m_gesture == Gesture::Paint) m_bridge.endStroke();
    if (m_gesture == Gesture::FieldDrag || m_gesture == Gesture::SliderDrag) m_panel->endDrag();
    if (m_gesture == Gesture::SwatchPress) m_panel->pressCommonColor(std::nullopt);
    if (m_gesture == Gesture::MoveDrag) {
        m_moveControl->setDragged(std::nullopt);
        m_bridge.endTransformDrag();
    }
    m_gesture = Gesture::None;
}
