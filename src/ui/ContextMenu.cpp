#include "ui/ContextMenu.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <Geode/ui/Label.hpp>

#include <algorithm>

using namespace geode::prelude;

using EditAction = carbon::EditorBridge::EditAction;

namespace {
    // The canvas menu's rows over an object, in order; a divider follows the last row of each
    // group but the last. The snapping rows move every selected object.
    struct RowSpec {
        EditAction action;
        char const* text;
        bool endsGroup;
    };

    constexpr RowSpec kEditRows[] = {
        {EditAction::GoToLayer, "Go To Layer", false},
        {EditAction::Deselect, "Deselect", true},
        {EditAction::Copy, "Copy", false},
        {EditAction::Paste, "Paste", false},
        {EditAction::Duplicate, "Duplicate", true},
        {EditAction::CopyValues, "Copy Values", false},
        {EditAction::PasteState, "Paste State", false},
        {EditAction::PasteColor, "Paste Color", true},
        {EditAction::SnapToGrid, "Snap to Grid", false},
        {EditAction::SnapToHalfGrid, "Snap to Half Grid", false},
    };

    // Ahead of the rail's and layer bar's menus (CCMenu's default is -128), so a row that overlaps
    // them still takes its own clicks.
    constexpr int kTouchPriority = -129;
}

