#include "ui/widgets/ColorSwatch.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

using namespace geode::prelude;

carbon::ColorSwatch* carbon::ColorSwatch::create(ccColor3B fill, std::function<void()> onClick) {
    auto ret = new ColorSwatch();
    if (ret->init(fill, std::move(onClick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::ColorSwatch::init(ccColor3B fill, std::function<void()> onClick) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_onClick = std::move(onClick);
    m_fill = fill;
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize({theme::swatchWidth, theme::swatchHeight});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    this->redraw();
    return true;
}

void carbon::ColorSwatch::redraw() {
    m_drawing->clear();
    auto size = this->getContentSize();
    CCRect bounds{0.f, 0.f, size.width, size.height};

    // The picked box is outlined in the accent; a hovered one gets a lighter outline. The outline
    // keeps a black box visible on the panel.
    float outlineWidth = m_picked ? theme::swatchOutline : theme::dividerWidth;
    auto outline = m_picked && m_bEnabled ? theme::accent
        : (m_hovered && m_bEnabled ? theme::textSecondary : theme::border);
    drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(outline));
    CCRect inner{outlineWidth, outlineWidth, size.width - 2 * outlineWidth, size.height - 2 * outlineWidth};
    float opacity = m_bEnabled ? 1.f : theme::disabledColorOpacity;
    // Greyed out, the box fades into the panel instead of to transparent.
    drawRoundedRect(m_drawing, inner, theme::cornerRadius, theme::toColor4F(theme::bgPanel));
    drawRoundedRect(m_drawing, inner, theme::cornerRadius, theme::toColor4F(m_fill, opacity));
    if (m_bSelected && m_bEnabled) {
        drawRoundedRect(m_drawing, inner, theme::cornerRadius, theme::toColor4F(theme::bgApp, theme::cellPressedOpacity));
    }
}

void carbon::ColorSwatch::setFill(ccColor3B fill) {
    if (m_fill.r == fill.r && m_fill.g == fill.g && m_fill.b == fill.b) return;
    m_fill = fill;
    this->redraw();
}

void carbon::ColorSwatch::setPicked(bool picked) {
    if (m_picked == picked) return;
    m_picked = picked;
    this->redraw();
}

void carbon::ColorSwatch::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::ColorSwatch::setEnabled(bool enabled) {
    if (m_bEnabled == enabled) return;
    CCMenuItem::setEnabled(enabled);
    this->redraw();
}

void carbon::ColorSwatch::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::ColorSwatch::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::ColorSwatch::activate() {
    if (m_bEnabled && m_onClick) m_onClick();
}
