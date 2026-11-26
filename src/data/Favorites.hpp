#pragma once

#include <vector>

// The player's favorite objects (PLAN.md, Phase 5), kept in the mod's saved values so they last
// across game restarts. Saved objects can be favorites too, by their (negative) keys.
namespace carbon::favorites {
    // In the order they were added.
    std::vector<int> const& all();
    bool contains(int objectID);
    // Adds or removes the object and saves at once.
    void toggle(int objectID);

    // Goes up on every change, so the drawer can tell its Favorites section is out of date.
    unsigned generation();
}
