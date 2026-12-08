#pragma once

#include "query/Assist.hpp"

#include <Geode/Geode.hpp>

#include <cstddef>
#include <functional>
#include <vector>

namespace carbon {
    class SuggestionRow;

    // The list under the caret in the Code tab (PLAN.md, part 3): what can be typed there, best
    // first, one row highlighted. Up and Down move the highlight and Tab or Enter take it
    // (InputRouter passes those keys on); a click takes a row. Each row says what kind of name it is.
    class SuggestionList : public cocos2d::CCNode {
    public:
        // onPick gets the index of the row taken.
        static SuggestionList* create(std::function<void(std::size_t)> onPick);

        // Shows these rows with its top left corner at this point in its parent's space, and the
        // first row highlighted.
        void show(std::vector<query::Suggestion> const& items, cocos2d::CCPoint topLeft);
        void hide();
        bool isOpen() const { return m_open; }
        std::vector<query::Suggestion> const& items() const { return m_items; }
        std::size_t highlighted() const { return m_highlighted; }
        // Moves the highlight, wrapping around the ends.
        void move(int delta);
        // The size the rows take, for placing the list before it shows.
        cocos2d::CCSize sizeFor(std::vector<query::Suggestion> const& items) const;

        bool contains(cocos2d::CCPoint screenPoint);
        void hover(cocos2d::CCPoint screenPoint);
        // What covers the list (the context menu), so its rows don't take presses there.
        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered) { m_coveredBy = std::move(covered); }
        bool isCovered(cocos2d::CCPoint screenPoint) const { return m_coveredBy && m_coveredBy(screenPoint); }

        // Called by the rows.
        void pick(std::size_t index);

    private:
        bool init(std::function<void(std::size_t)> onPick);
        void updateHighlight();

        std::function<void(std::size_t)> m_onPick;
        std::function<bool(cocos2d::CCPoint)> m_coveredBy;
        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        std::vector<SuggestionRow*> m_rows;
        std::vector<query::Suggestion> m_items;
        std::size_t m_highlighted = 0;
        bool m_open = false;
    };
}
