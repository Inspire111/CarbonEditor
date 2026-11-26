#include "input/InputRouter.hpp"

#include "core/EditorBridge.hpp"
#include "input/HitTest.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/LassoOverlay.hpp"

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

    using MouseButton = MouseInputData::Button;

    bool shiftHeld() {
        return CCKeyboardDispatcher::get()->getShiftKeyPressed();
    }
}

carbon::InputRouter::InputRouter(EditorBridge& bridge, HitTest const& hitTest, LassoOverlay* lasso, ContextMenu* menu)
    : m_bridge(bridge), m_hitTest(hitTest), m_lasso(lasso), m_menu(menu) {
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
    // on any outside press needs. They fire for the whole game, but only act while the menu is open.
    m_listeners.push_back(MouseInputEvent().listen([this](MouseInputData& data) {
        return this->onMouseButton(data);
    }, kPriority));
    m_listeners.push_back(MouseMoveEvent().listen([this](int32_t, int32_t) {
        if (m_menu->isOpen()) m_menu->hover(geode::cocos::getMousePos());
        return ListenerResult::Propagate;
    }, kPriority));
    m_listeners.push_back(KeyboardInputEvent(KEY_Escape).listen([this](KeyboardInputData& data) {
        return this->onEscape(data);
    }, kPriority));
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

    // Carbon's buttons take their own clicks through their menus. A click anywhere else on
    // Carbon's UI (the rail's background, say) does nothing, in every state.
    if (m_hitTest.isMouseOverCarbonUI()) {
        if (button == MouseButton::Left) {
            this->resetLeft();
            m_gesture = Gesture::OverUI;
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
            // Vanilla keeps MB1 outside Edit mode (its Build, Delete and View tabs).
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
    if (!press || !m_menu->isOpen()) return ListenerResult::Propagate;

    // Any press outside the menu closes it; a right press then reopens it where it was pressed.
    // While a row is held down, other buttons leave the menu alone.
    if (m_menu->contains(geode::cocos::getMousePos())) return ListenerResult::Propagate;
    if (data.button != MouseButton::Left && m_leftDown) return ListenerResult::Propagate;
    m_menu->close();
    if (data.button == MouseButton::Left) m_leftClosedMenu = true;
    return ListenerResult::Propagate;
}

bool carbon::InputRouter::onEscape(KeyboardInputData& data) {
    using Action = KeyboardInputData::Action;
    if (data.action == Action::Press && m_menu->isOpen()) {
        m_menu->close();
        m_escapeOwned = true;
        return ListenerResult::Stop;
    }
    // Vanilla never saw that press, so it doesn't see the rest of it either.
    if (m_escapeOwned) {
        if (data.action == Action::Release) m_escapeOwned = false;
        return ListenerResult::Stop;
    }
    return ListenerResult::Propagate;
}

void carbon::InputRouter::openContextMenu(CCPoint touchPoint) {
    auto world = m_bridge.toWorld(touchPoint);
    auto stack = m_bridge.objectsAt(world);
    // Right-clicking the selection keeps it; right-clicking any other object selects it first.
    if (!stack.empty() && !this->anySelected(stack)) m_bridge.selectOnly(stack.front());
    m_menu->open(geode::cocos::getMousePos(), world, !stack.empty());
}

bool carbon::InputRouter::anySelected(std::vector<GameObject*> const& stack) const {
    return std::any_of(stack.begin(), stack.end(), [this](GameObject* object) {
        return m_bridge.isSelected(object);
    });
}

void carbon::InputRouter::click(CCPoint world) {
    auto stack = m_bridge.objectsAt(world);

    if (stack.empty()) {
        // Shift-clicking empty space keeps the selection.
        if (!shiftHeld()) m_bridge.deselectAll();
        return;
    }

    if (shiftHeld()) {
        m_bridge.toggle(stack.front());
        return;
    }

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

void carbon::InputRouter::pressObject(CCPoint world) {
    // Dragging from an object moves nothing. It keeps the selection when the drag starts on a
    // selected object, so a later move tool can drag it, and otherwise selects as a click would.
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
    m_lasso->hide();
    m_bridge.selectMany(m_bridge.objectsInRect(this->lassoRect(touchPoint)), shiftHeld());
}

void carbon::InputRouter::resetLeft() {
    if (m_gesture == Gesture::Lasso) m_lasso->hide();
    m_gesture = Gesture::None;
}
