#pragma once

#include "core/ModTabs.hpp"
#include "data/SearchIndex.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/TextInput.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace carbon {
    class CarbonEditor;
    class CoverableInput;
    class DrawerMenu;
    class EditorBridge;
    class ObjectCell;
    class SectionHeader;
    class Tooltip;

    // The item drawer along the bottom of the screen (PLAN.md, Phase 5): a search field above
    // collapsible sections of objects, Favorites first, then one per build tab, then Saved, then
    // what other mods add to the editor's tabs (core/ModTabs, Phase 7), whose buttons the drawer
    // shows and presses. Clicking an object arms it; right-clicking it adds it to Favorites or
    // takes it out. InputRouter opens and closes the drawer and feeds it hover, right clicks and
    // the wheel.
    class Drawer : public cocos2d::CCNode {
    public:
        static Drawer* create(EditorBridge& bridge, CarbonEditor& editor);

        // Lays it out along the bottom of a screen of this size, from x = left to `right` points
        // short of the right edge.
        void layout(cocos2d::CCSize screen, float left, float right);
        // Runs every frame: slides, scrolls smoothly, follows the armed object, times the tooltip,
        // and closes when a playtest starts.
        void refresh(float dt);

        bool isOpen() const { return m_open; }
        // Opening re-reads the catalog (the player may have saved new objects) and builds every
        // cell the first time.
        void open(bool focusSearch = true);
        // Dismissing the drawer also disarms: an object is armed only while the drawer is open.
        void close();
        void toggle();
        // While Carbon's UI is hidden, the drawer steps aside as it does for a playtest.
        void setAway(bool away) { m_away = away; }
        // How much of the screen's bottom edge it covers now, in points. It changes while it slides.
        float coveredHeight();
        // Whether a screen point (in points) is on the drawer.
        bool contains(cocos2d::CCPoint screenPoint);
        // Whether a screen point is on the visible part of the object list.
        bool listContains(cocos2d::CCPoint screenPoint);
        // What floats above the drawer (the Select window), so its cells and search field don't
        // take presses there.
        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered);
        bool isCovered(cocos2d::CCPoint screenPoint) const { return m_coveredBy && m_coveredBy(screenPoint); }

        bool isSearchFocused() const;
        // Esc: clears the search, or closes the drawer when there is nothing to clear.
        void escape();
        // Enter in the search field: arms the highlighted object, or while searching the first one
        // shown. The drawer stays open, since closing it disarms. While searching, the best match is
        // highlighted and armed already, and the arrow keys arm what they highlight.
        void armHighlighted();
        // Arrow keys in the search field: the first press highlights the first object shown, the
        // next ones move the highlight through the grid, and Up from the top row goes back to the
        // field. False when the key did nothing, so the field can use it.
        bool moveHighlight(int dx, int dy);

        // Input from InputRouter, at screen points.
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        void rightClick(cocos2d::CCPoint screenPoint);
        // Scrolls the list by wheel notches (positive goes up). False when the point isn't on
        // the drawer, so the wheel goes to the canvas.
        bool scrollWheel(cocos2d::CCPoint screenPoint, float notches);

        // Called by its cells and headers.
        void onCellClicked(ObjectCell* cell);
        void toggleSection(std::size_t index);

    private:
        struct Section {
            std::string key;    // "favorites", or the catalog category's key
            std::string title;
            bool favorites = false;
            SectionHeader* header = nullptr;
            std::vector<ObjectCell*> cells;  // in catalog order; Favorites in the order they were added
            std::vector<ObjectCell*> shown;  // laid out now: every cell, or the matches, best first
            int bestRank = 0;                // while searching, the rank of its best match
            // While searching, how well the query matches the section's own title (then it shows
            // every object it holds).
            std::optional<SearchIndex::Tier> titleMatch;
            bool visible = false;            // laid out at all
            bool expanded = false;           // its cells are laid out
            float top = 0.f;                 // list position of its header's top edge (0 or below)
            float bottom = 0.f;              // list position of its last row's bottom edge
        };

        Drawer(EditorBridge& bridge, CarbonEditor& editor);
        bool init() override;
        // Slides out without disarming (a playtest starting).
        void hide();
        // While searching: highlights and arms the best match.
        void armTopResult();

        // Sections and cells.
        void build();
        void syncCatalog();
        void clearSections();
        void fillSection(Section& section, std::vector<int> const& objectIDs);
        void fillModTab(Section& section, ModTab const& tab);
        void fillFavorites();
        void destroyCells(Section& section);
        ObjectCell* makeCell(int objectID);
        ObjectCell* makeButtonCell(ModTabItem const& item, std::string const& note);
        // The first object (not a mod's button) in the laid-out rows, top to bottom.
        ObjectCell* firstShownObject() const;
        // Presses a mod's button cell; disarms when that turned on a canvas tool.
        void pressButton(ObjectCell* cell);

        // Searching and layout.
        void onSearchChanged(std::string const& text);
        void refilter();
        void relayout();
        void applySlide();
        void applyScroll();
        float maxScroll() const;
        void cull();
        void updateScrollbar();
        void updateArmed(bool force);
        void updateFavoriteMarks();
        void updateResultCount();
        void drawSearchField(bool focused);

        // The arrow keys' highlight.
        struct Row {
            std::size_t section;  // index into m_sections
            std::size_t first;    // index of its first cell in the section's shown cells
            std::size_t count;
        };
        struct GridPosition {
            std::size_t row;
            std::size_t column;
        };
        std::optional<GridPosition> highlightPosition() const;
        ObjectCell* cellAt(GridPosition position) const;
        void setHighlight(ObjectCell* cell);
        void reveal(std::size_t row);

        // Hover and tooltip.
        ObjectCell* cellAt(cocos2d::CCPoint screenPoint);
        SectionHeader* headerAt(cocos2d::CCPoint screenPoint);
        void setHovered(ObjectCell* cell, SectionHeader* header);
        // The cell the tooltip describes: the hovered one, or the highlighted one after an arrow
        // key. `now` skips the delay.
        void setTooltipCell(ObjectCell* cell, bool now);
        void updateTooltip(float dt);
        void showTooltip();

        EditorBridge& m_bridge;
        CarbonEditor& m_editor;

        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_topBorder = nullptr;
        cocos2d::CCDrawNode* m_searchBackground = nullptr;
        CoverableInput* m_search = nullptr;
        std::function<bool(cocos2d::CCPoint)> m_coveredBy;
        geode::Label* m_resultCount = nullptr;
        cocos2d::CCClippingNode* m_clip = nullptr;
        cocos2d::CCLayerColor* m_stencil = nullptr;
        cocos2d::CCNode* m_list = nullptr;  // scrolls inside m_clip
        DrawerMenu* m_menu = nullptr;       // every header and cell
        geode::Label* m_favoritesHint = nullptr;
        cocos2d::CCLayerColor* m_scrollbar = nullptr;
        Tooltip* m_tooltip = nullptr;

        std::vector<Section> m_sections;          // Favorites, the catalog's categories, then m_modTabs
        std::vector<ModTab> m_modTabs;            // other mods' editor tabs, as last read
        std::unordered_set<int> m_modObjects;     // the objects those tabs hold
        std::vector<std::size_t> m_order;         // indices into m_sections, in display order
        std::unordered_set<std::string> m_collapsed;  // by section key, for this editor session
        std::vector<ObjectCell*> m_onScreen;      // the cells cull() left visible
        std::vector<Row> m_rows;                  // the laid-out rows of cells, top to bottom
        ObjectCell* m_highlight = nullptr;        // the arrow keys' highlight, if any
        bool m_built = false;

        std::string m_query;
        std::vector<SearchIndex::Match> m_matches;

        bool m_open = false;
        bool m_reopenAfterPlaytest = false;  // it was open when a playtest started or the UI was hidden
        bool m_away = false;                 // Carbon's UI is hidden
        float m_slide = 0.f;  // 0 closed, 1 open
        float m_left = 0.f;
        cocos2d::CCSize m_size;
        cocos2d::CCSize m_viewport;  // the visible part of the list
        float m_listHeight = 0.f;
        float m_scroll = 0.f;        // how far the list is scrolled down, in points
        float m_scrollTarget = 0.f;  // where smooth scrolling is heading

        int m_armedID = 0;
        ObjectCell* m_hoveredCell = nullptr;
        SectionHeader* m_hoveredHeader = nullptr;
        ObjectCell* m_tooltipCell = nullptr;
        cocos2d::CCPoint m_hoverPoint;
        bool m_hasHoverPoint = false;
        float m_tooltipTimer = 0.f;  // how long the current cell has been hovered without a tooltip
        float m_tooltipWarm = 0.f;   // time left in which hovering another cell shows its tooltip at once
    };
}
