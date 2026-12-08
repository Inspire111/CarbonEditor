#include "ui/drawer/Drawer.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "data/Favorites.hpp"
#include "data/ObjectCatalog.hpp"
#include "data/ObjectNames.hpp"
#include "ui/Icons.hpp"
#include "ui/drawer/DrawerItems.hpp"
#include "ui/widgets/CoverableInput.hpp"
#include "ui/widgets/Tooltip.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <numeric>
#include <unordered_map>

using namespace geode::prelude;

namespace {
    using Clock = std::chrono::steady_clock;

    constexpr char const* kFavoritesKey = "favorites";
    constexpr char const* kFavoritesTitle = "Favorites";
    constexpr char const* kSearchPlaceholder = "Search objects";
    constexpr char const* kFavoritesHint = "Right-click an object to add it here";
    constexpr std::size_t kMaxQueryLength = 40;
    constexpr int kDefaultObjectID = 1;  // the basic block, armed when Space opens the drawer with no favorites

    // Room for the magnifier at the start of the search field.
    constexpr float kSearchIconSlot = carbon::theme::searchIconSize + 2 * carbon::theme::searchPaddingX;
    constexpr float kResultCountGap = 4.f;
    constexpr float kHintRowHeight = 9.f;
    constexpr float kHintInset = carbon::theme::chevronSize + 3.f;  // under the section title
    constexpr float kRowPitch = carbon::theme::cellSize + carbon::theme::cellGap;
    constexpr float kScrollSnap = 0.25f;  // smooth scrolling stops this close to its target

    constexpr int kTooltipZOrder = 100;

    float easeOut(float t) {
        float inverse = 1.f - t;
        return 1.f - inverse * inverse * inverse;
    }

    ccColor4B toColor4B(ccColor3B color, float opacity = 1.f) {
        return {color.r, color.g, color.b, static_cast<GLubyte>(opacity * 255.f + 0.5f)};
    }

    CCRect screenRect(CCNode* node) {
        auto size = node->getContentSize();
        auto bottomLeft = node->convertToWorldSpace({0.f, 0.f});
        auto topRight = node->convertToWorldSpace({size.width, size.height});
        return {bottomLeft.x, bottomLeft.y, topRight.x - bottomLeft.x, topRight.y - bottomLeft.y};
    }
}

