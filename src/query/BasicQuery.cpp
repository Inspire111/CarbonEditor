#include "query/BasicQuery.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>

namespace {
    using carbon::query::Filter;
    using carbon::query::FilterSpec;

    // In Filter's order. Ranges and steps follow the panel's fields: X and Y in hundredths of a
    // unit (vanilla keeps objects from -3000 to 240000 across and up to 30090 high), rotation in
    // hundredths of a degree, scale in thousandths, hue in degrees, saturation and brightness in
    // hundredths.
    constexpr FilterSpec kFilters[] = {
        {"Group ID", "group", 0, 1, 9999, 1, 1},
        {"X", "x", 2, -300000, 24000000, 100, 0},
        {"Y", "y", 2, -300000, 3009000, 100, 0},
        {"Rotation", "rotation", 2, -18000, 18000, 100, 0},
        {"Scale X", "scale_x", 3, 0, 100000, 10, 1000},
        {"Scale Y", "scale_y", 3, 0, 100000, 10, 1000},
        {"Editor layer", "editor_layer", 0, 0, 9999, 1, 0},
        {"Enter Channel", "enter_channel", 0, 0, 9999, 1, 0},
        {"Material", "material", 0, 0, 9999, 1, 0},
        {"Hue", "base_color.hue", 0, -180, 180, 1, 0},
        {"Saturation", "base_color.saturation", 2, 0, 100, 1, 100},
        {"Brightness", "base_color.brightness", 2, 0, 100, 1, 100},
        {"Hue", "detail_color.hue", 0, -180, 180, 1, 0},
        {"Saturation", "detail_color.saturation", 2, 0, 100, 1, 100},
        {"Brightness", "detail_color.brightness", 2, 0, 100, 1, 100},
    };
    static_assert(std::size(kFilters) == carbon::query::kFilterCount);
}

std::array<carbon::query::ZLayerChoice, 9> const carbon::query::kZLayerChoices{{
    {"B5", "b5", -5}, {"B4", "b4", -3}, {"B3", "b3", -1}, {"B2", "b2", 1}, {"B1", "b1", 3},
    {"T1", "t1", 5}, {"T2", "t2", 7}, {"T3", "t3", 9}, {"T4", "t4", 11},
}};

carbon::query::FilterSpec const& carbon::query::spec(Filter filter) {
    return kFilters[static_cast<std::size_t>(filter)];
}

bool carbon::query::BasicFilters::isEmpty() const {
    bool anyRange = std::any_of(ranges.begin(), ranges.end(), [](Range const& range) {
        return range.from || range.to;
    });
    return !anyRange && !blending && zLayers.empty();
}

std::string carbon::query::formatValue(int value, int decimals) {
    if (decimals <= 0) return std::to_string(value);
    int units = 1;
    for (int i = 0; i < decimals; ++i) units *= 10;
    auto text = std::format("{}{}.{:0{}}", value < 0 ? "-" : "", std::abs(value) / units, std::abs(value) % units, decimals);
    while (text.back() == '0') text.pop_back();
    if (text.back() == '.') text.pop_back();
    return text;
}

std::string carbon::query::toCode(BasicFilters const& filters) {
    std::vector<std::string> conditions;
    for (std::size_t i = 0; i < kFilterCount; ++i) {
        auto const& range = filters.ranges[i];
        if (!range.from && !range.to) continue;
        auto const& filter = kFilters[i];
        // One value alone is matched exactly; two make a range, whichever order they came in.
        if (range.from && range.to && *range.from != *range.to) {
            int low = std::min(*range.from, *range.to);
            int high = std::max(*range.from, *range.to);
            conditions.push_back(std::format(
                "{} BETWEEN {} AND {}", filter.property, formatValue(low, filter.decimals), formatValue(high, filter.decimals)
            ));
        }
        else {
            int value = range.from ? *range.from : *range.to;
            conditions.push_back(std::format("{} = {}", filter.property, formatValue(value, filter.decimals)));
        }
    }
    if (filters.blending) conditions.push_back(*filters.blending ? "IS blending" : "IS NOT blending");
    if (!filters.zLayers.empty()) {
        std::vector<std::string> names;
        for (auto const& choice : kZLayerChoices) {
            if (std::find(filters.zLayers.begin(), filters.zLayers.end(), choice.value) != filters.zLayers.end()) {
                names.push_back(choice.name);
            }
        }
        if (names.size() == 1) {
            conditions.push_back(std::format("z_layer = {}", names.front()));
        }
        else {
            std::string list;
            for (auto const& name : names) list += (list.empty() ? "" : ", ") + name;
            conditions.push_back(std::format("z_layer IN ({})", list));
        }
    }

    std::string code = "SELECT *";
    for (std::size_t i = 0; i < conditions.size(); ++i) {
        code += i == 0 ? "\nWHERE " : "\n  AND ";
        code += conditions[i];
    }
    return code;
}
