#include "core/CommonColors.hpp"

#include "core/EditorBridge.hpp"
#include "core/UnifiedColors.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <tuple>

namespace {
    // Colors the panel would show the same count as one: HSV to hundredths, as the panel shows it.
    using Key = std::tuple<int, long, long, long, bool, bool>;

    Key keyOf(carbon::ColorState const& state) {
        return {
            state.channel,
            std::lround(state.hue * 100.f),
            std::lround(state.saturation * 100.f),
            std::lround(state.brightness * 100.f),
            state.absoluteSaturation,
            state.absoluteBrightness,
        };
    }

    // The color as Unified Colors writes it, or none for one it doesn't offer.
    std::optional<carbon::ColorState> unifiedForm(carbon::ObjectColor const& color) {
        namespace unified = carbon::unified;
        using unified::Kind;
        carbon::ColorState state;
        switch (unified::kindOf(color)) {
            // Its channel (with or without blending), with the slider values as plain multipliers.
            case Kind::Red:
                return unified::withSliders(color, unified::slidersOf(color.state));
            // Black takes no HSV, and the set colors take none from Unified Colors.
            case Kind::Black:
            case Kind::Player1:
            case Kind::Player2:
            case Kind::LightBG:
                state.channel = color.channel;
                return state;
            case Kind::Unset:
            case Kind::Other:
                return std::nullopt;
        }
        return std::nullopt;
    }
}

std::vector<carbon::CommonColor> carbon::findCommonColors(EditorBridge const& bridge, bool unified, std::size_t limit) {
    std::map<Key, CommonColor> found;
    bridge.forEachLevelColor([&](ObjectColor const& color) {
        std::optional<ColorState> state;
        if (unified) {
            state = unifiedForm(color);
        }
        else if (!color.isDefault) {
            state = color.state;
            state->channel = color.channel;
        }
        if (!state) return;
        auto [entry, added] = found.try_emplace(keyOf(*state));
        if (added) entry->second.state = *state;
        ++entry->second.uses;
    });

    std::vector<CommonColor> colors;
    colors.reserve(found.size());
    for (auto const& [key, color] : found) colors.push_back(color);
    // Most used first. Colors used as often keep the map's order (by channel, then HSV), so the
    // list reads the same each time.
    std::stable_sort(colors.begin(), colors.end(), [](CommonColor const& a, CommonColor const& b) {
        return a.uses > b.uses;
    });
    if (colors.size() > limit) colors.resize(limit);
    for (auto& color : colors) color.blending = bridge.channelBlends(color.state.channel);
    return colors;
}
