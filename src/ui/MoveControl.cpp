#include "ui/MoveControl.hpp"

#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    float dot(CCPoint a, CCPoint b) {
        return a.x * b.x + a.y * b.y;
    }

    // A unit vector, or the fallback for a zero one.
    CCPoint unit(CCPoint vector, CCPoint fallback) {
        float length = std::sqrt(dot(vector, vector));
        return length > 0.0001f ? CCPoint{vector.x / length, vector.y / length} : fallback;
    }

    void drawArrow(CCDrawNode* node, CCPoint center, CCPoint axis, ccColor4F color) {
        namespace theme = carbon::theme;
        CCPoint normal{-axis.y, axis.x};
        auto tip = center + axis * theme::moveArrowLength;
        auto base = tip - axis * theme::moveArrowHeadLength;
        auto start = center + axis * (theme::moveCenterSize / 2.f + 1.f);
        node->drawSegment(start, base, theme::moveArrowStroke, color);
        CCPoint head[] = {tip, base + normal * theme::moveArrowHeadWidth, base - normal * theme::moveArrowHeadWidth};
        node->drawPolygon(head, 3, color, 0.f, color);
    }
}

carbon::MoveControl::MoveControl(EditorBridge& bridge) : m_bridge(bridge) {}

carbon::MoveControl* carbon::MoveControl::create(EditorBridge& bridge) {
    auto ret = new MoveControl(bridge);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::MoveControl::init() {
    if (!CCDrawNode::init()) return false;
    this->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->setVisible(false);
    this->scheduleUpdate();
    return true;
}

void carbon::MoveControl::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    if (!active) {
        m_hovered.reset();
        m_dragged.reset();
    }
    this->update(0.f);
}

void carbon::MoveControl::update(float) {
    auto stamp = m_bridge.selectionStamp();
    bool selected = stamp.single || stamp.count > 0;
    // Like vanilla's controls, it goes away for good when nothing is selected. One of vanilla's
    // controls opening (its own keybinds can open them) closes it too: one control at a time.
    using Control = EditorBridge::Control;
    bool vanillaShown = m_bridge.isShown(Control::Warp) || m_bridge.isShown(Control::Rotate) || m_bridge.isShown(Control::Scale);
    if (m_active && (!selected || vanillaShown)) {
        m_active = false;
        m_hovered.reset();
        m_dragged.reset();
    }
    m_shown = m_active && !m_bridge.isPlaytesting();
    this->setVisible(m_shown);
    if (!m_shown) return;

    // At the selection's center, with the level's axes as the camera shows them.
    auto world = m_bridge.selectionCenter();
    m_center = m_bridge.toScreen(world);
    m_axisX = unit(m_bridge.toScreen(world + CCPoint{1.f, 0.f}) - m_center, {1.f, 0.f});
    m_axisY = unit(m_bridge.toScreen(world + CCPoint{0.f, 1.f}) - m_center, {0.f, 1.f});
    this->redraw();
}

void carbon::MoveControl::redraw() {
    this->clear();
    auto colorFor = [this](Handle handle, ccColor3B color) {
        bool lit = m_dragged ? m_dragged == handle : m_hovered == handle;
        return theme::toColor4F(lit ? theme::accent : color);
    };
    drawArrow(this, m_center, m_axisX, colorFor(Handle::X, theme::axisX));
    drawArrow(this, m_center, m_axisY, colorFor(Handle::Y, theme::axisY));

    float half = theme::moveCenterSize / 2.f;
    CCPoint square[] = {
        m_center - m_axisX * half - m_axisY * half,
        m_center + m_axisX * half - m_axisY * half,
        m_center + m_axisX * half + m_axisY * half,
        m_center - m_axisX * half + m_axisY * half,
    };
    auto center = colorFor(Handle::Both, theme::textPrimary);
    this->drawPolygon(square, 4, theme::toColor4F(theme::bgApp, 0.5f), theme::moveArrowStroke, center);
}

std::optional<carbon::MoveControl::Handle> carbon::MoveControl::handleAt(CCPoint screenPoint) const {
    if (!m_shown) return std::nullopt;
    auto offset = screenPoint - m_center;
    float half = theme::moveCenterSize / 2.f + 1.f;
    if (std::abs(dot(offset, m_axisX)) <= half && std::abs(dot(offset, m_axisY)) <= half) return Handle::Both;

    auto onArrow = [&](CCPoint axis) {
        CCPoint normal{-axis.y, axis.x};
        float along = dot(offset, axis);
        float across = std::abs(dot(offset, normal));
        float reach = along >= theme::moveArrowLength - theme::moveArrowHeadLength
            ? std::max(theme::moveHandleReach, theme::moveArrowHeadWidth + 1.f)
            : theme::moveHandleReach;
        return along >= half - 1.f && along <= theme::moveArrowLength + 1.f && across <= reach;
    };
    if (onArrow(m_axisX)) return Handle::X;
    if (onArrow(m_axisY)) return Handle::Y;
    return std::nullopt;
}

void carbon::MoveControl::setHovered(std::optional<Handle> handle) {
    if (m_hovered == handle) return;
    m_hovered = handle;
    if (m_shown) this->redraw();
}

void carbon::MoveControl::setDragged(std::optional<Handle> handle) {
    if (m_dragged == handle) return;
    m_dragged = handle;
    if (m_shown) this->redraw();
}
