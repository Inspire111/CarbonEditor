#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace carbon {
    class ObjectCatalog;

    // Finds catalog objects by name or ID (PLAN.md, Phase 4). It is built once per editor session
    // from the object names loaded then, and must be rebuilt if names::generation() changes.
    //
    // Matching ignores case, spaces and punctuation. Space closes the drawer, so a query never
    // has spaces, and "movetrig" still finds "Move Trigger".
    class SearchIndex {
    public:
        // How well an object matches, best first.
        enum class Tier {
            ExactName,  // the whole name
            NameStart,  // the start of the name
            WordStart,  // the start of a later word, running on into the words after it if long enough
            Substring,  // anywhere in the name
            ID,         // the object ID, exactly
        };

        struct Match {
            int objectID = 0;
            Tier tier = Tier::ExactName;
        };

        void build(ObjectCatalog const& catalog);

        // Best match first. Within a tier, a match that ends where a word ends comes first ("color"
        // finds Color Trigger before Colored Square), then the catalog's order. A query without
        // letters or digits matches nothing.
        std::vector<Match> search(std::string_view query) const;

        // How well a drawer section's title matches a query, by the same rules: the whole title,
        // its start, or the start of a later word. Never its middle, or a one-letter query would
        // bring in most sections. Nothing when it doesn't match.
        static std::optional<Tier> matchTitle(std::string_view title, std::string_view query);

        std::size_t size() const { return m_entries.size(); }
        std::size_t namedCount() const;
        unsigned namesGeneration() const { return m_namesGeneration; }

    private:
        struct Entry {
            int objectID = 0;
            std::string key;                     // the name's letters and digits, lower case
            std::vector<std::size_t> wordStarts;  // where each word of the name starts in key
            std::string idText;
        };

        std::vector<Entry> m_entries;  // in catalog order
        unsigned m_namesGeneration = 0;
    };
}
