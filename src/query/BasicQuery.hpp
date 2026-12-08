#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The Select tool's Basic tab (PLAN.md, "Select tool and rail changes"): a fixed set of filters
// that write a query in the language of query/Syntax.hpp, so the Code tab and saved queries run
// what it makes the same way.
namespace carbon::query {
    // In the order the tab lists them: the left column, then the right one's Base and Detail.
    enum class Filter : std::uint8_t {
        Group, X, Y, Rotation, ScaleX, ScaleY, EditorLayer, EnterChannel, Material,
        BaseHue, BaseSaturation, BaseBrightness,
        DetailHue, DetailSaturation, DetailBrightness,
    };
    constexpr std::size_t kFilterCount = static_cast<std::size_t>(Filter::DetailBrightness) + 1;

    struct FilterSpec {
        char const* label;     // the tab's row label
        char const* property;  // what it compares, in the language
        int decimals;          // values count in this unit, as the panel's fields do (hundredths for X)
        int min;
        int max;
        int step;              // a drag step, or Up and Down, changes it by this many units
        int origin;            // where a drag of the empty field starts (scale 1, saturation 1)
    };
    FilterSpec const& spec(Filter filter);

    // The Z layers the tab offers, back to front, with GD's ZLayer values.
    struct ZLayerChoice {
        char const* label;  // B5
        char const* name;   // b5, as the language writes it
        int value;
    };
    extern std::array<ZLayerChoice, 9> const kZLayerChoices;

    struct BasicFilters {
        // A filter's From and To, in its units. One alone matches that value, both the range
        // between them, and neither anything.
        struct Range {
            std::optional<int> from;
            std::optional<int> to;
            bool operator==(Range const&) const = default;
        };
        std::array<Range, kFilterCount> ranges{};
        std::optional<bool> blending;  // Any (nothing), Yes or No: the Base's color blends
        std::vector<int> zLayers;      // the Z layers picked, as ZLayer values; none for any

        Range& operator[](Filter filter) { return ranges[static_cast<std::size_t>(filter)]; }
        Range const& operator[](Filter filter) const { return ranges[static_cast<std::size_t>(filter)]; }
        bool isEmpty() const;
        bool operator==(BasicFilters const&) const = default;
    };

    // The query the filters write: SELECT *, then every filter that is set, joined with AND.
    std::string toCode(BasicFilters const& filters);
    // A value in a filter's units as the language writes it: 1550 hundredths is 15.5.
    std::string formatValue(int value, int decimals);
}
