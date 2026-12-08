#include "ui/select/SuggestionList.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <Geode/ui/Label.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace {
    // The list's rows are never narrower than this.
    constexpr float kMinWidth = 60.f;
    constexpr float kKindGap = 6.f;  // between a row's name and its kind
}

namespace carbon {
    // One suggestion: its name on the left, what it is on the right in the quieter color.
    class SuggestionRow : public CCMenuItem {
    public:
        static SuggestionRow* create(SuggestionList* owner, std::size_t index, query::Suggestion const& item) {
            auto ret = new SuggestionRow();
            if (ret->init(owner, index, item)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        float naturalWidth() const {
            return 2 * theme::suggestionPaddingX + m_name->getScaledContentSize().width + kKindGap + m_kind->getScaledContentSize().width;
        }

        void setWidth(float width) {
            this->setContentSize({width, theme::suggestionRowHeight});
            m_kind->setPosition({width - theme::suggestionPaddingX, theme::suggestionRowHeight / 2.f});
            this->redraw();
        }

        void setHighlighted(bool highlighted) {
            if (m_highlighted == highlighted) return;
            m_highlighted = highlighted;
            this->redraw();
        }

        void activate() override {
            m_owner->pick(m_index);
        }

    private:
        bool init(SuggestionList* owner, std::size_t index, query::Suggestion const& item) {
            if (!CCMenuItem::initWithTarget(nullptr, nullptr)) return false;
            m_owner = owner;
            m_index = index;
            this->setAnchorPoint({0.f, 0.f});

            m_background = CCDrawNode::create();
            m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            this->addChild(m_background);

            float scale = theme::smallText / theme::fontEm;
            m_name = Label::create(item.text, theme::fontRegular);
            m_name->setScale(scale);
            m_name->setColor(theme::textPrimary);
            m_name->setAnchorPoint({0.f, 0.5f});
            m_name->setPosition({theme::suggestionPaddingX, theme::suggestionRowHeight / 2.f});
            this->addChild(m_name);

            m_kind = Label::create(item.kind, theme::fontRegular);
            m_kind->setScale(scale);
            m_kind->setColor(theme::textSecondary);
            m_kind->setAnchorPoint({1.f, 0.5f});
            this->addChild(m_kind);

            this->setWidth(kMinWidth);
            return true;
        }

        void redraw() {
            m_background->clear();
            if (!m_highlighted) return;
            auto size = this->getContentSize();
            CCRect bounds{theme::menuRowInset, 0.f, size.width - 2 * theme::menuRowInset, size.height};
            drawRoundedRect(m_background, bounds, theme::cornerRadius, theme::toColor4F(theme::accent, theme::accentSoftOpacity));
        }

        SuggestionList* m_owner = nullptr;  // owns this row
        std::size_t m_index = 0;
        CCDrawNode* m_background = nullptr;
        Label* m_name = nullptr;
        Label* m_kind = nullptr;
        bool m_highlighted = false;
    };

    // The rows' menu takes presses only where nothing covers the list.
    class SuggestionMenu : public CCMenu {
    public:
        static SuggestionMenu* create(SuggestionList* owner) {
            auto ret = new SuggestionMenu();
            ret->m_owner = owner;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            auto point = touch->getLocation();
            if (!m_owner->contains(point) || m_owner->isCovered(point)) return false;
            return CCMenu::ccTouchBegan(touch, event);
        }

    private:
        SuggestionList* m_owner = nullptr;  // owns this menu
    };
}

carbon::SuggestionList* carbon::SuggestionList::create(std::function<void(std::size_t)> onPick) {
    auto ret = new SuggestionList();
    if (ret->init(std::move(onPick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::SuggestionList::init(std::function<void(std::size_t)> onPick) {
    if (!CCNode::init()) return false;
    m_onPick = std::move(onPick);
    this->setAnchorPoint({0.f, 0.f});

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    m_menu = SuggestionMenu::create(this);
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    this->addChild(m_menu);

    this->setVisible(false);
    return true;
}

cocos2d::CCSize carbon::SuggestionList::sizeFor(std::vector<query::Suggestion> const& items) const {
    float width = kMinWidth;
    float scale = theme::smallText / theme::fontEm;
    for (auto const& item : items) {
        auto name = Label::create(item.text, theme::fontRegular);
        auto kind = Label::create(item.kind, theme::fontRegular);
        name->setScale(scale);
        kind->setScale(scale);
        width = std::max(width, 2 * theme::suggestionPaddingX + name->getScaledContentSize().width + kKindGap + kind->getScaledContentSize().width);
    }
    width = std::min(width, theme::suggestionWidth * 1.6f);
    float height = 2 * theme::menuPaddingY + items.size() * theme::suggestionRowHeight;
    return {width, height};
}

void carbon::SuggestionList::show(std::vector<query::Suggestion> const& items, CCPoint topLeft) {
    if (items.empty()) return this->hide();
    // The same rows keep their highlight while the player types on.
    bool same = m_open && items.size() == m_items.size() && std::equal(items.begin(), items.end(), m_items.begin(), [](auto const& a, auto const& b) {
        return a.text == b.text && a.kind == b.kind;
    });
    auto size = this->sizeFor(items);
    this->setPosition({topLeft.x, topLeft.y - size.height});
    if (same) return;

    for (auto row : m_rows) m_menu->removeChild(row, true);
    m_rows.clear();
    m_items = items;
    m_highlighted = 0;
    m_open = true;
    this->setVisible(true);
    this->setContentSize(size);
    m_menu->setContentSize(size);

    float top = size.height - theme::menuPaddingY;
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        auto row = SuggestionRow::create(this, i, m_items[i]);
        row->setWidth(size.width);
        row->setPosition({0.f, top - theme::suggestionRowHeight});
        top -= theme::suggestionRowHeight;
        m_menu->addChild(row);
        m_rows.push_back(row);
    }

    m_background->clear();
    drawRoundedRect(m_background, {0.f, 0.f, size.width, size.height}, theme::cornerRadius, theme::toColor4F(theme::border));
    drawRoundedRect(
        m_background,
        {theme::dividerWidth, theme::dividerWidth, size.width - 2 * theme::dividerWidth, size.height - 2 * theme::dividerWidth},
        theme::cornerRadius, theme::toColor4F(theme::bgSection)
    );
    this->updateHighlight();
}

void carbon::SuggestionList::hide() {
    if (!m_open) return;
    m_open = false;
    this->setVisible(false);
    // The rows stay until the next show: one being clicked hides the list.
    m_items.clear();
}

void carbon::SuggestionList::move(int delta) {
    if (!m_open || m_rows.empty()) return;
    auto count = static_cast<int>(m_rows.size());
    m_highlighted = static_cast<std::size_t>(((static_cast<int>(m_highlighted) + delta) % count + count) % count);
    this->updateHighlight();
}

void carbon::SuggestionList::updateHighlight() {
    for (std::size_t i = 0; i < m_rows.size(); ++i) m_rows[i]->setHighlighted(i == m_highlighted);
}

bool carbon::SuggestionList::contains(CCPoint screenPoint) {
    if (!m_open || !geode::cocos::nodeIsVisible(this)) return false;
    auto local = this->convertToNodeSpace(screenPoint);
    auto size = this->getContentSize();
    return CCRect{0.f, 0.f, size.width, size.height}.containsPoint(local);
}

void carbon::SuggestionList::hover(CCPoint screenPoint) {
    if (!this->contains(screenPoint)) return;
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (std::size_t i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i]->boundingBox().containsPoint(local) && m_highlighted != i) {
            m_highlighted = i;
            this->updateHighlight();
        }
    }
}

void carbon::SuggestionList::pick(std::size_t index) {
    if (!m_open || index >= m_items.size()) return;
    if (m_onPick) m_onPick(index);
}
