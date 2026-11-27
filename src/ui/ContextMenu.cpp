#include "ui/ContextMenu.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <Geode/ui/Label.hpp>

#include <algorithm>

using namespace geode::prelude;

using EditAction = carbon::EditorBridge::EditAction;

namespace {
    // The rows over an object, in order; a divider follows the last row of each group but the last.
    struct RowSpec {
        EditAction action;
        char const* text;
        bool endsGroup;
    };

    constexpr RowSpec kRows[] = {
        {EditAction::Deselect, "Deselect", false},
        {EditAction::GoToLayer, "Go To Layer", true},
        {EditAction::Copy, "Copy", false},
        {EditAction::Paste, "Paste", false},
        {EditAction::Duplicate, "Duplicate", true},
        {EditAction::CopyValues, "Copy Values", false},
        {EditAction::PasteState, "Paste State", false},
        {EditAction::PasteColor, "Paste Color", false},
    };

    // Ahead of the rail's and layer bar's menus (CCMenu's default is -128), so a row that overlaps
    // them still takes its own clicks.
    constexpr int kTouchPriority = -129;
}

namespace carbon {
    // One row: the action's name on the left and its keybind on the right. A menu item, so the
    // context menu's CCMenu handles its clicks.
    class ContextMenuRow : public CCMenuItem {
    public:
        static ContextMenuRow* create(ContextMenu* owner, EditAction action, char const* text) {
            auto ret = new ContextMenuRow();
            if (ret->init(owner, action, text)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        EditAction action() const { return m_action; }

        void setShortcut(std::string const& text) {
            if (text == m_shortcutText) return;
            m_shortcutText = text;
            m_shortcut->setString(text.c_str());
        }

        // The width the label and keybind need, padding included.
        float naturalWidth() const {
            float width = 2 * theme::menuPaddingX + m_label->getScaledContentSize().width;
            if (!m_shortcutText.empty()) {
                width += theme::menuShortcutGap + m_shortcut->getScaledContentSize().width;
            }
            return width;
        }

        void setWidth(float width) {
            this->setContentSize({width, theme::menuRowHeight});
            m_shortcut->setPosition({width - theme::menuPaddingX, theme::menuRowHeight / 2.f});
            this->redraw();
        }

        void setHovered(bool hovered) {
            if (m_hovered == hovered) return;
            m_hovered = hovered;
            this->redraw();
        }

        void setEnabled(bool enabled) override {
            if (m_bEnabled == enabled) return;
            CCMenuItem::setEnabled(enabled);
            this->redraw();
        }

        void selected() override {
            CCMenuItem::selected();
            this->redraw();
        }

        void unselected() override {
            CCMenuItem::unselected();
            this->redraw();
        }

        void activate() override {
            if (m_bEnabled) m_owner->runAction(m_action);
        }

    private:
        bool init(ContextMenu* owner, EditAction action, char const* text) {
            if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

            m_owner = owner;
            m_action = action;
            this->setAnchorPoint({0.f, 0.f});

            m_highlight = CCDrawNode::create();
            m_highlight->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            this->addChild(m_highlight);

            m_label = Label::create(text, theme::fontRegular);
            m_label->setScale(theme::bodyText / theme::fontEm);
            m_label->setAnchorPoint({0.f, 0.5f});
            m_label->setPosition({theme::menuPaddingX, theme::menuRowHeight / 2.f});
            this->addChild(m_label);

            m_shortcut = Label::create("", theme::fontRegular);
            m_shortcut->setScale(theme::smallText / theme::fontEm);
            m_shortcut->setAnchorPoint({1.f, 0.5f});
            this->addChild(m_shortcut);

            this->setWidth(theme::menuMinWidth);
            return true;
        }

        void redraw() {
            m_highlight->clear();
            auto size = this->getContentSize();
            CCRect bounds{theme::menuRowInset, 0.f, size.width - 2 * theme::menuRowInset, size.height};
            if (m_bEnabled && m_bSelected) {
                drawRoundedRect(m_highlight, bounds, theme::cornerRadius, theme::toColor4F(theme::bgPressed));
            }
            else if (m_bEnabled && m_hovered) {
                drawRoundedRect(m_highlight, bounds, theme::cornerRadius, theme::toColor4F(theme::bgHover));
            }

            m_label->setColor(m_bEnabled ? theme::textPrimary : theme::textDisabled);
            m_shortcut->setColor(m_bEnabled ? theme::textSecondary : theme::textDisabled);
        }

        ContextMenu* m_owner = nullptr;  // the menu holding this row, which outlives it
        EditAction m_action = EditAction::Deselect;
        CCDrawNode* m_highlight = nullptr;
        Label* m_label = nullptr;
        Label* m_shortcut = nullptr;
        std::string m_shortcutText;
        bool m_hovered = false;
    };
}

carbon::ContextMenu::ContextMenu(EditorBridge& bridge) : m_bridge(bridge) {}

carbon::ContextMenu* carbon::ContextMenu::create(EditorBridge& bridge) {
    auto ret = new ContextMenu(bridge);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::ContextMenu::init() {
    if (!CCNode::init()) return false;

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    this->addChild(m_menu);

    // Every row is built once and only shown or hidden, so the CCMenu never holds a row that is
    // gone.
    for (auto const& spec : kRows) {
        auto row = ContextMenuRow::create(this, spec.action, spec.text);
        m_menu->addChild(row);
        m_rows.push_back(row);
        if (spec.endsGroup) {
            auto divider = CCLayerColor::create(ccc4(theme::border.r, theme::border.g, theme::border.b, 255));
            this->addChild(divider);
            m_dividers.push_back(divider);
        }
    }

    this->setVisible(false);
    return true;
}

void carbon::ContextMenu::raiseTouchPriority() {
    // The CCMenu registers for touches when it enters the scene, at the default priority. Only a
    // registered handler can change priority, so check first.
    auto dispatcher = CCDirector::get()->getTouchDispatcher();
    auto handler = dispatcher->findHandler(m_menu);
    if (handler && handler->getPriority() != kTouchPriority) {
        dispatcher->setPriority(kTouchPriority, m_menu);
    }
}

void carbon::ContextMenu::open(CCPoint screenPoint, CCPoint worldPoint, bool onObject) {
    this->raiseTouchPriority();
    m_worldPoint = worldPoint;
    m_open = true;
    this->setVisible(true);
    this->layout(onObject);

    // Open down and to the right of the cursor, flipping to the other side where its area ends,
    // then clamp so it never leaves the area.
    auto area = m_area;
    if (area.size.width <= 0.f || area.size.height <= 0.f) {
        auto screen = CCDirector::get()->getWinSize();
        area = {0.f, 0.f, screen.width, screen.height};
    }
    auto size = this->getContentSize();
    float x = screenPoint.x + size.width <= area.getMaxX() ? screenPoint.x : screenPoint.x - size.width;
    float y = screenPoint.y - size.height >= area.getMinY() ? screenPoint.y - size.height : screenPoint.y;
    x = std::clamp(x, area.getMinX(), std::max(area.getMinX(), area.getMaxX() - size.width));
    y = std::clamp(y, area.getMinY(), std::max(area.getMinY(), area.getMaxY() - size.height));
    this->setPosition({x, y});

    m_selection = m_bridge.selectionStamp();
    this->refresh();
    this->hover(screenPoint);
}

void carbon::ContextMenu::layout(bool onObject) {
    // Over empty space the menu holds only Paste.
    std::vector<ContextMenuRow*> shown;
    for (auto row : m_rows) {
        bool visible = onObject || row->action() == EditAction::Paste;
        row->setVisible(visible);
        row->setHovered(false);
        if (!visible) continue;
        row->setShortcut(m_bridge.shortcutFor(row->action()));
        shown.push_back(row);
    }
    for (auto divider : m_dividers) {
        divider->setVisible(onObject);
    }

    float width = theme::menuMinWidth;
    for (auto row : shown) {
        width = std::max(width, row->naturalWidth());
    }
    int dividers = onObject ? static_cast<int>(m_dividers.size()) : 0;
    float height = 2 * theme::menuPaddingY + shown.size() * theme::menuRowHeight
        + dividers * theme::menuDividerSpace;
    this->setContentSize({width, height});
    m_menu->setContentSize({width, height});

    // Rows stack down from the top, with a divider after each group but the last.
    float top = height - theme::menuPaddingY;
    size_t divider = 0;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        auto row = m_rows[i];
        if (!row->isVisible()) continue;
        row->setWidth(width);
        row->setPosition({0.f, top - theme::menuRowHeight});
        top -= theme::menuRowHeight;
        if (onObject && kRows[i].endsGroup && divider < m_dividers.size()) {
            auto line = m_dividers[divider++];
            line->setContentSize({width - 2 * theme::menuPaddingX, theme::dividerWidth});
            line->setPosition({theme::menuPaddingX, top - (theme::menuDividerSpace + theme::dividerWidth) / 2.f});
            top -= theme::menuDividerSpace;
        }
    }

    m_background->clear();
    drawRoundedRect(m_background, {0.f, 0.f, width, height}, theme::cornerRadius, theme::toColor4F(theme::border));
    drawRoundedRect(
        m_background,
        {theme::dividerWidth, theme::dividerWidth, width - 2 * theme::dividerWidth, height - 2 * theme::dividerWidth},
        theme::cornerRadius,
        theme::toColor4F(theme::bgSection)
    );
}

void carbon::ContextMenu::close() {
    if (!m_open) return;
    m_open = false;
    this->setVisible(false);
    for (auto row : m_rows) {
        row->setHovered(false);
    }
}

bool carbon::ContextMenu::contains(CCPoint screenPoint) {
    return m_open && this->boundingBox().containsPoint(screenPoint);
}

void carbon::ContextMenu::hover(CCPoint screenPoint) {
    if (!m_open) return;
    auto point = this->convertToNodeSpace(screenPoint);
    for (auto row : m_rows) {
        row->setHovered(row->isVisible() && row->boundingBox().containsPoint(point));
    }
}

void carbon::ContextMenu::refresh() {
    if (!m_open) return;

    // The menu acts on the selection it opened with, and the canvas belongs to the playtest.
    if (m_bridge.isPlaytesting() || m_bridge.selectionStamp() != m_selection) {
        this->close();
        return;
    }

    for (auto row : m_rows) {
        if (row->isVisible()) row->setEnabled(m_bridge.canRun(row->action()));
    }
}

void carbon::ContextMenu::runAction(EditAction action) {
    // A row pressed before the menu closed (by Esc, say) can still be released; ignore it then.
    if (!m_open) return;
    this->close();
    m_bridge.run(action, m_worldPoint);
}
