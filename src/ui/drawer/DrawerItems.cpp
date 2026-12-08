#include "ui/drawer/DrawerItems.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"
#include "ui/drawer/Drawer.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    constexpr ccColor4F kNoColor{0.f, 0.f, 0.f, 0.f};

    // Room for the chevron at the start of a section header.
    constexpr float kChevronSlot = carbon::theme::chevronSize + 3.f;
    constexpr float kCountGap = 3.f;  // between a section's title and its count
}

carbon::NodeMirror* carbon::NodeMirror::create(CCNode* target, float size) {
    auto ret = new NodeMirror();
    if (ret->init()) {
        ret->m_target = target;
        ret->setContentSize({size, size});
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void carbon::NodeMirror::visit() {
    // Drawn whether or not it is in the node tree now: a tab may keep the buttons of pages it
    // isn't showing out of it.
    if (!this->isVisible() || !m_target || !m_target->isVisible()) return;

    auto box = this->getContentSize();
    auto size = m_target->getContentSize();
    float scaleX = m_target->getScaleX();
    float scaleY = m_target->getScaleY();
    float longest = std::max(size.width * std::abs(scaleX), size.height * std::abs(scaleY));
    if (longest <= 0.f) return;
    float fit = std::min(box.width, box.height) / longest;

    // The node draws with its own transform, which puts its anchor point at its position. Taking
    // its position back out, and the anchor point's offset from its middle, puts its middle here.
    auto anchor = m_target->isIgnoreAnchorPointForPosition() ? CCPoint{0.f, 0.f} : m_target->getAnchorPoint();
    auto position = m_target->getPosition();
    CCPoint middle{(0.5f - anchor.x) * size.width * scaleX, (0.5f - anchor.y) * size.height * scaleY};

    kmGLPushMatrix();
    this->transform();
    kmGLTranslatef(box.width / 2.f, box.height / 2.f, 0.f);
    kmGLScalef(fit, fit, 1.f);
    kmGLTranslatef(-position.x - middle.x, -position.y - middle.y, 0.f);
    m_target->visit();
    kmGLPopMatrix();
}

carbon::ObjectCell* carbon::ObjectCell::create(Drawer* owner, int objectID, CCNode* icon) {
    auto ret = new ObjectCell();
    if (ret->init(owner, objectID, icon)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

carbon::ObjectCell* carbon::ObjectCell::createButton(Drawer* owner, CCMenuItem* button, std::string name, std::string note) {
    auto ret = new ObjectCell();
    ret->m_button = button;
    ret->m_buttonName = std::move(name);
    ret->m_buttonNote = std::move(note);
    // The button drawn where an object's picture would be, at the same size.
    auto icon = NodeMirror::create(button, theme::cellSize - 2 * theme::cellIconInset);
    if (ret->init(owner, 0, icon)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::ObjectCell::init(Drawer* owner, int objectID, CCNode* icon) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_owner = owner;
    m_objectID = objectID;
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize({theme::cellSize, theme::cellSize});

    float center = theme::cellSize / 2.f;
    if (icon) {
        // Vanilla's button, shrunk to fit inside the cell with its proportions kept.
        auto size = icon->getContentSize();
        float longest = std::max(size.width, size.height);
        float fit = theme::cellSize - 2 * theme::cellIconInset;
        icon->setScale(longest > 0.f ? fit / longest : 1.f);
        icon->setAnchorPoint({0.5f, 0.5f});
        icon->setPosition({center, center});
        this->addChild(icon);
    }
    else {
        auto label = Label::create(std::to_string(objectID), theme::fontRegular);
        label->setScale(theme::smallText / theme::fontEm);
        label->setColor(theme::textSecondary);
        label->setPosition({center, center});
        this->addChild(label);
    }

    m_overlay = CCDrawNode::create();
    m_overlay->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_overlay, 1);

    this->redraw();
    return true;
}

void carbon::ObjectCell::redraw() {
    m_overlay->clear();
    CCRect bounds{0.f, 0.f, theme::cellSize, theme::cellSize};

    if (m_bSelected) {
        m_overlay->drawRect(bounds, ccc4f(0.f, 0.f, 0.f, theme::cellPressedOpacity), 0.f, kNoColor);
    }
    // The armed object is the one thing drawn in the accent color.
    if (m_armed) {
        m_overlay->drawRect(
            bounds, theme::toColor4F(theme::accent, theme::accentSoftOpacity),
            theme::cellArmedOutline, theme::toColor4F(theme::accent), BorderAlignment::Inside
        );
    }
    else if (m_hovered) {
        m_overlay->drawRect(bounds, kNoColor, theme::cellHoverOutline, theme::toColor4F(theme::textSecondary), BorderAlignment::Inside);
    }
    // The keyboard highlight goes over both, so it stays visible on the armed cell.
    if (m_highlighted) {
        m_overlay->drawRect(bounds, kNoColor, theme::cellHighlightOutline, theme::toColor4F(theme::textPrimary), BorderAlignment::Inside);
    }

    if (m_favorite) {
        // A folded corner at the top right.
        float size = theme::cellSize;
        float mark = theme::favoriteMarkSize;
        CCPoint corner[] = {{size - mark, size}, {size, size}, {size, size - mark}};
        m_overlay->drawPolygon(corner, 3, theme::toColor4F(theme::textPrimary), 0.f, kNoColor);
    }
}

void carbon::ObjectCell::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::ObjectCell::setArmed(bool armed) {
    if (m_armed == armed) return;
    m_armed = armed;
    this->redraw();
}

void carbon::ObjectCell::setFavorite(bool favorite) {
    if (m_favorite == favorite) return;
    m_favorite = favorite;
    this->redraw();
}

void carbon::ObjectCell::setHighlighted(bool highlighted) {
    if (m_highlighted == highlighted) return;
    m_highlighted = highlighted;
    this->redraw();
}

void carbon::ObjectCell::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::ObjectCell::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::ObjectCell::activate() {
    if (m_bEnabled) m_owner->onCellClicked(this);
}

carbon::SectionHeader* carbon::SectionHeader::create(Drawer* owner, std::size_t section, std::string const& title) {
    auto ret = new SectionHeader();
    if (ret->init(owner, section, title)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::SectionHeader::init(Drawer* owner, std::size_t section, std::string const& title) {
    if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

    m_owner = owner;
    m_section = section;
    this->setAnchorPoint({0.f, 0.f});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    float middle = theme::sectionHeaderHeight / 2.f;
    m_title = Label::create(title, theme::fontSemibold);
    m_title->setScale(theme::sectionTitle / theme::fontEm);
    m_title->setColor(theme::textPrimary);
    m_title->setAnchorPoint({0.f, 0.5f});
    m_title->setPosition({kChevronSlot, middle});
    this->addChild(m_title);

    m_count = Label::create("", theme::fontRegular);
    m_count->setScale(theme::smallText / theme::fontEm);
    m_count->setColor(theme::textSecondary);
    m_count->setAnchorPoint({0.f, 0.5f});
    m_count->setPosition({kChevronSlot + m_title->getScaledContentSize().width + kCountGap, middle});
    this->addChild(m_count);

    this->setWidth(theme::cellSize);
    return true;
}

void carbon::SectionHeader::setWidth(float width) {
    if (this->getContentSize().width == width) return;
    this->setContentSize({width, theme::sectionHeaderHeight});
    this->redraw();
}

void carbon::SectionHeader::setCount(std::size_t count) {
    if (m_countValue == count) return;
    m_countValue = count;
    m_count->setString(std::to_string(count).c_str());
}

void carbon::SectionHeader::setState(bool collapsible, bool expanded) {
    if (m_collapsible == collapsible && m_expanded == expanded) return;
    m_collapsible = collapsible;
    m_expanded = expanded;
    this->setEnabled(collapsible);
    this->redraw();
}

void carbon::SectionHeader::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

void carbon::SectionHeader::redraw() {
    m_drawing->clear();
    auto size = this->getContentSize();
    CCRect bounds{0.f, 0.f, size.width, size.height};

    if (m_collapsible && m_bSelected) {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::bgPressed));
    }
    else if (m_collapsible && m_hovered) {
        drawRoundedRect(m_drawing, bounds, theme::cornerRadius, theme::toColor4F(theme::bgHover));
    }

    if (m_collapsible) {
        drawIcon(
            m_drawing, m_expanded ? Icon::ChevronDown : Icon::ChevronRight,
            {kChevronSlot / 2.f, size.height / 2.f}, theme::chevronSize, theme::toColor4F(theme::textSecondary)
        );
    }
}

void carbon::SectionHeader::selected() {
    CCMenuItem::selected();
    this->redraw();
}

void carbon::SectionHeader::unselected() {
    CCMenuItem::unselected();
    this->redraw();
}

void carbon::SectionHeader::activate() {
    if (m_bEnabled && m_collapsible) m_owner->toggleSection(m_section);
}
