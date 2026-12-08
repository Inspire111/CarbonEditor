#pragma once

#include "core/ObjectState.hpp"
#include "query/Syntax.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Looking a query's names up and running it (PLAN.md, "Select tool and rail changes", "The query
// language"). Like query/Syntax.hpp, nothing here knows about GD: EditorBridge reads each object's
// facts into an Object, and the build tabs come in as a Catalog.
namespace carbon::query {
    // A name the way queries write it: lower case, with each run of other characters as one
    // underscore. "Non-Colorable Outline Slope" is non_colorable_outline_slope.
    std::string snakeCase(std::string_view name);

    // The build tabs a query can select from, and their objects' names.
    class Catalog {
    public:
        struct Tab {
            std::string key;    // Node IDs' name for the tab: "outline"
            std::string title;  // the drawer's: "Outlines"
            std::vector<int> objectIDs;
        };

        Catalog() = default;
        // nameOf gives an object's GDObjectNames name, or "" when it has none. Saved objects (the
        // custom tab) don't belong here: once placed they are ordinary objects.
        Catalog(std::vector<Tab> tabs, std::function<std::string(int)> const& nameOf);

        std::vector<Tab> const& tabs() const { return m_tabs; }
        // The tab a name means (in lower case): its key or title, singular or plural.
        std::optional<std::size_t> findTab(std::string_view name) const;
        // The objects a name means in a tab: one, unless two names read the same in snake case.
        std::vector<int> const* findObjects(std::size_t tab, std::string_view name) const;
        // The tabs with an object of this name.
        std::vector<std::size_t> tabsWithObject(std::string_view name) const;
        // Every name the tabs go by, and every object name in a tab, for suggestions.
        std::vector<std::string> const& tabNames() const { return m_tabNameList; }
        std::vector<std::string> const& objectNames(std::size_t tab) const { return m_objectNameLists[tab]; }
        // How the tab is written in queries (its title in snake case).
        std::string const& tabName(std::size_t tab) const { return m_queryNames[tab]; }

    private:
        std::vector<Tab> m_tabs;
        std::vector<std::string> m_queryNames;
        std::unordered_map<std::string, std::size_t> m_tabByName;
        std::vector<std::string> m_tabNameList;
        std::vector<std::unordered_map<std::string, std::vector<int>>> m_objectsByName;  // by tab
        std::vector<std::vector<std::string>> m_objectNameLists;
    };

    // What a query reads about objects, so EditorBridge fills in only that.
    enum Need : unsigned {
        NeedTransform = 1u << 0,  // position, rotation, scale
        NeedGroups = 1u << 1,
        NeedColors = 1u << 2,
        NeedLayers = 1u << 3,     // editor layers, Z layer and Z order
        NeedFlow = 1u << 4,       // channels, material, Control ID
        NeedFlags = 1u << 5,      // the panel's tick boxes
    };

    // One of an object's colors, as the panel shows it.
    struct ColorFacts {
        bool present = false;    // the object has the color and may pick its channel
        int channel = 0;         // the channel it shows: its own, or its default
        bool isDefault = true;   // still on its default
        int hue = 0;             // as the panel's sliders read it: degrees
        int saturation = 100;    // hundredths
        int brightness = 100;    // hundredths
        bool blending = false;   // its channel draws with blending
    };

    // One object, as the panel shows it.
    struct Object {
        int id = 0;
        double x = 0.0;
        double y = 0.0;
        double rotation = 0.0;   // -180 to 180 degrees, clockwise as GD turns
        double scaleX = 1.0;
        double scaleY = 1.0;
        std::array<int, 10> groups{};  // GD allows ten
        int groupCount = 0;
        ColorFacts base;
        ColorFacts detail;
        int editorLayer = 0;
        int editorLayer2 = 0;    // 0 for none, as vanilla reads it
        int zLayer = 0;          // the layer it draws on (GD's ZLayer values, B5 = -5 to T4 = 11)
        int zOrder = 0;          // the Z order it draws with
        std::optional<int> channel;    // only triggers that can be ordered have one
        int enterChannel = 0;
        int material = 0;
        std::optional<int> controlID;  // only triggers have one
        std::array<bool, kObjectFlagCount> flags{};
    };

