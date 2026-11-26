#include "data/ObjectCatalog.hpp"

#include <algorithm>
#include <array>
#include <unordered_set>

namespace {
    struct TabName {
        char const* key;
        char const* title;
    };

    // By vanilla's tab index. The keys are the names Node IDs gives the tab bars.
    constexpr std::array<TabName, 14> kTabNames{{
        {"block", "Blocks"},
        {"outline", "Outlines"},
        {"slope", "Slopes"},
        {"hazard", "Hazards"},
        {"3d", "3D"},
        {"portal", "Portals"},
        {"monster", "Monsters"},
        {"pixel", "Pixel Art"},
        {"collectible", "Collectibles"},
        {"icon", "Icons"},
        {"deco", "Decoration"},
        {"sawblade", "Sawblades"},
        {"trigger", "Triggers"},
        {"custom", "Saved"},
    }};
}

carbon::ObjectCatalog::ObjectCatalog(std::vector<EditorBridge::BuildTab> const& tabs) {
    for (auto const& tab : tabs) {
        Category category;
        category.tab = tab.index;
        category.saved = tab.saved;
        category.objectIDs = tab.objectIDs;
        if (tab.index >= 0 && tab.index < static_cast<int>(kTabNames.size())) {
            category.key = kTabNames[tab.index].key;
            category.title = kTabNames[tab.index].title;
        }
        else {
            // A tab a later GD version adds.
            category.key = "tab-" + std::to_string(tab.index);
            category.title = "Tab " + std::to_string(tab.index);
        }
        if (tab.saved) category.title = kTabNames.back().title;
        m_categories.push_back(std::move(category));
    }

    // Saved goes last, where vanilla's custom tab sat.
    std::stable_sort(m_categories.begin(), m_categories.end(), [](Category const& a, Category const& b) {
        if (a.saved != b.saved) return b.saved;
        return a.tab < b.tab;
    });

    // An object in more than one tab is listed once, where it first appears.
    std::unordered_set<int> seen;
    for (auto const& category : m_categories) {
        if (category.saved) continue;
        for (int id : category.objectIDs) {
            if (seen.insert(id).second) m_objects.push_back(id);
        }
    }
}

std::size_t carbon::ObjectCatalog::savedCount() const {
    std::size_t count = 0;
    for (auto const& category : m_categories) {
        if (category.saved) count += category.objectIDs.size();
    }
    return count;
}
