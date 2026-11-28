#include "ui/widgets/Disclosure.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

using namespace geode::prelude;

carbon::Disclosure* carbon::Disclosure::create(std::string const& title, float width, std::function<void()> onClick) {
    auto ret = new Disclosure();
    if (ret->init(title, width, std::move(onClick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::Disclosure::init(std::string const& title, float width, std::function<void()> onClick) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_onClick = std::move(onClick);
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize({width, theme::panelRowHeight});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    // The title starts where the chevron's box ends, as in the drawer's section headers.
    m_title = Label::create(title, theme::fontRegular);
    m_title->setScale(theme::bodyText / theme::fontEm);
    m_title->setAnchorPoint({0.f, 0.5f});
    m_title->setPosition({theme::disclosureIconSize + theme::checkBoxGap, theme::panelRowHeight / 2.f});
    this->addChild(m_title);

    this->redraw();
    return true;
}

void carbon::Disclosure::redraw() {
    m_drawing->clear();
    auto size = this->getContentSize();
    if (m_bEnabled && (m_bSelected || m_hovered)) {
        auto fill = m_bSelected ? theme::bgPressed : theme::bgHover;
        drawRoundedRect(m_drawing, {0.f, 0.f, size.width, size.height}, theme::cornerRadius, theme::toColor4F(fill));
    }
    auto color = m_bEnabled ? theme::textSecondary : theme::textDisabled;
    drawIcon(
        m_drawing, m_open ? Icon::ChevronDown : Icon::ChevronRight,
        {theme::disclosureIconSize / 2.f, size.height / 2.f}, theme::disclosureIconSize, theme::toColor4F(color)
    );
    m_title->setColor(m_bEnabled ? theme::textPrimary : theme::textDisabled);
}

void carbon::Disclosure::setOpen(bool open) {
    if (m_open == open) return;
    m_open = open;
    this->redraw();
}

void carbon::Disclosure::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::Disclosure::setEnabled(bool enabled) {
    if (m_bEnabled == enabled) return;
    CCMenuItem::setEnabled(enabled);
    this->redraw();
}

void carbon::Disclosure::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::Disclosure::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::Disclosure::activate() {
    if (m_bEnabled && m_onClick) m_onClick();
}
