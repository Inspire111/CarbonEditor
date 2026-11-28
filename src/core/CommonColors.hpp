#pragma once

#include "core/ObjectState.hpp"

#include <cstddef>
#include <vector>

namespace carbon {
    class EditorBridge;

    // Common Colors (PLAN.md, Phase 6 changes): the colors the most objects in the open level use,
    // on their Base or Detail, for the panel to set in one click.
    struct CommonColor {
        ColorState state;      // what setting it writes: a channel, and its HSV
        std::size_t uses = 0;  // how many colors in the level are this one
        bool blending = false; // its channel draws with blending

        bool operator==(CommonColor const&) const = default;
    };

    // unified: the level uses Unified Colors, so only the colors it offers count, as it writes
    // them: red with its hue, saturation and brightness, black, Light Background and the player
    // colors, red and black with or without blending. Otherwise every color an object picked a
    // channel for counts, with its HSV as it is. Colors still on their object's default never
    // count. Most used first, at most `limit`.
    std::vector<CommonColor> findCommonColors(EditorBridge const& bridge, bool unified, std::size_t limit);
}
