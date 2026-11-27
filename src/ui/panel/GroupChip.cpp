#include "ui/panel/GroupChip.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"
#include "ui/panel/Panel.hpp"

using namespace geode::prelude;

carbon::GroupChip* carbon::GroupChip::create(Panel* owner, int group, bool partial, bool parent) {
    auto ret = new GroupChip();
    if (ret->init(owner, group, partial, parent)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::GroupChip::init(Panel* owner, int group, bool partial, bool parent) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_owner = owner;
    m_group = group;
    m_partial = partial;
    m_parent = parent;
    this->setAnchorPoint({0.f, 0.f});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    m_label = Label::create(std::to_string(group), theme::fontRegular);
    m_label->setScale(theme::bodyText / theme::fontEm);
    m_label->setAnchorPoint({0.f, 0.5f});
    m_label->setPosition({theme::chipPaddingX, theme::chipHeight / 2.f});
    this->addChild(m_label);

    float width = theme::chipPaddingX + m_label->getScaledContentSize().width + theme::chipCloseGap
        + theme::chipCloseSize + theme::chipPaddingX;
    this->setContentSize({width, theme::chipHeight});
    this->redraw();
    return true;
}

CCRect carbon::GroupChip::crossRect() const {
    // The cross and the padding around it, so it is easy to hit.
    float width = theme::chipCloseSize + theme::chipCloseGap / 2.f + theme::chipPaddingX;
    auto size = this->getContentSize();
    return {size.width - width, 0.f, width, size.height};
}

void carbon::GroupChip::redraw() {
    m_drawing->clear();
    auto size = this->getContentSize();
    CCRect bounds{0.f, 0.f, size.width, size.height};

    auto fill = m_partial ? theme::bgPanel : theme::bgSection;
    if (m_bSelected) fill = theme::bgPressed;
    else if (m_overChip) fill = theme::bgHover;
    CCRect inner{theme::dividerWidth, theme::dividerWidth, size.width - 2 * theme::dividerWidth, size.height - 2 * theme::dividerWidth};

    if (m_parent) {
        // A group the object is the parent of is drawn in the accent.
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::accent));
        CCRect fillRect{
            theme::parentChipOutline, theme::parentChipOutline,
            size.width - 2 * theme::parentChipOutline, size.height - 2 * theme::parentChipOutline,
        };
        drawRoundedRect(m_drawing, fillRect, theme::cornerRadius, theme::toColor4F(fill));
        drawRoundedRect(m_drawing, fillRect, theme::cornerRadius, theme::toColor4F(theme::accent, theme::accentSoftOpacity));
    }
    else if (m_partial) {
        // Groups only some selected objects are in get an outline instead of a fill.
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::border));
        drawRoundedRect(m_drawing, inner, theme::cornerRadius, theme::toColor4F(fill));
    }
    else {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(fill));
    }
    m_label->setColor(m_parent ? theme::accent : m_partial ? theme::textSecondary : theme::textPrimary);

    // The cross, brighter while the mouse is on it.
    float half = theme::chipCloseSize / 2.f;
    CCPoint center{size.width - theme::chipPaddingX - half, size.height / 2.f};
    auto color = theme::toColor4F(m_overCross ? theme::textPrimary : theme::textSecondary);
    float stroke = theme::iconStroke * 0.8f;
    m_drawing->drawSegment(center + CCPoint{-half, -half}, center + CCPoint{half, half}, stroke, color);
    m_drawing->drawSegment(center + CCPoint{-half, half}, center + CCPoint{half, -half}, stroke, color);
}

void carbon::GroupChip::setHover(bool overChip, bool overCross) {
    if (m_overChip == overChip && m_overCross == overCross) return;
    m_overChip = overChip;
    m_overCross = overCross;
    this->redraw();
}

void carbon::GroupChip::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::GroupChip::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::GroupChip::activate() {
    if (m_bEnabled) m_owner->onChipClicked(this);
}
