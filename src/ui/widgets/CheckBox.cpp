#include "ui/widgets/CheckBox.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

using namespace geode::prelude;

carbon::CheckBox* carbon::CheckBox::create(std::string const& text, std::function<void()> onClick) {
    auto ret = new CheckBox();
    if (ret->init(text, std::move(onClick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::CheckBox::init(std::string const& text, std::function<void()> onClick) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_onClick = std::move(onClick);
    this->setAnchorPoint({0.f, 0.f});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    m_label = Label::create(text, theme::fontRegular);
    m_label->setScale(theme::bodyText / theme::fontEm);
    m_label->setAnchorPoint({0.f, 0.5f});
    m_label->setPosition({theme::checkBoxSize + theme::checkBoxGap, theme::panelRowHeight / 2.f});
    this->addChild(m_label);

    float width = theme::checkBoxSize + theme::checkBoxGap + m_label->getScaledContentSize().width;
    this->setContentSize({width, theme::panelRowHeight});
    this->redraw();
    return true;
}

void carbon::CheckBox::redraw() {
    m_drawing->clear();
    float size = theme::checkBoxSize;
    CCRect box{0.f, (theme::panelRowHeight - size) / 2.f, size, size};
    bool on = m_state == State::On;
    bool mixed = m_state == State::Mixed;

    // An option that is on is drawn in the accent (PLAN.md, palette: active toggle).
    auto outline = !m_bEnabled ? theme::border : (on || mixed) ? theme::accent : (m_hovered ? theme::textSecondary : theme::border);
    drawRoundedRect(m_drawing, box, theme::cornerRadius, theme::toColor4F(outline));
    CCRect inner{box.origin.x + theme::dividerWidth, box.origin.y + theme::dividerWidth, size - 2 * theme::dividerWidth, size - 2 * theme::dividerWidth};
    auto fill = theme::toColor4F(m_bSelected ? theme::bgPressed : theme::bgField);
    if (on) fill = theme::toColor4F(theme::accent);
    else if (mixed) fill = theme::toColor4F(theme::accent, theme::accentSoftOpacity);
    drawRoundedRect(m_drawing, inner, theme::cornerRadius, fill);

    auto mark = theme::toColor4F(on ? theme::bgApp : theme::textPrimary);
    CCPoint center{box.getMidX(), box.getMidY()};
    float half = size / 2.f;
    if (on) {
        m_drawing->drawSegment(center + CCPoint{-half * 0.5f, 0.f}, center + CCPoint{-half * 0.1f, -half * 0.4f}, theme::checkMarkStroke, mark);
        m_drawing->drawSegment(center + CCPoint{-half * 0.1f, -half * 0.4f}, center + CCPoint{half * 0.55f, half * 0.45f}, theme::checkMarkStroke, mark);
    }
    else if (mixed) {
        m_drawing->drawSegment(center + CCPoint{-half * 0.45f, 0.f}, center + CCPoint{half * 0.45f, 0.f}, theme::checkMarkStroke, mark);
    }

    m_label->setColor(m_bEnabled ? theme::textPrimary : theme::textDisabled);
}

void carbon::CheckBox::setState(State state) {
    if (m_state == state) return;
    m_state = state;
    this->redraw();
}

void carbon::CheckBox::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::CheckBox::setEnabled(bool enabled) {
    if (m_bEnabled == enabled) return;
    CCMenuItem::setEnabled(enabled);
    this->redraw();
}

void carbon::CheckBox::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::CheckBox::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::CheckBox::activate() {
    if (m_bEnabled && m_onClick) m_onClick();
}