namespace carbon {
    // Holds every header and cell. It takes touches only on the visible part of the list, since
    // rows scrolled under the search field are still there, just clipped, and not where the
    // Select window floats above it.
    class DrawerMenu : public CCMenu {
    public:
        static DrawerMenu* create(Drawer* owner) {
            auto ret = new DrawerMenu();
            if (ret->init()) {
                ret->m_owner = owner;
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            auto point = touch->getLocation();
            if (!m_owner->listContains(point) || m_owner->isCovered(point)) return false;
            return CCMenu::ccTouchBegan(touch, event);
        }

    private:
        Drawer* m_owner = nullptr;  // the drawer holding this menu, which outlives it
    };
}

carbon::Drawer::Drawer(EditorBridge& bridge, CarbonEditor& editor) : m_bridge(bridge), m_editor(editor) {}

carbon::Drawer* carbon::Drawer::create(EditorBridge& bridge, CarbonEditor& editor) {
    auto ret = new Drawer(bridge, editor);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::Drawer::init() {
    if (!CCNode::init()) return false;

    this->setAnchorPoint({0.f, 0.f});

    m_background = CCLayerColor::create(toColor4B(theme::bgPanel));
    this->addChild(m_background);
    m_topBorder = CCLayerColor::create(toColor4B(theme::border));
    this->addChild(m_topBorder);

    m_searchBackground = CCDrawNode::create();
    m_searchBackground->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_searchBackground);

    float textScale = theme::bodyText / theme::fontEm;
    m_search = CoverableInput::create(
        {theme::searchWidth - kSearchIconSlot - theme::searchPaddingX, theme::searchHeight},
        kSearchPlaceholder, theme::fontRegular
    );
    m_search->hideBG();
    m_search->setAnchorPoint({0.f, 0.f});
    m_search->setAlignment(Label::Alignment::Left);
    m_search->setPadding({0.f, 0.f});
    m_search->setFontScale(textScale);
    m_search->setPlaceholderScale(textScale);
    m_search->setTextColor(toColor4B(theme::textPrimary));
    m_search->setPlaceholderColor(toColor4B(theme::textSecondary));
    m_search->setCaretColor(toColor4B(theme::accent));
    m_search->setSelectionColor(toColor4B(theme::accent, 2 * theme::accentSoftOpacity));
    // Letters and digits only: search ignores everything else, and Space must never type.
    m_search->setCommonFilter(CommonFilter::Alphanumeric);
    m_search->setMaxCharCount(kMaxQueryLength);
    m_search->setCallback([this](std::string const& text) {
        this->onSearchChanged(text);
    });
    m_search->setFocusCallback([this](TextInput::FocusState state) {
        this->drawSearchField(state == TextInput::FocusState::Focused);
    });
    this->addChild(m_search);

    m_resultCount = Label::create("", theme::fontRegular);
    m_resultCount->setScale(theme::smallText / theme::fontEm);
    m_resultCount->setColor(theme::textSecondary);
    m_resultCount->setAnchorPoint({0.f, 0.5f});
    m_resultCount->setVisible(false);
    this->addChild(m_resultCount);

    m_stencil = CCLayerColor::create({255, 255, 255, 255});
    m_clip = CCClippingNode::create(m_stencil);
    m_clip->setAnchorPoint({0.f, 0.f});
    this->addChild(m_clip);

    m_list = CCNode::create();
    m_clip->addChild(m_list);

    m_menu = DrawerMenu::create(this);
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    m_menu->setContentSize({0.f, 0.f});
    m_menu->setEnabled(false);
    m_list->addChild(m_menu);

    m_favoritesHint = Label::create(kFavoritesHint, theme::fontRegular);
    m_favoritesHint->setScale(theme::smallText / theme::fontEm);
    m_favoritesHint->setColor(theme::textSecondary);
    m_favoritesHint->setAnchorPoint({0.f, 0.5f});
    m_favoritesHint->setVisible(false);
    m_list->addChild(m_favoritesHint);

    m_scrollbar = CCLayerColor::create(toColor4B(theme::textSecondary, theme::scrollbarOpacity));
    m_scrollbar->setVisible(false);
    this->addChild(m_scrollbar);

    m_tooltip = Tooltip::create();
    this->addChild(m_tooltip, kTooltipZOrder);

    this->drawSearchField(false);
    this->setVisible(false);
    return true;
}

void carbon::Drawer::layout(CCSize screen, float left, float right) {
    m_left = left;
    m_size = CCSize{std::max(0.f, screen.width - left - right), theme::drawerHeight};
    this->setContentSize(m_size);
    m_background->setContentSize(m_size);
    m_topBorder->setContentSize({m_size.width, theme::dividerWidth});
    m_topBorder->setPosition({0.f, m_size.height - theme::dividerWidth});

    float searchY = m_size.height - theme::drawerPadding - theme::searchHeight;
    m_searchBackground->setPosition({theme::drawerPadding, searchY});
    m_search->setPosition({theme::drawerPadding + kSearchIconSlot, searchY});
    m_resultCount->setPosition({
        theme::drawerPadding + theme::searchWidth + kResultCountGap,
        searchY + theme::searchHeight / 2.f,
    });

    // The list fills the rest, down to the screen's bottom edge, with the scrollbar on its right.
    m_viewport = CCSize{
        std::max(theme::cellSize, m_size.width - 2 * theme::drawerPadding - theme::scrollbarWidth - theme::scrollbarGap),
        std::max(0.f, searchY - theme::drawerRowGap),
    };
    m_clip->setPosition({theme::drawerPadding, 0.f});
    m_clip->setContentSize(m_viewport);
    m_stencil->setContentSize(m_viewport);

    this->applySlide();
    this->setHovered(nullptr, nullptr);
    if (m_built) this->relayout();
}

void carbon::Drawer::drawSearchField(bool focused) {
    // The focused field gets the accent outline (PLAN.md, palette).
    m_searchBackground->clear();
    CCRect bounds{0.f, 0.f, theme::searchWidth, theme::searchHeight};
    drawRoundedRect(m_searchBackground, bounds, theme::cornerRadius, theme::toColor4F(focused ? theme::accent : theme::border));
    drawRoundedRect(
        m_searchBackground,
        {theme::dividerWidth, theme::dividerWidth, bounds.size.width - 2 * theme::dividerWidth, bounds.size.height - 2 * theme::dividerWidth},
        theme::cornerRadius,
        theme::toColor4F(theme::bgField)
    );
    drawIcon(
        m_searchBackground, Icon::Search, {kSearchIconSlot / 2.f, theme::searchHeight / 2.f},
        theme::searchIconSize, theme::toColor4F(theme::textSecondary)
    );
}

void carbon::Drawer::open(bool focusSearch) {
    // While Carbon's UI is hidden the drawer stays away.
    if (m_open || m_away) return;
    this->syncCatalog();

    m_open = true;
    m_menu->setEnabled(true);
    this->setVisible(true);
    this->applySlide();
    this->updateArmed(true);

    if (!focusSearch) return;
    m_search->focus();
    // Typing replaces the last search; Esc or Backspace clears it. Its best match is armed again.
    m_search->setSelection(0, static_cast<int>(m_search->getString().size()));
    this->armTopResult();
}

void carbon::Drawer::armTopResult() {
    // While searching, the best match is highlighted and armed, so a click on the canvas places it.
    // With no search, the first favorite is, or the basic block when there are none. Another mod's
    // button can't be armed, so the first object shown counts.
    if (!m_open) return;
    // While another mod's canvas tool is on (one of Allium's brushes), an armed object would take
    // the canvas from it, so the drawer arms only what the player picks: a click, Enter, the arrows.
    if (modToolHasCanvas(m_bridge)) return;
    ObjectCell* cell = nullptr;
    if (!m_query.empty()) {
        cell = this->firstShownObject();
    }
    else if (!m_sections.empty() && !m_sections.front().cells.empty()) {
        cell = m_sections.front().cells.front();
    }
    else {
        for (std::size_t i = 1; i < m_sections.size() && !cell; ++i) {
            for (auto candidate : m_sections[i].cells) {
                if (candidate->objectID() == kDefaultObjectID) {
                    cell = candidate;
                    break;
                }
            }
        }
    }
    if (!cell) return;
    // It is highlighted only where it shows (its section may be collapsed), but armed either way.
    this->setHighlight(cell);
    if (!this->highlightPosition()) this->setHighlight(nullptr);
    m_bridge.arm(cell->objectID());
    this->updateArmed(false);
}

void carbon::Drawer::close() {
    m_reopenAfterPlaytest = false;
    if (!m_open) return;
    this->hide();
    // Putting the drawer away puts the armed object away with it.
    if (m_bridge.armedObjectID() != 0) m_bridge.disarm();
}

void carbon::Drawer::hide() {
    if (!m_open) return;
    m_open = false;
    m_menu->setEnabled(false);
    m_search->unfocus();
    this->setHighlight(nullptr);
    this->clearHover();
}

void carbon::Drawer::toggle() {
    if (m_open) this->close();
    else this->open();
}

float carbon::Drawer::coveredHeight() {
    return this->isVisible() ? m_size.height * easeOut(m_slide) : 0.f;
}

bool carbon::Drawer::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}