    // A query looked up against a catalog, ready to run on every object of a level.
    class Query {
    public:
        // What it reads about objects (Need bits).
        unsigned needs() const { return m_needs; }
        // Whether a SELECT entry lists objects with this ID. Only those can match, so only their
        // facts need reading.
        bool lists(int objectID) const;
        // Whether the object is selected: the conditions hold for the most specific SELECT entry
        // that lists it (an object kind beats its tab, a tab beats *), or for one of them when
        // several are as specific.
        bool matches(Object const& object) const;

        // The compiled conditions, which compile() fills in.
        enum class Property : std::uint8_t {
            ID, X, Y, Rotation, ScaleX, ScaleY, Group,
            BaseColor, BaseHue, BaseSaturation, BaseBrightness,
            DetailColor, DetailHue, DetailSaturation, DetailBrightness,
            EditorLayer, EditorLayer1, EditorLayer2, ZLayer, ZOrder,
            Channel, EnterChannel, Material, ControlID,
            // Either color: one of the object's colors matching is enough.
            AnyColor, AnyHue, AnySaturation, AnyBrightness,
        };
        enum class Test : std::uint8_t { Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual, Between, In };
        enum class Option : std::uint8_t { Flag, BaseBlending, DetailBlending, AnyBlending };
        // A color a condition names: a channel, or one of Unified Colors' names.
        struct Color {
            enum class Kind : std::uint8_t { Channel, Red, Black, LightBG, Player1, Player2, Default };
            Kind kind = Kind::Channel;
            int channel = 0;
        };
        struct Node {
            enum class Kind : std::uint8_t { And, Or, Not, Test, Option };
            Kind kind = Kind::Test;
            int entry = -1;  // the SELECT entry an aliased condition is about; -1 for every entry
            std::vector<int> children;
            Property property = Property::ID;
            Test test = Test::Equal;
            bool negated = false;
            std::vector<std::int64_t> numbers;  // in the property's units
            std::vector<Color> colors;
            Option option = Option::Flag;
            ObjectFlag flag = ObjectFlag::DontFade;
        };

    private:
        friend class Compiler;

        // Kleene's three values, plus Skip for a condition about another entry, which drops out of
        // the AND or OR around it.
        enum class Truth : std::uint8_t { False, True, Unknown, Skip };
        Truth evaluate(int node, Object const& object, int entry) const;
        Truth test(Node const& node, Object const& object) const;

        unsigned m_needs = 0;
        std::vector<Node> m_nodes;
        int m_root = -1;  // no WHERE: every listed object matches
        std::vector<int> m_allEntries;  // * entries
        std::unordered_map<int, std::vector<int>> m_tabEntries;   // object ID: the tab entries listing it
        std::unordered_map<int, std::vector<int>> m_kindEntries;  // object ID: the entries naming its kind
    };

    struct Compiled {
        std::optional<Query> query;
        std::optional<Error> error;
    };
    // Reads a query and looks its names up in the catalog.
    Compiled compile(std::string_view text, Catalog const& catalog);

    // The names a query can use after an alias or alone, in the forms the language shows them:
    // properties (x, group, base_color.hue…) and options (hide, extra_sticky, blending…).
    std::vector<std::string> const& propertyNames();
    std::vector<std::string> const& optionNames();
    // Whether a name (in lower case, dots written as underscores) is one of the ways to write a
    // property or an option.
    bool isPropertyName(std::string_view name);
    bool isOptionName(std::string_view name);
    // What a property compares with, for suggesting values.
    enum class ValueKind { Number, Color, ZLayer };
    std::optional<ValueKind> valueKindOf(std::string_view propertyName);
    // The names a color or Z layer comparison takes.
    std::vector<std::string> const& colorNames();
    std::vector<std::string> const& zLayerNames();
}
