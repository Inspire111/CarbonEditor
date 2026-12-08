#pragma once

#include "query/Query.hpp"
#include "query/Syntax.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Help for the Select tool's Code tab (PLAN.md, "Select tool and rail changes", part 3): how a
// query's text is colored, and what can be typed where the player types. Both read text that may
// be half written, so neither stops at a mistake. Like the rest of src/query, nothing here knows
// about GD.
namespace carbon::query {
    enum class Highlight : std::uint8_t { Keyword, Property, Option, Name, Number, String, Comment, Symbol };

    struct HighlightSpan {
        Span span;
        Highlight kind;
    };
    // Every piece of the text that isn't a space, in order. A string without its closing quote
    // runs to the end of its line.
    std::vector<HighlightSpan> highlight(std::string_view text);

    struct Suggestion {
        std::string text;  // what accepting it writes in place of the word being typed
        std::string kind;  // what it is, as the list says: tab, object, alias, property, option, value, keyword
    };
    struct Suggestions {
        std::size_t start = 0;          // where the word being typed starts (a byte offset); it ends at the caret
        std::vector<Suggestion> items;  // best first
    };
    // What can be typed at the caret (a byte offset): tabs after SELECT or a comma, a tab's objects
    // after its dot, aliases, properties and options in WHERE, options after IS, values after a
    // comparison, and keywords in between. Without `explicitly` (Ctrl+Space), it answers only once
    // something is typed, or right after a dot or IS.
    Suggestions suggest(std::string_view text, std::size_t caret, Catalog const& catalog, bool explicitly, std::size_t limit = 8);

    // Where a byte offset is in the text: its line and column, counted from 1, in characters.
    struct Position {
        std::size_t line = 1;
        std::size_t column = 1;
    };
    Position positionOf(std::string_view text, std::size_t offset);
}