bool carbon::Drawer::listContains(CCPoint screenPoint) {
    if (!m_open || !this->isVisible()) return false;
    auto origin = m_clip->convertToWorldSpace({0.f, 0.f});
    return CCRect{origin.x, origin.y, m_viewport.width, m_viewport.height}.containsPoint(screenPoint);
}

void carbon::Drawer::setCoveredBy(std::function<bool(CCPoint)> covered) {
    m_coveredBy = covered;
    m_search->setCoveredBy(std::move(covered));
}

bool carbon::Drawer::isSearchFocused() const {
    return m_search->isFocused();
}

void carbon::Drawer::escape() {
    if (m_query.empty()) return this->close();
    m_search->setString("");
    this->onSearchChanged("");
}

void carbon::Drawer::armHighlighted() {
    // The highlighted object, or while searching the first one shown, which is the best match.
    // A highlighted button of another mod's is pressed instead.
    auto cell = m_highlight;
    if (!cell && !m_query.empty()) cell = this->firstShownObject();
    if (!cell) return;
    if (cell->isButton()) {
        this->pressButton(cell);
        return;
    }
    m_bridge.arm(cell->objectID());
    this->updateArmed(false);
}

void carbon::Drawer::pressButton(ObjectCell* cell) {
    pressModTabButton(cell->button());
    // A canvas tool the button turned on (one of Allium's brushes) gets the canvas only while
    // nothing is armed, so the armed object is put away, and its highlight with it.
    if (m_bridge.armedObjectID() != 0 && modToolHasCanvas(m_bridge)) {
        m_bridge.disarm();
        if (m_highlight && !m_highlight->isButton()) this->setHighlight(nullptr);
        this->updateArmed(false);
    }
}

carbon::ObjectCell* carbon::Drawer::firstShownObject() const {
    for (auto const& row : m_rows) {
        auto const& shown = m_sections[row.section].shown;
        for (std::size_t i = 0; i < row.count; ++i) {
            auto cell = shown[row.first + i];
            if (!cell->isButton()) return cell;
        }
    }
    return nullptr;
}

bool carbon::Drawer::moveHighlight(int dx, int dy) {
    if (!m_open || m_rows.empty()) return false;

    auto position = this->highlightPosition();
    if (!position) {
        // The first Down or Right lands on the first object shown; Left and Up stay in the field.
        if (dx <= 0 && dy <= 0) return false;
        position = GridPosition{0, 0};
    }
    else if (dx > 0) {
        // Right runs on through the rows, and Left back through them.
        if (position->column + 1 < m_rows[position->row].count) ++position->column;
        else if (position->row + 1 < m_rows.size()) position = GridPosition{position->row + 1, 0};
    }
    else if (dx < 0) {
        if (position->column > 0) --position->column;
        else if (position->row > 0) position = GridPosition{position->row - 1, m_rows[position->row - 1].count - 1};
    }
    else if (dy > 0) {
        if (position->row + 1 < m_rows.size()) {
            ++position->row;
            position->column = std::min(position->column, m_rows[position->row].count - 1);
        }
    }
    else if (dy < 0) {
        // Up from the top row goes back to the search field.
        if (position->row == 0) {
            this->setHighlight(nullptr);
            this->setTooltipCell(nullptr, false);
            return true;
        }
        --position->row;
        position->column = std::min(position->column, m_rows[position->row].count - 1);
    }

    // The highlighted object is the armed one. A mod's button can't be armed: the armed object
    // stays as it was while one is highlighted, and Enter presses the button.
    auto cell = this->cellAt(*position);
    this->setHighlight(cell);
    if (cell && !cell->isButton()) {
        m_bridge.arm(cell->objectID());
        this->updateArmed(false);
    }
    this->reveal(position->row);
    // The keyboard took over from the mouse, until it moves again.
    m_hasHoverPoint = false;
    this->setHovered(nullptr, nullptr);
    this->setTooltipCell(cell, true);
    return true;
}

