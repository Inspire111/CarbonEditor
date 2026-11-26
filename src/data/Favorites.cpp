#include "data/Favorites.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <optional>

using namespace geode::prelude;

namespace {
    constexpr char const* kKey = "favorites";

    // Read from the saved values the first time they are needed. Main thread only.
    std::optional<std::vector<int>> s_favorites;
    unsigned s_generation = 0;

    std::vector<int>& stored() {
        if (!s_favorites) {
            s_favorites = Mod::get()->getSavedValue<std::vector<int>>(kKey, {});
            // Duplicates and 0 can only come from a hand-edited file.
            auto& ids = *s_favorites;
            std::vector<int> unique;
            for (int id : ids) {
                if (id != 0 && std::find(unique.begin(), unique.end(), id) == unique.end()) unique.push_back(id);
            }
            ids = std::move(unique);
        }
        return *s_favorites;
    }
}

std::vector<int> const& carbon::favorites::all() {
    return stored();
}

bool carbon::favorites::contains(int objectID) {
    auto const& ids = stored();
    return std::find(ids.begin(), ids.end(), objectID) != ids.end();
}

void carbon::favorites::toggle(int objectID) {
    if (objectID == 0) return;
    auto& ids = stored();
    auto it = std::find(ids.begin(), ids.end(), objectID);
    if (it != ids.end()) ids.erase(it);
    else ids.push_back(objectID);
    ++s_generation;

    Mod::get()->setSavedValue(kKey, ids);
    // Geode also saves when the game closes; saving now keeps them if it crashes first.
    auto saved = Mod::get()->saveData();
    if (!saved) log::warn("Couldn't save favorites: {}", saved.unwrapErr());
}

unsigned carbon::favorites::generation() {
    return s_generation;
}
