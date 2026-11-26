#pragma once

#include "core/EditorBridge.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace carbon {
    // Every object vanilla's build tabs offer, grouped the way the tabs group them (PLAN.md,
    // Phase 4). Read from the open editor, so it matches the tabs with and without Editor Tab API,
    // which rebuilds them.
    class ObjectCatalog {
    public:
        struct Category {
            int tab = 0;            // vanilla's build tab index
            std::string key;        // Node IDs' name for the tab: "block" for block-tab-bar
            std::string title;      // the drawer section's title
            bool saved = false;     // the player's saved objects (vanilla's custom tab)
            std::vector<int> objectIDs;  // in the tab's order
        };

        ObjectCatalog() = default;
        explicit ObjectCatalog(std::vector<EditorBridge::BuildTab> const& tabs);

        // In vanilla's tab order, with Saved last.
        std::vector<Category> const& categories() const { return m_categories; }
        // Every object except the saved ones, each once, in category order.
        std::vector<int> const& objects() const { return m_objects; }
        std::size_t savedCount() const;
        bool contains(int objectID) const;
        // The background of the object's build-tab button (EditorBridge::BuildTab), 0 if unknown.
        int background(int objectID) const;

        // Same categories holding the same objects.
        bool operator==(ObjectCatalog const& other) const;

    private:
        std::vector<Category> m_categories;
        std::vector<int> m_objects;
        std::unordered_map<int, int> m_backgrounds;  // every object, saved ones too, with 0 for none
    };
}