std::optional<carbon::Drawer::GridPosition> carbon::Drawer::highlightPosition() const {
    if (!m_highlight) return std::nullopt;
    for (std::size_t row = 0; row < m_rows.size(); ++row) {
        auto const& shown = m_sections[m_rows[row].section].shown;
        for (std::size_t column = 0; column < m_rows[row].count; ++column) {
            if (shown[m_rows[row].first + column] == m_highlight) return GridPosition{row, column};
        }
    }
    return std::nullopt;
}

carbon::ObjectCell* carbon::Drawer::cellAt(GridPosition position) const {
    if (position.row >= m_rows.size() || position.column >= m_rows[position.row].count) return nullptr;
    auto const& row = m_rows[position.row];
    return m_sections[row.section].shown[row.first + position.column];
}

void carbon::Drawer::setHighlight(ObjectCell* cell) {
    if (m_highlight == cell) return;
    if (m_highlight) m_highlight->setHighlighted(false);
    m_highlight = cell;
    if (cell) cell->setHighlighted(true);
}

void carbon::Drawer::reveal(std::size_t row) {
    // Scrolls just far enough to show the row, and its section's title when it is the first row.
    auto const& info = m_rows[row];
    auto const& section = m_sections[info.section];
    float bottom = -section.shown[info.first]->getPositionY();
    float top = info.first == 0 ? -section.top : bottom - theme::cellSize;
    if (top < m_scrollTarget) m_scrollTarget = top;
    else if (bottom > m_scrollTarget + m_viewport.height) m_scrollTarget = bottom - m_viewport.height;
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
}

void carbon::Drawer::refresh(float dt) {
    // The canvas belongs to the playtest, and with Carbon's UI hidden to the level. The drawer
    // steps aside, keeping the armed object, and comes back afterwards.
    bool playtesting = m_bridge.isPlaytesting() || m_away;
    if (m_open && playtesting) {
        this->hide();
        m_reopenAfterPlaytest = true;
    }
    else if (m_reopenAfterPlaytest && !playtesting) {
        m_reopenAfterPlaytest = false;
        this->open(false);
    }

    float target = m_open ? 1.f : 0.f;
    if (m_slide != target) {
        float step = dt / theme::drawerSlideDuration;
        m_slide = m_open ? std::min(1.f, m_slide + step) : std::max(0.f, m_slide - step);
        this->applySlide();
        if (!m_open && m_slide == 0.f) this->setVisible(false);
    }
    if (!this->isVisible()) return;

    if (m_scroll != m_scrollTarget) {
        m_scroll += (m_scrollTarget - m_scroll) * std::min(1.f, dt * theme::drawerScrollSmoothing);
        if (std::abs(m_scrollTarget - m_scroll) < kScrollSnap) m_scroll = m_scrollTarget;
        this->applyScroll();
    }

    // Vanilla decides what is armed (a keybind can change it), so the drawer follows it.
    this->updateArmed(false);
    this->updateTooltip(dt);
}

void carbon::Drawer::applySlide() {
    this->setPosition({m_left, -m_size.height * (1.f - easeOut(m_slide))});
}

void carbon::Drawer::syncCatalog() {
    // The player may have saved objects since the editor opened, which changes vanilla's custom
    // tab, and other mods may have added editor tabs or buttons since.
    bool changed = m_editor.refreshCatalog();
    auto modTabs = readModTabs();
    bool tabsChanged = modTabs != m_modTabs;
    if (m_built && !changed && !tabsChanged) return;

    auto previousTabs = std::move(m_modTabs);
    m_modTabs = std::move(modTabs);
    m_modObjects.clear();
    for (auto const& tab : m_modTabs) {
        for (auto const& item : tab.items) {
            if (item.objectID != 0) m_modObjects.insert(item.objectID);
        }
    }
    // Said when they change, so the log shows what the drawer found.
    if (!m_built || tabsChanged) {
        std::string found;
        for (auto const& tab : m_modTabs) {
            if (!found.empty()) found += ", ";
            found += fmt::format("{} ({} items)", tab.title, tab.items.size());
        }
        log::info("Drawer: other mods' editor tabs: {}", found.empty() ? std::string("none") : found);
    }

    if (!m_built) {
        this->build();
    }
    else {
        auto const& categories = m_editor.catalog().categories();
        std::size_t firstModTab = categories.size() + 1;
        bool sameSections = firstModTab + m_modTabs.size() == m_sections.size();
        for (std::size_t i = 0; sameSections && i < categories.size(); ++i) {
            sameSections = m_sections[i + 1].key == categories[i].key;
        }
        for (std::size_t i = 0; sameSections && i < m_modTabs.size(); ++i) {
            auto const& section = m_sections[firstModTab + i];
            sameSections = section.key == m_modTabs[i].key && section.title == m_modTabs[i].title;
        }

        if (!sameSections) {
            this->clearSections();
            this->build();
        }
        else {
            // Only sections whose objects changed are made again; usually just Saved.
            for (std::size_t i = 0; i < categories.size(); ++i) {
                auto& section = m_sections[i + 1];
                std::vector<int> ids;
                ids.reserve(section.cells.size());
                for (auto cell : section.cells) ids.push_back(cell->objectID());
                if (ids != categories[i].objectIDs) this->fillSection(section, categories[i].objectIDs);
            }
            // The same sections in the same order were made from previousTabs.
            for (std::size_t i = 0; i < m_modTabs.size(); ++i) {
                if (i >= previousTabs.size() || previousTabs[i] != m_modTabs[i]) {
                    this->fillModTab(m_sections[firstModTab + i], m_modTabs[i]);
                }
            }
            // A saved object that was a favorite may be gone.
            this->fillFavorites();
        }
    }

    this->updateFavoriteMarks();
    this->updateArmed(true);
    this->onSearchChanged(m_query);
}

