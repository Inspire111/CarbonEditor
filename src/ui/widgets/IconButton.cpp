#include "ui/widgets/IconButton.hpp"

#include "core/Theme.hpp"

using namespace geode::prelude;

namespace {
    ccColor3B mix(ccColor3B from, ccColor3B to, float t) {
        auto channel = [t](GLubyte a, GLubyte b) {
            return static_cast<GLubyte>(a + (b - a) * t + 0.5f);
        };
        return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b)};
    }
}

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
    m_iconSize = theme::iconSize;
    m_activeColor = theme::accent;
    m_onClick = std::move(onClick);

    this->setContentSize({size, size});
    this->setAnchorPoint({0.5f, 0.5f});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    this->updateSprite();
    return true;
}

void carbon::IconButton::updateSprite() {
    if (m_sprite) {
        m_sprite->removeFromParent();
        m_sprite = nullptr;
    }
    m_sprite = createIconSprite(m_icon, m_iconSize);
    if (m_sprite) {
        m_sprite->setPosition({m_size / 2.f, m_size / 2.f});
        this->addChild(m_sprite, 1);
    }
    this->redraw();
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

    // Eased so the flash is bright at first and settles quickly.
    float pulse = m_bEnabled && !m_bSelected ? m_pulse * m_pulse : 0.f;
    if (pulse > 0.f) {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::accent, theme::pulseOpacity * pulse));
    }

    auto color = !m_bEnabled ? theme::textDisabled : m_active ? m_activeColor : theme::textPrimary;
    if (pulse > 0.f) color = mix(color, theme::accent, pulse);
    // White images take the color as a tint; drawn icons are drawn in it.
    if (m_sprite) m_sprite->setColor(color);
    else drawIcon(m_drawing, m_icon, {m_size / 2.f, m_size / 2.f}, m_iconSize, theme::toColor4F(color));
}

void carbon::IconButton::setIcon(Icon icon) {
    if (m_icon == icon) return;
    m_icon = icon;
    this->updateSprite();
}

void carbon::IconButton::setIconSize(float size) {
    if (m_iconSize == size) return;
    m_iconSize = size;
    this->updateSprite();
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
    if (!m_bEnabled || !m_onClick) return;
    m_onClick();
    if (m_pulseOnClick) {
        m_pulse = 1.f;
        this->scheduleUpdate();
        this->redraw();
    }
}

void carbon::IconButton::update(float dt) {
    m_pulse = std::max(0.f, m_pulse - dt / theme::pulseDuration);
    if (m_pulse == 0.f) this->unscheduleUpdate();
    this->redraw();
}
