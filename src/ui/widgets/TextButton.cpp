#include "ui/widgets/TextButton.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <algorithm>

using namespace geode::prelude;

carbon::TextButton* carbon::TextButton::create(std::string const& text, std::function<void()> onClick, float width) {
    auto ret = new TextButton();
    if (ret->init(text, std::move(onClick), width)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::TextButton::init(std::string const& text, std::function<void()> onClick, float width) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_onClick = std::move(onClick);
    this->setAnchorPoint({0.f, 0.f});

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    m_label = Label::create(text, theme::fontRegular);
    m_label->setScale(theme::bodyText / theme::fontEm);
    m_label->setAnchorPoint({0.5f, 0.5f});
    this->addChild(m_label);

    this->setWidth(width > 0.f ? width : this->naturalWidth());
    return true;
}

float carbon::TextButton::naturalWidth() const {
    return m_label->getScaledContentSize().width + 2 * theme::panelButtonPaddingX;
}

void carbon::TextButton::setWidth(float width) {
    this->setContentSize({width, theme::panelButtonHeight});
    m_label->setPosition({width / 2.f, theme::panelButtonHeight / 2.f});
    this->redraw();
}

void carbon::TextButton::redraw() {
    m_background->clear();
    auto size = this->getContentSize();
    CCRect bounds{0.f, 0.f, size.width, size.height};

    auto fill = theme::bgSection;
    if (m_bEnabled && m_bSelected) fill = theme::bgPressed;
    else if (m_bEnabled && m_hovered) fill = theme::bgHover;
    drawRoundedRect(m_background, bounds, theme::cornerRadius, theme::toColor4F(fill));
    // The chosen option gets the soft accent over its fill.
    if (m_active) {
        drawRoundedRect(m_background, bounds, theme::cornerRadius, theme::toColor4F(theme::accent, theme::accentSoftOpacity));
    }

    m_label->setColor(m_bEnabled ? theme::textPrimary : theme::textDisabled);
}

void carbon::TextButton::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::TextButton::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    this->redraw();
}

void carbon::TextButton::setEnabled(bool enabled) {
    if (m_bEnabled == enabled) return;
    CCMenuItem::setEnabled(enabled);
    this->redraw();
}

void carbon::TextButton::selected() {
    CCMenuItem::selected();
    this->redraw();
    if (m_bEnabled && m_onPress) m_onPress();
}

void carbon::TextButton::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::TextButton::activate() {
    if (m_bEnabled && m_onClick) m_onClick();
}