void carbon::Drawer::build() {
    // Every cell is made once, as vanilla makes all its build-tab buttons when the editor opens.
    auto start = Clock::now();
    auto const& categories = m_editor.catalog().categories();

    m_sections.clear();
    m_sections.reserve(categories.size() + m_modTabs.size() + 1);
    Section favorites;
    favorites.key = kFavoritesKey;
    favorites.title = kFavoritesTitle;
    favorites.favorites = true;
    m_sections.push_back(std::move(favorites));
    for (auto const& category : categories) {
        Section section;
        section.key = category.key;
        section.title = category.title;
        m_sections.push_back(std::move(section));
    }
    // Other mods' editor tabs follow Saved, vanilla's last tab.
    for (auto const& tab : m_modTabs) {
        Section section;
        section.key = tab.key;
        section.title = tab.title;
        m_sections.push_back(std::move(section));
    }

    for (std::size_t i = 0; i < m_sections.size(); ++i) {
        auto header = SectionHeader::create(this, i, m_sections[i].title);
        header->setVisible(false);
        m_menu->addChild(header);
        m_sections[i].header = header;
    }

    for (std::size_t i = 0; i < categories.size(); ++i) {
        this->fillSection(m_sections[i + 1], categories[i].objectIDs);
    }
    for (std::size_t i = 0; i < m_modTabs.size(); ++i) {
        this->fillModTab(m_sections[categories.size() + 1 + i], m_modTabs[i]);
    }
    this->fillFavorites();
    m_built = true;

    std::size_t cells = 0;
    for (auto const& section : m_sections) cells += section.cells.size();
    log::info(
        "Drawer: made {} object cells in {} sections in {:.1f} ms",
        cells, m_sections.size(), std::chrono::duration<double, std::milli>(Clock::now() - start).count()
    );
}

void carbon::Drawer::clearSections() {
    for (auto& section : m_sections) {
        this->destroyCells(section);
        if (section.header) m_menu->removeChild(section.header, true);
    }
    m_sections.clear();
    m_order.clear();
    m_hoveredHeader = nullptr;
}

void carbon::Drawer::fillSection(Section& section, std::vector<int> const& objectIDs) {
    this->destroyCells(section);
    section.cells.reserve(objectIDs.size());
    for (int id : objectIDs) {
        section.cells.push_back(this->makeCell(id));
    }
}

void carbon::Drawer::fillModTab(Section& section, ModTab const& tab) {
    this->destroyCells(section);
    section.cells.reserve(tab.items.size());
    for (auto const& item : tab.items) {
        section.cells.push_back(item.button ? this->makeButtonCell(item, tab.origin) : this->makeCell(item.objectID));
    }
}

void carbon::Drawer::fillFavorites() {
    if (m_sections.empty()) return;
    auto& section = m_sections.front();
    this->destroyCells(section);
    // Favorites whose object isn't in the catalog or another mod's tab now (a deleted saved
    // object, say) stay saved but aren't shown.
    auto const& catalog = m_editor.catalog();
    for (int id : favorites::all()) {
        if (catalog.contains(id) || m_modObjects.contains(id)) section.cells.push_back(this->makeCell(id));
    }
}

void carbon::Drawer::destroyCells(Section& section) {
    if (section.cells.empty()) return;

    std::unordered_set<ObjectCell*> doomed(section.cells.begin(), section.cells.end());
    std::erase_if(m_onScreen, [&doomed](ObjectCell* cell) {
        return doomed.contains(cell);
    });
    if (doomed.contains(m_hoveredCell)) m_hoveredCell = nullptr;
    if (doomed.contains(m_highlight)) m_highlight = nullptr;
    if (doomed.contains(m_tooltipCell)) {
        m_tooltipCell = nullptr;
        m_tooltip->hide();
    }

    for (auto cell : section.cells) {
        m_menu->removeChild(cell, true);
    }
    section.cells.clear();
    section.shown.clear();
}

