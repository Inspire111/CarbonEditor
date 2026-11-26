#include "ui/widgets/IconButton.hpp"

#include "core/Theme.hpp"

using namespace geode::prelude;

carbon::IconButton* carbon::IconButton::create(Icon icon, float size, std::function<void()> onClick) {
    auto ret = new IconButton();
    if (ret->init(icon, size, std::move(onClick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::IconButton::init(Icon icon, float size, std::function<void()> onClick) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_icon = icon;
    m_size = size;
    m_activeColor = theme::accent;
    m_onClick = std::move(onClick);

    this->setContentSize({size, size});
    this->setAnchorPoint({0.5f, 0.5f});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    this->redraw();
    return true;
}

void carbon::IconButton::redraw() {
    m_drawing->clear();

    CCRect bounds{0.f, 0.f, m_size, m_size};
    if (m_bEnabled && m_bSelected) {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::bgPressed));
    }
    else if (m_bEnabled && m_active) {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(m_activeColor, theme::accentSoftOpacity));
    }

    auto color = !m_bEnabled ? theme::textDisabled : m_active ? m_activeColor : theme::textPrimary;
    drawIcon(m_drawing, m_icon, {m_size / 2.f, m_size / 2.f}, theme::iconSize, theme::toColor4F(color));
}

void carbon::IconButton::setIcon(Icon icon) {
    if (m_icon == icon) return;
    m_icon = icon;
    this->redraw();
}

void carbon::IconButton::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    this->redraw();
}

void carbon::IconButton::setActiveColor(ccColor3B color) {
    m_activeColor = color;
    this->redraw();
}

void carbon::IconButton::setEnabled(bool enabled) {
    if (m_bEnabled == enabled) return;
    CCMenuItem::setEnabled(enabled);
    this->redraw();
}

void carbon::IconButton::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::IconButton::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::IconButton::activate() {
    if (m_bEnabled && m_onClick) m_onClick();
}