namespace carbon {
    // One row: the item's text on the left and its keybind on the right. A menu item, so the
    // context menu's CCMenu handles its clicks.
    class ContextMenuRow : public CCMenuItem {
    public:
        static ContextMenuRow* create(ContextMenu* owner, std::size_t index, std::string const& text, std::string const& shortcut, bool tickColumn) {
            auto ret = new ContextMenuRow();
            ret->m_tickColumn = tickColumn;
            if (ret->init(owner, index, text, shortcut)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        // The width the text and keybind need, padding included.
        float naturalWidth() const {
            float width = 2 * theme::menuPaddingX + this->textLeft() - theme::menuPaddingX + m_label->getScaledContentSize().width;
            if (m_hasShortcut) {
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

        void setChecked(bool checked) {
            if (m_checked == checked) return;
            m_checked = checked;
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
            if (m_bEnabled) m_owner->runItem(m_index);
        }

    private:
        bool init(ContextMenu* owner, std::size_t index, std::string const& text, std::string const& shortcut) {
            if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;

            m_owner = owner;
            m_index = index;
            m_hasShortcut = !shortcut.empty();
            this->setAnchorPoint({0.f, 0.f});

            m_highlight = CCDrawNode::create();
            m_highlight->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            this->addChild(m_highlight);

            m_label = Label::create(text, theme::fontRegular);
            m_label->setScale(theme::bodyText / theme::fontEm);
            m_label->setAnchorPoint({0.f, 0.5f});
            m_label->setPosition({this->textLeft(), theme::menuRowHeight / 2.f});
            this->addChild(m_label);

            m_shortcut = Label::create(shortcut, theme::fontRegular);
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
            if (m_checked) {
                auto color = m_bEnabled ? theme::accent : theme::textDisabled;
                drawIcon(
                    m_highlight, Icon::Check, {theme::menuPaddingX + theme::menuTickWidth / 2.f, size.height / 2.f},
                    theme::menuTickSize, theme::toColor4F(color)
                );
            }
        }

        // Rows of a menu with ticks leave room for them on the left.
        float textLeft() const {
            return theme::menuPaddingX + (m_tickColumn ? theme::menuTickWidth : 0.f);
        }

        ContextMenu* m_owner = nullptr;  // the menu holding this row, which outlives it
        std::size_t m_index = 0;
        CCDrawNode* m_highlight = nullptr;
        Label* m_label = nullptr;
        Label* m_shortcut = nullptr;
        bool m_hasShortcut = false;
        bool m_hovered = false;
        bool m_checked = false;
        bool m_tickColumn = false;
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

void carbon::ContextMenu::openEditMenu(CCPoint screenPoint, CCPoint worldPoint, bool onObject) {
    // Over empty space the menu holds only Paste.
    std::vector<Item> items;
    auto& bridge = m_bridge;
    for (auto const& spec : kEditRows) {
        if (!onObject && spec.action != EditAction::Paste) continue;
        auto action = spec.action;
        items.push_back({
            spec.text,
            bridge.shortcutFor(action),
            [&bridge, action] { return bridge.canRun(action); },
            [&bridge, action, worldPoint] { bridge.run(action, worldPoint); },
            spec.endsGroup,
        });
    }
    this->open(screenPoint, std::move(items), false);
}

void carbon::ContextMenu::open(CCPoint screenPoint, std::vector<Item> items, bool anywhere, int owner) {
    if (items.empty()) return this->close();
    this->raiseTouchPriority();
    m_items = std::move(items);
    m_open = true;
    m_owner = owner;
    this->setVisible(true);
    this->build();

    // Open down and to the right of the cursor, flipping to the other side where its area ends,
    // then clamp so it never leaves the area.
    auto screen = CCDirector::get()->getWinSize();
    CCRect area{0.f, 0.f, screen.width, screen.height};
    if (!anywhere && m_area.size.width > 0.f && m_area.size.height > 0.f) area = m_area;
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

void carbon::ContextMenu::build() {
    // The rows of the last menu go now; no row is being clicked while a menu opens.
    for (auto row : m_rows) m_menu->removeChild(row, true);
    for (auto divider : m_dividers) this->removeChild(divider, true);
    m_rows.clear();
    m_dividers.clear();

    float width = theme::menuMinWidth;
    bool ticks = std::any_of(m_items.begin(), m_items.end(), [](Item const& item) { return item.checked != nullptr; });
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        auto row = ContextMenuRow::create(this, i, m_items[i].text, m_items[i].shortcut, ticks);
        m_menu->addChild(row);
        m_rows.push_back(row);
        width = std::max(width, row->naturalWidth());
    }
    std::size_t dividers = 0;
    for (std::size_t i = 0; i + 1 < m_items.size(); ++i) {
        if (m_items[i].endsGroup) ++dividers;
    }

    float height = 2 * theme::menuPaddingY + m_rows.size() * theme::menuRowHeight + dividers * theme::menuDividerSpace;
    this->setContentSize({width, height});
    m_menu->setContentSize({width, height});

    // Rows stack down from the top, with a divider after each group but the last.
    float top = height - theme::menuPaddingY;
    for (std::size_t i = 0; i < m_rows.size(); ++i) {
        m_rows[i]->setWidth(width);
        m_rows[i]->setPosition({0.f, top - theme::menuRowHeight});
        top -= theme::menuRowHeight;
        if (m_items[i].endsGroup && i + 1 < m_rows.size()) {
            auto line = CCLayerColor::create(ccc4(theme::border.r, theme::border.g, theme::border.b, 255));
            line->setContentSize({width - 2 * theme::menuPaddingX, theme::dividerWidth});
            line->setPosition({theme::menuPaddingX, top - (theme::menuDividerSpace + theme::dividerWidth) / 2.f});
            this->addChild(line);
            m_dividers.push_back(line);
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
    m_lastClosedOwner = m_owner;
    m_lastClosedFrame = CCDirector::get()->getTotalFrames();
    this->setVisible(false);
    for (auto row : m_rows) {
        row->setHovered(false);
    }
}

bool carbon::ContextMenu::contains(CCPoint screenPoint) {
    return m_open && this->boundingBox().containsPoint(screenPoint);
}

std::vector<carbon::ContextMenu::Item> carbon::ContextMenu::rightClickItemsAt(CCPoint screenPoint) {
    if (!m_open) return {};
    auto point = this->convertToNodeSpace(screenPoint);
    for (std::size_t i = 0; i < m_rows.size() && i < m_items.size(); ++i) {
        if (!m_rows[i]->boundingBox().containsPoint(point)) continue;
        return m_items[i].rightClick ? m_items[i].rightClick() : std::vector<Item>{};
    }
    return {};
}

void carbon::ContextMenu::hover(CCPoint screenPoint) {
    if (!m_open) return;
    auto point = this->convertToNodeSpace(screenPoint);
    for (auto row : m_rows) {
        row->setHovered(row->boundingBox().containsPoint(point));
    }
}

void carbon::ContextMenu::clearHover() {
    for (auto row : m_rows) {
        row->setHovered(false);
    }
}

void carbon::ContextMenu::refresh() {
    if (!m_open) return;

    // The menu acts on the selection it opened with, and the canvas belongs to the playtest.
    if (m_bridge.isPlaytesting() || m_bridge.selectionStamp() != m_selection) {
        this->close();
        return;
    }

    for (std::size_t i = 0; i < m_rows.size(); ++i) {
        auto const& enabled = m_items[i].enabled;
        m_rows[i]->setEnabled(!enabled || enabled());
        auto const& checked = m_items[i].checked;
        m_rows[i]->setChecked(checked && checked());
    }
}

bool carbon::ContextMenu::closedThisFrame(int owner) const {
    return !m_open && owner != 0 && m_lastClosedOwner == owner
        && m_lastClosedFrame == CCDirector::get()->getTotalFrames();
}

void carbon::ContextMenu::runItem(std::size_t index) {
    // A row pressed before the menu closed (by Esc, say) can still be released; ignore it then.
    if (!m_open || index >= m_items.size()) return;
    auto run = m_items[index].run;
    if (m_items[index].keepsOpen) {
        if (run) run();
        this->refresh();
        return;
    }
    this->close();
    if (run) run();
}