carbon::ObjectCell* carbon::Drawer::makeCell(int objectID) {
    auto icon = m_bridge.createObjectIcon(objectID, m_editor.catalog().background(objectID));
    auto cell = ObjectCell::create(this, objectID, icon);
    cell->setVisible(false);
    m_menu->addChild(cell);
    return cell;
}

carbon::ObjectCell* carbon::Drawer::makeButtonCell(ModTabItem const& item, std::string const& note) {
    auto cell = ObjectCell::createButton(this, item.button.data(), item.name, note);
    cell->setVisible(false);
    m_menu->addChild(cell);
    return cell;
}

void carbon::Drawer::onSearchChanged(std::string const& text) {
    m_query = text;
    m_matches = m_query.empty() ? std::vector<SearchIndex::Match>{} : m_editor.search(m_query);
    // A new search starts the arrow keys over from the field.
    this->setHighlight(nullptr);
    this->setTooltipCell(nullptr, false);
    this->refilter();
    this->updateResultCount();
    // New results start at the top.
    m_scroll = m_scrollTarget = 0.f;
    this->relayout();
    this->armTopResult();
}

void carbon::Drawer::refilter() {
    bool searching = !m_query.empty();

    std::unordered_map<int, int> ranks;
    if (searching) {
        ranks.reserve(m_matches.size());
        for (std::size_t i = 0; i < m_matches.size(); ++i) {
            ranks.emplace(m_matches[i].objectID, static_cast<int>(i));
        }
    }

    for (auto& section : m_sections) {
        section.shown.clear();
        section.bestRank = 0;
        section.titleMatch.reset();
        if (!searching) {
            section.shown = section.cells;
            continue;
        }

        // A query naming the section itself ("triggers", "deco", "saved") shows all it holds.
        auto byTitle = SearchIndex::matchTitle(section.title, m_query);
        auto byKey = SearchIndex::matchTitle(section.key, m_query);
        if (byKey && (!byTitle || *byKey < *byTitle)) byTitle = byKey;
        if (byTitle && !section.cells.empty()) {
            section.titleMatch = byTitle;
            section.shown = section.cells;
            continue;
        }

        for (auto cell : section.cells) {
            if (ranks.contains(cell->objectID())) section.shown.push_back(cell);
        }
        std::stable_sort(section.shown.begin(), section.shown.end(), [&ranks](ObjectCell* a, ObjectCell* b) {
            return ranks.at(a->objectID()) < ranks.at(b->objectID());
        });
        section.bestRank = section.shown.empty()
            ? std::numeric_limits<int>::max()
            : ranks.at(section.shown.front()->objectID());
    }

    // While searching, sections the query names come first, then the section holding the best
    // match, so Move Trigger leads for "move". Ties keep the usual order, Favorites first.
    m_order.resize(m_sections.size());
    std::iota(m_order.begin(), m_order.end(), std::size_t{0});
    if (searching) {
        auto sortKey = [this](std::size_t index) {
            auto const& section = m_sections[index];
            if (section.titleMatch) return std::pair{0, static_cast<int>(*section.titleMatch)};
            return std::pair{1, section.bestRank};
        };
        std::stable_sort(m_order.begin(), m_order.end(), [&sortKey](std::size_t a, std::size_t b) {
            return sortKey(a) < sortKey(b);
        });
    }
}

void carbon::Drawer::updateResultCount() {
    if (m_query.empty()) {
        m_resultCount->setVisible(false);
        return;
    }
    // Objects shown, each once (a favorite also sits in its own section), and other mods' buttons.
    std::unordered_set<int> shown;
    std::size_t buttons = 0;
    for (auto const& section : m_sections) {
        for (auto cell : section.shown) {
            if (cell->isButton()) ++buttons;
            else shown.insert(cell->objectID());
        }
    }
    auto count = shown.size() + buttons;
    auto text = count == 0 ? std::string("No matches") : fmt::format("{} {}", count, count == 1 ? "match" : "matches");
    m_resultCount->setString(text.c_str());
    m_resultCount->setVisible(true);
}

void carbon::Drawer::relayout() {
    bool searching = !m_query.empty();
    float width = m_viewport.width;
    auto columns = static_cast<std::size_t>(std::max(1.f, std::floor((width + theme::cellGap) / kRowPitch)));

    // Everything starts hidden; what is laid out shows again, and cull() picks the visible cells.
    for (auto& section : m_sections) {
        section.visible = false;
        section.expanded = false;
        section.header->setVisible(false);
        for (auto cell : section.cells) cell->setVisible(false);
    }
    m_onScreen.clear();
    m_rows.clear();
    m_favoritesHint->setVisible(false);

    // The list grows downward from y = 0.
    float y = 0.f;
    for (auto index : m_order) {
        auto& section = m_sections[index];
        bool show = searching ? !section.shown.empty() : (!section.cells.empty() || section.favorites);
        if (!show) continue;

        section.visible = true;
        section.expanded = searching || !m_collapsed.contains(section.key);
        section.top = y;

        auto header = section.header;
        header->setVisible(true);
        header->setWidth(width);
        header->setCount(section.shown.size());
        // While searching every matching section is open, and headers don't collapse.
        header->setState(!searching, section.expanded);
        header->setPosition({0.f, y - theme::sectionHeaderHeight});
        y -= theme::sectionHeaderHeight;

        if (section.expanded && section.shown.empty()) {
            // Only an empty Favorites section gets here: say how to fill it.
            m_favoritesHint->setVisible(true);
            m_favoritesHint->setPosition({kHintInset, y - kHintRowHeight / 2.f});
            y -= kHintRowHeight;
        }
        else if (section.expanded) {
            for (std::size_t i = 0; i < section.shown.size(); ++i) {
                float x = static_cast<float>(i % columns) * kRowPitch;
                float rowTop = y - static_cast<float>(i / columns) * kRowPitch;
                section.shown[i]->setPosition({x, rowTop - theme::cellSize});
            }
            auto rows = (section.shown.size() + columns - 1) / columns;
            y -= static_cast<float>(rows) * kRowPitch - theme::cellGap;
            for (std::size_t first = 0; first < section.shown.size(); first += columns) {
                m_rows.push_back({index, first, std::min(columns, section.shown.size() - first)});
            }
        }

        section.bottom = y;
        y -= theme::sectionGap;
    }
    m_listHeight = -y;

    // The highlight goes when its object is no longer shown (its section collapsed, say).
    if (m_highlight && !this->highlightPosition()) this->setHighlight(nullptr);

    m_scroll = std::clamp(m_scroll, 0.f, this->maxScroll());
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
    this->applyScroll();
}

float carbon::Drawer::maxScroll() const {
    return std::max(0.f, m_listHeight - m_viewport.height);
}

void carbon::Drawer::applyScroll() {
    m_list->setPosition({0.f, m_viewport.height + m_scroll});
    this->cull();
    this->updateScrollbar();
    // The list moved under a mouse that stayed still.
    if (m_hasHoverPoint) this->hover(m_hoverPoint);
    // A tooltip follows its cell, and goes when the cell scrolls out of view.
    if (m_tooltip->isVisible() && m_tooltipCell) {
        if (m_tooltipCell->isVisible()) m_tooltip->showAt(screenRect(m_tooltipCell));
        else m_tooltip->hide();
    }
}

void carbon::Drawer::cull() {
    // Only cells in view are drawn; the rest of the catalog's thousands stay invisible.
    for (auto cell : m_onScreen) cell->setVisible(false);
    m_onScreen.clear();

    float viewTop = -m_scroll;
    float viewBottom = viewTop - m_viewport.height;
    for (auto const& section : m_sections) {
        if (!section.visible || !section.expanded) continue;
        if (section.bottom >= viewTop || section.top <= viewBottom) continue;
        for (auto cell : section.shown) {
            float bottom = cell->getPositionY();
            if (bottom < viewTop && bottom + theme::cellSize > viewBottom) {
                cell->setVisible(true);
                m_onScreen.push_back(cell);
            }
        }
    }
}

void carbon::Drawer::updateScrollbar() {
    float max = this->maxScroll();
    float track = m_viewport.height;
    if (max <= 0.f || track <= 0.f || m_listHeight <= 0.f) {
        m_scrollbar->setVisible(false);
        return;
    }
    float length = std::clamp(track * track / m_listHeight, theme::scrollbarMinLength, track);
    float top = track - (m_scroll / max) * (track - length);
    m_scrollbar->setContentSize({theme::scrollbarWidth, length});
    m_scrollbar->setPosition({theme::drawerPadding + m_viewport.width + theme::scrollbarGap, top - length});
    m_scrollbar->setVisible(true);
}

void carbon::Drawer::updateArmed(bool force) {
    int armed = m_bridge.armedObjectID();
    if (armed == m_armedID && !force) return;
    m_armedID = armed;
    // Buttons have no object (ID 0), so they never look armed, also with nothing armed.
    for (auto const& section : m_sections) {
        for (auto cell : section.cells) cell->setArmed(armed != 0 && cell->objectID() == armed);
    }
}

void carbon::Drawer::updateFavoriteMarks() {
    auto const& ids = favorites::all();
    std::unordered_set<int> favorites(ids.begin(), ids.end());
    for (auto const& section : m_sections) {
        for (auto cell : section.cells) cell->setFavorite(favorites.contains(cell->objectID()));
    }
}

bool carbon::Drawer::scrollWheel(CCPoint screenPoint, float notches) {
    if (!m_open || !this->contains(screenPoint)) return false;
    m_scrollTarget = std::clamp(m_scrollTarget - notches * theme::drawerScrollStep, 0.f, this->maxScroll());
    return true;
}

void carbon::Drawer::onCellClicked(ObjectCell* cell) {
    if (!m_open) return;
    // Another mod's button does what it does in its own tab. The drawer stays open.
    if (cell->isButton()) {
        this->pressButton(cell);
        return;
    }
    // Clicking the armed object again disarms it.
    int id = cell->objectID();
    if (m_bridge.armedObjectID() == id) {
        m_bridge.disarm();
        this->setHighlight(nullptr);
    }
    else {
        m_bridge.arm(id);
        // The highlight follows, so it never marks an object other than the armed one.
        if (m_highlight) this->setHighlight(cell);
    }
    this->updateArmed(false);
}

void carbon::Drawer::toggleSection(std::size_t index) {
    if (!m_query.empty() || index >= m_sections.size()) return;
    auto const& key = m_sections[index].key;
    if (!m_collapsed.erase(key)) m_collapsed.insert(key);
    this->relayout();
}

void carbon::Drawer::rightClick(CCPoint screenPoint) {
    // Only objects can be favorites.
    auto cell = this->cellAt(screenPoint);
    if (!cell || cell->isButton()) return;

    // When Favorites sits above the view, the rows in view stay where they are as it grows or shrinks.
    auto const& favoritesSection = m_sections.front();
    bool favoritesAbove = favoritesSection.visible && favoritesSection.bottom >= -m_scroll;
    float favoritesBottom = favoritesSection.bottom;

    favorites::toggle(cell->objectID());
    this->fillFavorites();
    this->updateFavoriteMarks();
    this->updateArmed(true);
    this->refilter();
    this->relayout();

    if (favoritesAbove && m_sections.front().visible) {
        float grown = favoritesBottom - m_sections.front().bottom;
        m_scroll = std::clamp(m_scroll + grown, 0.f, this->maxScroll());
        m_scrollTarget = std::clamp(m_scrollTarget + grown, 0.f, this->maxScroll());
        this->applyScroll();
    }

    // The tooltip says whether the object is a favorite, so it shows the new state at once.
    this->hover(screenPoint);
    if (m_hoveredCell) this->setTooltipCell(m_hoveredCell, true);
}

void carbon::Drawer::hover(CCPoint screenPoint) {
    m_hoverPoint = screenPoint;
    m_hasHoverPoint = true;
    auto cell = this->cellAt(screenPoint);
    this->setHovered(cell, cell ? nullptr : this->headerAt(screenPoint));
}

void carbon::Drawer::clearHover() {
    m_hasHoverPoint = false;
    this->setHovered(nullptr, nullptr);
}

carbon::ObjectCell* carbon::Drawer::cellAt(CCPoint screenPoint) {
    if (!this->listContains(screenPoint)) return nullptr;
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto cell : m_onScreen) {
        if (cell->boundingBox().containsPoint(local)) return cell;
    }
    return nullptr;
}

carbon::SectionHeader* carbon::Drawer::headerAt(CCPoint screenPoint) {
    if (!this->listContains(screenPoint)) return nullptr;
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto const& section : m_sections) {
        if (section.visible && section.header->boundingBox().containsPoint(local)) return section.header;
    }
    return nullptr;
}

void carbon::Drawer::setHovered(ObjectCell* cell, SectionHeader* header) {
    if (header != m_hoveredHeader) {
        if (m_hoveredHeader) m_hoveredHeader->setHovered(false);
        m_hoveredHeader = header;
        if (header) header->setHovered(true);
    }

    if (cell == m_hoveredCell) return;
    if (m_hoveredCell) m_hoveredCell->setHovered(false);
    m_hoveredCell = cell;
    if (cell) cell->setHovered(true);
    this->setTooltipCell(cell, false);
}

void carbon::Drawer::setTooltipCell(ObjectCell* cell, bool now) {
    m_tooltipCell = cell;
    m_tooltipTimer = 0.f;
    if (!cell) {
        m_tooltip->hide();
        return;
    }
    // Once one tooltip has shown, moving on to the next cell shows its tooltip at once.
    if (now || m_tooltip->isVisible() || m_tooltipWarm > 0.f) this->showTooltip();
}

void carbon::Drawer::updateTooltip(float dt) {
    if (m_tooltip->isVisible()) {
        m_tooltipWarm = theme::tooltipCooldown;
        return;
    }
    m_tooltipWarm = std::max(0.f, m_tooltipWarm - dt);
    if (!m_tooltipCell) return;
    m_tooltipTimer += dt;
    if (m_tooltipTimer >= theme::tooltipDelay) this->showTooltip();
}

void carbon::Drawer::showTooltip() {
    if (!m_tooltipCell) return;
    // Another mod's button: its name, when its mod gave it one, and where it comes from.
    if (m_tooltipCell->isButton()) {
        auto const& name = m_tooltipCell->buttonName();
        m_tooltip->setText(name.empty() ? std::string("Button") : name, {m_tooltipCell->buttonNote()});
        m_tooltip->showAt(screenRect(m_tooltipCell));
        return;
    }
    int id = m_tooltipCell->objectID();

    // Saved objects have no names, and their IDs are only keys, so they show neither.
    auto title = id < 0 ? std::string("Saved object") : names::displayName(id);
    std::vector<std::string> details;
    if (id > 0) details.push_back(fmt::format("ID {}", id));
    details.push_back(favorites::contains(id) ? "Right-click to remove from Favorites" : "Right-click to add to Favorites");

    m_tooltip->setText(title, details);
    m_tooltip->showAt(screenRect(m_tooltipCell));
}
