#include "query/Query.hpp"

#include "core/UnifiedColors.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>

namespace {
    using namespace carbon;
    using namespace carbon::query;
    using Property = Query::Property;
    using Test = Query::Test;
    using Option = Query::Option;
    using Color = Query::Color;
    using Node = Query::Node;

    // GD's highest color channel ID.
    constexpr int kMaxChannel = 1101;

    enum class ValueType : std::uint8_t {
        Number,  // one number
        List,    // several numbers, of which one is enough: the groups, the two editor layers
        Color,   // a channel, or one of Unified Colors' names
        Layer,   // a Z layer, by name
    };

    struct PropertySpec {
        Property property;
        char const* name;  // as the language shows it
        ValueType type;
        int decimals;      // a query's numbers count in this unit: the panel's precision
        unsigned need;
    };

    // In Property's order.
    constexpr PropertySpec kProperties[] = {
        {Property::ID, "id", ValueType::Number, 0, 0},
        {Property::X, "x", ValueType::Number, 2, NeedTransform},
        {Property::Y, "y", ValueType::Number, 2, NeedTransform},
        {Property::Rotation, "rotation", ValueType::Number, 2, NeedTransform},
        {Property::ScaleX, "scale_x", ValueType::Number, 3, NeedTransform},
        {Property::ScaleY, "scale_y", ValueType::Number, 3, NeedTransform},
        {Property::Group, "group", ValueType::List, 0, NeedGroups},
        {Property::BaseColor, "base_color", ValueType::Color, 0, NeedColors},
        {Property::BaseHue, "base_color.hue", ValueType::Number, 0, NeedColors},
        {Property::BaseSaturation, "base_color.saturation", ValueType::Number, 2, NeedColors},
        {Property::BaseBrightness, "base_color.brightness", ValueType::Number, 2, NeedColors},
        {Property::DetailColor, "detail_color", ValueType::Color, 0, NeedColors},
        {Property::DetailHue, "detail_color.hue", ValueType::Number, 0, NeedColors},
        {Property::DetailSaturation, "detail_color.saturation", ValueType::Number, 2, NeedColors},
        {Property::DetailBrightness, "detail_color.brightness", ValueType::Number, 2, NeedColors},
        {Property::EditorLayer, "editor_layer", ValueType::List, 0, NeedLayers},
        {Property::EditorLayer1, "editor_layer_1", ValueType::Number, 0, NeedLayers},
        {Property::EditorLayer2, "editor_layer_2", ValueType::Number, 0, NeedLayers},
        {Property::ZLayer, "z_layer", ValueType::Layer, 0, NeedLayers},
        {Property::ZOrder, "z_order", ValueType::Number, 0, NeedLayers},
        {Property::Channel, "channel", ValueType::Number, 0, NeedFlow},
        {Property::EnterChannel, "enter_channel", ValueType::Number, 0, NeedFlow},
        {Property::Material, "material", ValueType::Number, 0, NeedFlow},
        {Property::ControlID, "control_id", ValueType::Number, 0, NeedFlow},
        {Property::AnyColor, "color", ValueType::Color, 0, NeedColors},
        {Property::AnyHue, "hue", ValueType::List, 0, NeedColors},
        {Property::AnySaturation, "saturation", ValueType::List, 2, NeedColors},
        {Property::AnyBrightness, "brightness", ValueType::List, 2, NeedColors},
    };
    static_assert(std::size(kProperties) == static_cast<std::size_t>(Property::AnyBrightness) + 1);

    PropertySpec const& specOf(Property property) {
        return kProperties[static_cast<std::size_t>(property)];
    }

    bool isList(Property property) {
        return specOf(property).type == ValueType::List;
    }

    // Every way to write each property, with dots read as underscores (base_color.hue is
    // base_color_hue).
    std::unordered_map<std::string, Property> const& propertySpellings() {
        static auto const spellings = [] {
            std::unordered_map<std::string, Property> map;
            auto add = [&map](std::string name, Property property) { map.emplace(std::move(name), property); };
            add("id", Property::ID);
            add("object_id", Property::ID);
            add("x", Property::X);
            add("y", Property::Y);
            add("rotation", Property::Rotation);
            add("scale_x", Property::ScaleX);
            add("scalex", Property::ScaleX);
            add("scale_y", Property::ScaleY);
            add("scaley", Property::ScaleY);
            for (auto name : {"group", "groups", "group_id", "group_ids"}) add(name, Property::Group);

            // The two colors and their sliders, under the panel's names and the request's (main),
            // and either of them as `color`, or with no color named.
            struct Part {
                std::vector<std::string> prefixes;
                Property color, hue, saturation, brightness;
            };
            Part const parts[] = {
                {{"base_color", "base", "main_color", "main"},
                 Property::BaseColor, Property::BaseHue, Property::BaseSaturation, Property::BaseBrightness},
                {{"detail_color", "detail"},
                 Property::DetailColor, Property::DetailHue, Property::DetailSaturation, Property::DetailBrightness},
                {{"color", "colors"},
                 Property::AnyColor, Property::AnyHue, Property::AnySaturation, Property::AnyBrightness},
            };
            for (auto const& part : parts) {
                for (auto const& prefix : part.prefixes) {
                    add(prefix, part.color);
                    add(prefix + "_hue", part.hue);
                    add(prefix + "_saturation", part.saturation);
                    add(prefix + "_sat", part.saturation);
                    add(prefix + "_brightness", part.brightness);
                    add(prefix + "_bright", part.brightness);
                }
            }
            add("hue", Property::AnyHue);
            add("saturation", Property::AnySaturation);
            add("sat", Property::AnySaturation);
            add("brightness", Property::AnyBrightness);
            add("bright", Property::AnyBrightness);

            for (auto name : {"editor_layer", "editor_layers", "layer"}) add(name, Property::EditorLayer);
            add("editor_layer_1", Property::EditorLayer1);
            add("editor_layer1", Property::EditorLayer1);
            add("editor_layer_2", Property::EditorLayer2);
            add("editor_layer2", Property::EditorLayer2);
            add("z_layer", Property::ZLayer);
            add("zlayer", Property::ZLayer);
            add("z_order", Property::ZOrder);
            add("zorder", Property::ZOrder);
            add("channel", Property::Channel);
            add("enter_channel", Property::EnterChannel);
            add("material", Property::Material);
            add("control_id", Property::ControlID);
            return map;
        }();
        return spellings;
    }

    struct OptionSpec {
        char const* name;
        Option option;
        ObjectFlag flag;
    };

    // The panel's tick boxes, in its order, then the two colors' blending.
    constexpr OptionSpec kOptions[] = {
        {"dont_fade", Option::Flag, ObjectFlag::DontFade},
        {"dont_enter", Option::Flag, ObjectFlag::DontEnter},
        {"no_touch", Option::Flag, ObjectFlag::NoTouch},
        {"hide", Option::Flag, ObjectFlag::Hide},
        {"no_effects", Option::Flag, ObjectFlag::NoEffects},
        {"high_detail", Option::Flag, ObjectFlag::HighDetail},
        {"no_glow", Option::Flag, ObjectFlag::NoGlow},
        {"no_particles", Option::Flag, ObjectFlag::NoParticles},
        {"no_audio_scale", Option::Flag, ObjectFlag::NoAudioScale},
        {"scale_stick", Option::Flag, ObjectFlag::ScaleStick},
        {"group_parent", Option::Flag, ObjectFlag::GroupParent},
        {"area_parent", Option::Flag, ObjectFlag::AreaParent},
        {"dont_boost_x", Option::Flag, ObjectFlag::DontBoostX},
        {"dont_boost_y", Option::Flag, ObjectFlag::DontBoostY},
        {"single_ptouch", Option::Flag, ObjectFlag::SinglePTouch},
        {"passable", Option::Flag, ObjectFlag::Passable},
        {"non_stick_x", Option::Flag, ObjectFlag::NonStickX},
        {"non_stick_y", Option::Flag, ObjectFlag::NonStickY},
        {"extra_sticky", Option::Flag, ObjectFlag::ExtraSticky},
        {"extended_collision", Option::Flag, ObjectFlag::ExtendedCollision},
        {"center_effect", Option::Flag, ObjectFlag::CenterEffect},
        {"ice_block", Option::Flag, ObjectFlag::IceBlock},
        {"grip_slope", Option::Flag, ObjectFlag::GripSlope},
        // Either color's, the Base's, the Detail's (also as base_color IS blending).
        {"blending", Option::AnyBlending, ObjectFlag::DontFade},
        {"base_blending", Option::BaseBlending, ObjectFlag::DontFade},
        {"detail_blending", Option::DetailBlending, ObjectFlag::DontFade},
    };

    // Every way to write each option, as an index into kOptions. A color named before IS joins the
    // option's name: base_color IS blending reads as base_color_blending.
    std::unordered_map<std::string, std::size_t> const& optionSpellings() {
        static auto const spellings = [] {
            std::unordered_map<std::string, std::size_t> map;
            std::size_t any = 0, base = 0, detail = 0;
            for (std::size_t i = 0; i < std::size(kOptions); ++i) {
                map.emplace(kOptions[i].name, i);
                if (kOptions[i].option == Option::AnyBlending) any = i;
                if (kOptions[i].option == Option::BaseBlending) base = i;
                if (kOptions[i].option == Option::DetailBlending) detail = i;
            }
            for (auto name : {"color_blending", "colors_blending"}) map.emplace(name, any);
            for (auto name : {"base_color_blending", "main_blending", "main_color_blending"}) map.emplace(name, base);
            map.emplace("detail_color_blending", detail);
            return map;
        }();
        return spellings;
    }

    bool isColorName(std::string_view name) {
        for (auto color : {"base_color", "base", "main_color", "main", "detail_color", "detail", "color", "colors"}) {
            if (name == color) return true;
        }
        return false;
    }

    bool isPropertyOrOption(std::string const& name) {
        return propertySpellings().contains(name) || optionSpellings().contains(name);
    }

    std::optional<Color> colorNamed(std::string_view name) {
        using Kind = Color::Kind;
        if (name == "red") return Color{Kind::Red};
        if (name == "black") return Color{Kind::Black};
        if (name == "light_bg" || name == "light_background" || name == "lbg") return Color{Kind::LightBG};
        if (name == "player_1" || name == "player1" || name == "p1") return Color{Kind::Player1};
        if (name == "player_2" || name == "player2" || name == "p2") return Color{Kind::Player2};
        if (name == "default") return Color{Kind::Default};
        return std::nullopt;
    }

    // Whether a color shows the one a condition names.
    bool shows(ColorFacts const& color, Color const& value) {
        using Kind = Color::Kind;
        switch (value.kind) {
            case Kind::Channel: return color.channel == value.channel;
            case Kind::Red: return color.channel == unified::kRed || color.channel == unified::kRedBlending;
            case Kind::Black: return color.channel == unified::kBlack || color.channel == unified::kBlackBlending;
            case Kind::LightBG: return color.channel == unified::kLightBG;
            case Kind::Player1: return color.channel == unified::kPlayer1;
            case Kind::Player2: return color.channel == unified::kPlayer2;
            case Kind::Default: return color.isDefault;
        }
        return false;
    }

    struct LayerName {
        char const* name;
        int value;
    };
    // Vanilla's Edit Group popup's Z layers, back to front, with GD's ZLayer values.
    constexpr LayerName kZLayers[] = {
        {"b5", -5}, {"b4", -3}, {"b3", -1}, {"b2", 1}, {"b1", 3}, {"t1", 5}, {"t2", 7}, {"t3", 9}, {"t4", 11},
    };

    std::optional<int> zLayerNamed(std::string_view name) {
        for (auto const& layer : kZLayers) {
            if (name == layer.name) return layer.value;
        }
        return std::nullopt;
    }

    // A query's number in a property's unit (hundredths for X), as the panel rounds values.
    std::int64_t scaled(double number, int decimals) {
        double factor = std::pow(10.0, decimals);
        double value = std::clamp(number * factor, -1e15, 1e15);
        return std::llround(value);
    }

    // An object's numbers for a property, in the property's unit.
    struct Values {
        bool known = true;  // false: the object doesn't have the property
        int count = 0;
        std::array<std::int64_t, 10> items{};

        void set(std::int64_t value) {
            count = 1;
            items[0] = value;
        }
    };

    Values valuesOf(Property property, Object const& object) {
        Values values;
        auto color = [&](ColorFacts const& facts, int value) {
            if (facts.present) values.set(value);
            else values.known = false;
        };
        switch (property) {
            case Property::ID: values.set(object.id); break;
            case Property::X: values.set(scaled(object.x, 2)); break;
            case Property::Y: values.set(scaled(object.y, 2)); break;
            case Property::Rotation: values.set(scaled(object.rotation, 2)); break;
            case Property::ScaleX: values.set(scaled(object.scaleX, 3)); break;
            case Property::ScaleY: values.set(scaled(object.scaleY, 3)); break;
            case Property::Group:
                values.count = std::clamp(object.groupCount, 0, static_cast<int>(object.groups.size()));
                for (int i = 0; i < values.count; ++i) values.items[i] = object.groups[i];
                break;
            case Property::BaseHue: color(object.base, object.base.hue); break;
            case Property::BaseSaturation: color(object.base, object.base.saturation); break;
            case Property::BaseBrightness: color(object.base, object.base.brightness); break;
            case Property::DetailHue: color(object.detail, object.detail.hue); break;
            case Property::DetailSaturation: color(object.detail, object.detail.saturation); break;
            case Property::DetailBrightness: color(object.detail, object.detail.brightness); break;
            case Property::EditorLayer:
                // The second layer counts only when it is set, as vanilla reads it (LevelEditorLayer::validGroup).
                values.set(object.editorLayer);
                if (object.editorLayer2 != 0) values.items[values.count++] = object.editorLayer2;
                break;
            case Property::EditorLayer1: values.set(object.editorLayer); break;
            case Property::EditorLayer2: values.set(object.editorLayer2); break;
            case Property::ZLayer: values.set(object.zLayer); break;
            case Property::ZOrder: values.set(object.zOrder); break;
            case Property::Channel:
                if (object.channel) values.set(*object.channel);
                else values.known = false;
                break;
            case Property::EnterChannel: values.set(object.enterChannel); break;
            case Property::Material: values.set(object.material); break;
            case Property::ControlID:
                if (object.controlID) values.set(*object.controlID);
                else values.known = false;
                break;
            case Property::AnyHue:
            case Property::AnySaturation:
            case Property::AnyBrightness: {
                // Each color the object has; with neither, it has no value.
                auto of = [property](ColorFacts const& facts) {
                    return property == Property::AnyHue ? facts.hue
                        : property == Property::AnySaturation ? facts.saturation : facts.brightness;
                };
                for (auto const* facts : {&object.base, &object.detail}) {
                    if (facts->present) values.items[values.count++] = of(*facts);
                }
                values.known = values.count > 0;
                break;
            }
            case Property::BaseColor:
            case Property::DetailColor:
            case Property::AnyColor:
                values.known = false;  // compared as colors, not numbers
                break;
        }
        return values;
    }

    bool passes(Test test, std::vector<std::int64_t> const& numbers, std::int64_t value) {
        switch (test) {
            case Test::Equal: return value == numbers[0];
            case Test::NotEqual: return value != numbers[0];
            case Test::Less: return value < numbers[0];
            case Test::LessEqual: return value <= numbers[0];
            case Test::Greater: return value > numbers[0];
            case Test::GreaterEqual: return value >= numbers[0];
            case Test::Between: return value >= numbers[0] && value <= numbers[1];
            case Test::In: return std::find(numbers.begin(), numbers.end(), value) != numbers.end();
        }
        return false;
    }

    Test testOf(Comparison comparison) {
        switch (comparison) {
            case Comparison::Equal: return Test::Equal;
            case Comparison::NotEqual: return Test::NotEqual;
            case Comparison::Less: return Test::Less;
            case Comparison::LessEqual: return Test::LessEqual;
            case Comparison::Greater: return Test::Greater;
            case Comparison::GreaterEqual: return Test::GreaterEqual;
        }
        return Test::Equal;
    }

    std::size_t editDistance(std::string_view a, std::string_view b) {
        std::vector<std::size_t> previous(b.size() + 1), current(b.size() + 1);
        for (std::size_t j = 0; j <= b.size(); ++j) previous[j] = j;
        for (std::size_t i = 1; i <= a.size(); ++i) {
            current[0] = i;
            for (std::size_t j = 1; j <= b.size(); ++j) {
                std::size_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
                current[j] = std::min({previous[j] + 1, current[j - 1] + 1, previous[j - 1] + cost});
            }
            std::swap(previous, current);
        }
        return previous[b.size()];
    }

    // The name a mistyped one most likely meant: the closest by edits, or else the shortest that
    // contains it.
    template <class Names>
    std::optional<std::string> closest(std::string_view name, Names const& candidates) {
        std::optional<std::string> best;
        std::size_t bestDistance = std::numeric_limits<std::size_t>::max();
        std::size_t limit = std::max<std::size_t>(1, name.size() / 3);
        for (std::string_view candidate : candidates) {
            std::size_t gap = candidate.size() > name.size() ? candidate.size() - name.size() : name.size() - candidate.size();
            if (gap > limit) continue;
            auto distance = editDistance(name, candidate);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = std::string(candidate);
            }
        }
        if (best && bestDistance <= limit) return best;
        best.reset();
        if (name.size() < 3) return best;
        for (std::string_view candidate : candidates) {
            if (candidate.find(name) == std::string_view::npos) continue;
            if (!best || candidate.size() < best->size()) best = std::string(candidate);
        }
        return best;
    }

    std::string didYouMean(std::optional<std::string> const& suggestion) {
        return suggestion ? std::format(" Did you mean {}?", *suggestion) : std::string();
    }

    std::string joinedFrom(Path const& path, std::size_t first, char separator) {
        std::string out;
        for (std::size_t i = first; i < path.size(); ++i) {
            if (!out.empty()) out += separator;
            out += path[i].lower;
        }
        return out;
    }

    Span spanFrom(Path const& path, std::size_t first) {
        if (first >= path.size()) return spanOf(path);
        auto start = path[first].span.start;
        return {start, path.back().span.end() - start};
    }
}

namespace carbon::query {
    // Looks a parsed query's names up: SELECT's entries in the catalog, then every condition's
    // aliases, properties, options and values. Stops at the first problem.
    class Compiler {
    public:
        explicit Compiler(Catalog const& catalog) : m_catalog(catalog) {}

        Compiled run(Statement const& statement) {
            Compiled compiled;
            if (this->entries(statement) && statement.where) {
                m_query.m_root = this->condition(*statement.where);
            }
            if (m_error) compiled.error = std::move(m_error);
            else compiled.query = std::move(m_query);
            return compiled;
        }

    private:
        struct Alias {
            int entry = -1;
            bool ambiguous = false;  // two entries go by this name without AS
            bool named = false;      // given with AS
        };

        // What a condition is about: the entry its alias names (-1 for none), and the rest of its
        // name, with underscores for dots.
        struct Subject {
            int entry = -1;
            std::size_t first = 0;  // the first part after the alias
            std::string name;
            Span span;
        };

        bool fail(std::string message, Span span) {
            if (!m_error) m_error = Error{std::move(message), span};
            return false;
        }

        int add(Node node) {
            m_query.m_nodes.push_back(std::move(node));
            return static_cast<int>(m_query.m_nodes.size()) - 1;
        }

        bool entries(Statement const& statement) {
            // Without SELECT, the query is about every object.
            if (!statement.hasSelect) {
                m_query.m_allEntries.push_back(0);
                return true;
            }
            for (auto const& source : statement.sources) {
                int entry = m_entryCount++;
                if (source.all) m_query.m_allEntries.push_back(entry);
                else if (!this->listEntry(source, entry)) return false;
                if (!this->nameEntry(source, entry)) return false;
            }
            return true;
        }

        static void addEntry(std::vector<int>& entries, int entry) {
            if (entries.empty() || entries.back() != entry) entries.push_back(entry);
        }

        bool listEntry(Source const& source, int entry) {
            auto const& tabToken = source.path.front();
            auto tab = m_catalog.findTab(tabToken.lower);
            if (!tab) {
                if (tabToken.lower == "saved" || tabToken.lower == "custom") {
                    return this->fail("Saved objects are ordinary objects once placed, so there's no saved tab to select from.", tabToken.span);
                }
                // An object's name without its tab.
                auto tabs = m_catalog.tabsWithObject(tabToken.lower);
                if (!tabs.empty()) {
                    return this->fail(std::format("'{0}' is an object: write {1}.{2}.", tabToken.text, m_catalog.tabName(tabs.front()), tabToken.lower), tabToken.span);
                }
                return this->fail(std::format("'{}' isn't a tab.{}", tabToken.text, didYouMean(closest(tabToken.lower, m_catalog.tabNames()))), tabToken.span);
            }
            if (source.path.size() == 1) {
                for (int id : m_catalog.tabs()[*tab].objectIDs) addEntry(m_query.m_tabEntries[id], entry);
                return true;
            }

            auto const& objectToken = source.path[1];
            auto ids = m_catalog.findObjects(*tab, objectToken.lower);
            if (!ids) {
                auto const& title = m_catalog.tabs()[*tab].title;
                auto tabs = m_catalog.tabsWithObject(objectToken.lower);
                if (!tabs.empty()) {
                    return this->fail(std::format("'{}' isn't in {}: write {}.{}.", objectToken.text, title, m_catalog.tabName(tabs.front()), objectToken.lower), objectToken.span);
                }
                auto suggestion = closest(objectToken.lower, m_catalog.objectNames(*tab));
                return this->fail(std::format("'{}' isn't an object in {}.{}", objectToken.text, title, didYouMean(suggestion)), objectToken.span);
            }
            for (int id : *ids) addEntry(m_query.m_kindEntries[id], entry);
            return true;
        }

        bool nameEntry(Source const& source, int entry) {
            if (source.alias) {
                auto const& alias = *source.alias;
                if (isPropertyOrOption(alias.lower)) {
                    return this->fail(std::format("'{}' is a property or option, so it can't be an alias.", alias.text), alias.span);
                }
                auto [it, added] = m_aliases.try_emplace(alias.lower, Alias{entry, false, true});
                if (!added) return this->fail(std::format("'{}' already names another entry.", alias.text), alias.span);
                return true;
            }
            if (source.all) return true;
            // Without AS, an entry goes by its last name: SELECT outlines WHERE outlines.group = 1.
            auto const& name = source.path.back().lower;
            if (isPropertyOrOption(name)) return true;
            auto [it, added] = m_aliases.try_emplace(name, Alias{entry, false, false});
            if (!added && !it->second.named) it->second.ambiguous = true;
            return true;
        }

        // The alias an entry goes by, or null (after failing) when there's none or two entries
        // share it.
        Alias const* alias(Token const& token) {
            auto it = m_aliases.find(token.lower);
            if (it == m_aliases.end()) {
                this->fail(std::format("'{}' isn't an alias from SELECT.", token.text), token.span);
                return nullptr;
            }
            if (it->second.ambiguous) {
                this->fail(std::format("'{}' names more than one SELECT entry: give them aliases with AS.", token.text), token.span);
                return nullptr;
            }
            return &it->second;
        }

        std::optional<Subject> subject(Path const& path) {
            Subject subject;
            if (path.size() >= 2 && m_aliases.contains(path.front().lower)) {
                auto alias = this->alias(path.front());
                if (!alias) return std::nullopt;
                subject.entry = alias->entry;
                subject.first = 1;
            }
            subject.name = joinedFrom(path, subject.first, '_');
            subject.span = spanFrom(path, subject.first);
            return subject;
        }

        int condition(Condition const& condition) {
            using Kind = Condition::Kind;
            switch (condition.kind) {
                case Kind::And:
                case Kind::Or:
                case Kind::Not: {
                    Node node;
                    node.kind = condition.kind == Kind::And ? Node::Kind::And
                        : condition.kind == Kind::Or ? Node::Kind::Or : Node::Kind::Not;
                    for (auto const& child : condition.children) {
                        int index = this->condition(*child);
                        if (index < 0) return -1;
                        node.children.push_back(index);
                    }
                    return this->add(std::move(node));
                }
                case Kind::Compare:
                case Kind::Between:
                case Kind::In:
                    return this->comparison(condition);
                case Kind::Option:
                    return this->option(condition);
            }
            return -1;
        }

        int comparison(Condition const& condition) {
            auto subject = this->subject(condition.subject);
            if (!subject) return -1;
            auto const& spellings = propertySpellings();
            auto found = spellings.find(subject->name);
            if (found == spellings.end()) {
                this->unknownName(condition.subject, *subject, false);
                return -1;
            }
            auto const& spec = specOf(found->second);

            Node node;
            node.kind = Node::Kind::Test;
            node.entry = subject->entry;
            node.property = spec.property;
            node.negated = condition.negated;
            if (condition.kind == Condition::Kind::Compare) node.test = testOf(condition.comparison);
            else if (condition.kind == Condition::Kind::Between) node.test = Test::Between;
            else node.test = Test::In;
            if (!this->values(condition, spec, node)) return -1;
            m_query.m_needs |= spec.need;
            return this->add(std::move(node));
        }

        bool values(Condition const& condition, PropertySpec const& spec, Node& node) {
            switch (spec.type) {
                case ValueType::Number:
                case ValueType::List:
                    for (auto const& value : condition.values) {
                        if (!value.isNumber) {
                            return this->fail(std::format("{} takes numbers, not '{}'.", spec.name, value.name), value.span);
                        }
                        if (spec.decimals == 0 && !value.whole) {
                            return this->fail(std::format("{} takes whole numbers.", spec.name), value.span);
                        }
                        node.numbers.push_back(scaled(value.number, spec.decimals));
                    }
                    break;
                case ValueType::Layer:
                    for (auto const& value : condition.values) {
                        auto layer = value.isNumber ? std::nullopt : zLayerNamed(value.name);
                        if (!layer) {
                            return this->fail(std::format("{} takes a Z layer: b5 to b1, or t1 to t4.", spec.name), value.span);
                        }
                        node.numbers.push_back(*layer);
                    }
                    break;
                case ValueType::Color:
                    if (node.test != Test::Equal && node.test != Test::NotEqual && node.test != Test::In) {
                        return this->fail(std::format("{} can only be compared with =, != or IN.", spec.name), condition.span);
                    }
                    for (auto const& value : condition.values) {
                        std::optional<Color> color;
                        if (!value.isNumber) color = colorNamed(value.name);
                        else if (value.whole && value.number >= 1 && value.number <= kMaxChannel) {
                            color = Color{Color::Kind::Channel, static_cast<int>(value.number)};
                        }
                        if (!color) {
                            return this->fail(std::format(
                                "{} takes red, black, light_bg, player_1, player_2, default, or a channel from 1 to {}.",
                                spec.name, kMaxChannel
                            ), value.span);
                        }
                        node.colors.push_back(*color);
                    }
                    break;
            }
            if (node.test == Test::Between && node.numbers.size() == 2 && node.numbers[0] > node.numbers[1]) {
                std::swap(node.numbers[0], node.numbers[1]);
            }
            return true;
        }

        int option(Condition const& condition) {
            // `t IS hide` is t.hide, and `base_color IS blending` base_color.blending.
            auto resolved = this->subject(condition.subject);
            if (!resolved) return -1;
            auto subject = std::move(*resolved);

            auto const& spellings = optionSpellings();
            auto found = spellings.find(subject.name);
            if (found == spellings.end()) {
                if (condition.beforeIs > 0) this->unknownBeforeIs(condition, subject);
                else this->unknownName(condition.subject, subject, true);
                return -1;
            }
            auto const& spec = kOptions[found->second];

            Node node;
            node.kind = Node::Kind::Option;
            node.entry = subject.entry;
            node.option = spec.option;
            node.flag = spec.flag;
            node.negated = condition.negated;
            m_query.m_needs |= spec.option == Option::Flag ? NeedFlags : NeedColors;
            return this->add(std::move(node));
        }

        // Says what's wrong with `X IS option` when the two don't make an option: an alias, a
        // color (for blending) or both may come before IS.
        void unknownBeforeIs(Condition const& condition, Subject const& subject) {
            auto const& path = condition.subject;
            auto before = std::min(condition.beforeIs, path.size());
            auto option = joinedFrom(path, before, '_');
            auto optionText = joinedFrom(path, before, '.');
            auto optionSpan = spanFrom(path, before);
            std::string prefix, prefixText;
            for (auto i = subject.first; i < before; ++i) {
                prefix += (prefix.empty() ? "" : "_") + path[i].lower;
                prefixText += (prefixText.empty() ? "" : ".") + path[i].text;
            }
            if (prefix.empty()) {
                // An alias, then a name that isn't an option.
                Path rest(path.begin() + static_cast<std::ptrdiff_t>(before), path.end());
                this->unknownName(rest, Subject{subject.entry, 0, option, optionSpan}, true);
                return;
            }
            if (isColorName(prefix)) {
                this->fail(std::format("After {0} IS goes blending: write {0} IS blending.", prefixText), optionSpan);
                return;
            }
            if (subject.entry >= 0) {
                // Most likely `o.group IS no_audio_scale` for `o IS no_audio_scale`.
                auto start = path[subject.first].span.start;
                this->fail(
                    std::format("Only an alias or a color goes before IS: write {0} IS {1}, or IS {1} for every entry.", path.front().text, optionText),
                    {start, path[before - 1].span.end() - start}
                );
                return;
            }
            this->fail(std::format("'{}' isn't an alias from SELECT or a color.", path.front().text), path.front().span);
        }

        // Says what's wrong with a name that is neither the property nor the option wanted.
        void unknownName(Path const& path, Subject const& subject, bool wantOption) {
            auto const& name = subject.name;
            if (wantOption) {
                if (auto it = propertySpellings().find(name); it != propertySpellings().end()) {
                    auto canonical = specOf(it->second).name;
                    this->fail(std::format("{0} is a property: compare it, like {0} = 1.", canonical), subject.span);
                    return;
                }
            }
            else if (auto it = optionSpellings().find(name); it != optionSpellings().end()) {
                auto canonical = kOptions[it->second].name;
                this->fail(std::format("{0} is an option: test it with IS {0}.", canonical), subject.span);
                return;
            }
            // An alias alone.
            if (path.size() == 1 && m_aliases.contains(name)) {
                this->fail(std::format("'{0}' is an alias: follow it with a property or option, like {0}.group = 1 or {0} IS hide.", path.front().text), path.front().span);
                return;
            }

            std::vector<std::string_view> spellings;
            if (wantOption) {
                for (auto const& [spelling, index] : optionSpellings()) spellings.push_back(spelling);
            }
            else {
                for (auto const& [spelling, property] : propertySpellings()) spellings.push_back(spelling);
            }
            auto best = closest(name, spellings);

            // A first part that isn't an alias, when the rest makes sense alone: a mistyped alias
            // (q.group), unless the whole reads as a mistyped name of its own (base_colr.hue).
            if (subject.entry < 0 && path.size() >= 2) {
                auto rest = joinedFrom(path, 1, '_');
                if (isPropertyOrOption(rest) && (!best || *best == rest || editDistance(name, *best) > 2)) {
                    this->fail(std::format("'{}' isn't an alias from SELECT.", path.front().text), path.front().span);
                    return;
                }
            }

            std::optional<std::string> suggestion;
            if (best) {
                suggestion = wantOption ? std::string(kOptions[optionSpellings().at(*best)].name)
                                        : std::string(specOf(propertySpellings().at(*best)).name);
            }
            auto written = joinedFrom(path, subject.first, '.');
            this->fail(std::format("'{}' isn't {}.{}", written, wantOption ? "an option" : "a property", didYouMean(suggestion)), subject.span);
        }

        Catalog const& m_catalog;
        Query m_query;
        std::optional<Error> m_error;
        std::unordered_map<std::string, Alias> m_aliases;
        int m_entryCount = 0;
    };
}

std::string carbon::query::snakeCase(std::string_view name) {
    std::string out;
    bool gap = false;
    for (char c : name) {
        bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!letter) {
            gap = !out.empty();
            continue;
        }
        if (gap) {
            out += '_';
            gap = false;
        }
        out += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return out;
}

carbon::query::Catalog::Catalog(std::vector<Tab> tabs, std::function<std::string(int)> const& nameOf)
    : m_tabs(std::move(tabs)) {
    std::unordered_map<int, std::string> names;
    m_objectsByName.resize(m_tabs.size());
    m_objectNameLists.resize(m_tabs.size());
    for (std::size_t i = 0; i < m_tabs.size(); ++i) {
        auto const& tab = m_tabs[i];
        auto title = snakeCase(tab.title);
        auto key = snakeCase(tab.key);
        m_queryNames.push_back(title.empty() ? key : title);
        // Its title and key, singular and plural: outlines, outline; pixel_art, pixel.
        auto addName = [&](std::string name) {
            if (name.empty()) return;
            if (m_tabByName.try_emplace(name, i).second) m_tabNameList.push_back(std::move(name));
        };
        addName(title);
        addName(key);
        addName(key + "s");
        if (title.size() > 1 && title.back() == 's') addName(title.substr(0, title.size() - 1));

        for (int id : tab.objectIDs) {
            auto it = names.find(id);
            if (it == names.end()) it = names.emplace(id, snakeCase(nameOf(id))).first;
            if (it->second.empty()) continue;
            auto& ids = m_objectsByName[i][it->second];
            if (ids.empty()) m_objectNameLists[i].push_back(it->second);
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        }
    }
}

std::optional<std::size_t> carbon::query::Catalog::findTab(std::string_view name) const {
    auto it = m_tabByName.find(std::string(name));
    if (it == m_tabByName.end()) return std::nullopt;
    return it->second;
}

std::vector<int> const* carbon::query::Catalog::findObjects(std::size_t tab, std::string_view name) const {
    if (tab >= m_objectsByName.size()) return nullptr;
    auto it = m_objectsByName[tab].find(std::string(name));
    return it == m_objectsByName[tab].end() ? nullptr : &it->second;
}

std::vector<std::size_t> carbon::query::Catalog::tabsWithObject(std::string_view name) const {
    std::vector<std::size_t> tabs;
    std::string key(name);
    for (std::size_t i = 0; i < m_objectsByName.size(); ++i) {
        if (m_objectsByName[i].contains(key)) tabs.push_back(i);
    }
    return tabs;
}

bool carbon::query::Query::lists(int objectID) const {
    return !m_allEntries.empty() || m_kindEntries.contains(objectID) || m_tabEntries.contains(objectID);
}

bool carbon::query::Query::matches(Object const& object) const {
    // The most specific entries that list the object decide: its kind's, then its tab's, then *.
    std::vector<int> const* entries = nullptr;
    if (auto it = m_kindEntries.find(object.id); it != m_kindEntries.end()) entries = &it->second;
    else if (auto it = m_tabEntries.find(object.id); it != m_tabEntries.end()) entries = &it->second;
    else if (!m_allEntries.empty()) entries = &m_allEntries;
    else return false;

    if (m_root < 0) return true;
    for (int entry : *entries) {
        // Conditions all about other entries leave nothing to fail.
        auto truth = this->evaluate(m_root, object, entry);
        if (truth == Truth::True || truth == Truth::Skip) return true;
    }
    return false;
}

carbon::query::Query::Truth carbon::query::Query::evaluate(int index, Object const& object, int entry) const {
    auto const& node = m_nodes[index];
    if (node.entry >= 0 && node.entry != entry) return Truth::Skip;
    switch (node.kind) {
        case Node::Kind::And: {
            auto result = Truth::Skip;
            for (int child : node.children) {
                auto truth = this->evaluate(child, object, entry);
                if (truth == Truth::False) return Truth::False;
                if (truth == Truth::Unknown) result = Truth::Unknown;
                else if (truth == Truth::True && result == Truth::Skip) result = Truth::True;
            }
            return result;
        }
        case Node::Kind::Or: {
            auto result = Truth::Skip;
            for (int child : node.children) {
                auto truth = this->evaluate(child, object, entry);
                if (truth == Truth::True) return Truth::True;
                if (truth == Truth::Unknown) result = Truth::Unknown;
                else if (truth == Truth::False && result == Truth::Skip) result = Truth::False;
            }
            return result;
        }
        case Node::Kind::Not: {
            auto truth = this->evaluate(node.children.front(), object, entry);
            if (truth == Truth::True) return Truth::False;
            if (truth == Truth::False) return Truth::True;
            return truth;
        }
        case Node::Kind::Test:
        case Node::Kind::Option:
            return this->test(node, object);
    }
    return Truth::Unknown;
}

carbon::query::Query::Truth carbon::query::Query::test(Node const& node, Object const& object) const {
    auto truth = [](bool holds) { return holds ? Truth::True : Truth::False; };

    if (node.kind == Node::Kind::Option) {
        bool on = false;
        switch (node.option) {
            case Option::Flag:
                on = object.flags[static_cast<std::size_t>(node.flag)];
                break;
            case Option::BaseBlending:
                if (!object.base.present) return Truth::Unknown;
                on = object.base.blending;
                break;
            case Option::DetailBlending:
                if (!object.detail.present) return Truth::Unknown;
                on = object.detail.blending;
                break;
            case Option::AnyBlending:
                // Either of the colors it has blends.
                if (!object.base.present && !object.detail.present) return Truth::Unknown;
                on = (object.base.present && object.base.blending) || (object.detail.present && object.detail.blending);
                break;
        }
        return truth(node.negated ? !on : on);
    }

    // = and IN hold when the object shows one of the colors named; != and NOT IN when it shows
    // none. Without a color named, either of the object's colors counts.
    if (node.property == Property::BaseColor || node.property == Property::DetailColor || node.property == Property::AnyColor) {
        std::vector<ColorFacts const*> colors;
        if (node.property != Property::DetailColor && object.base.present) colors.push_back(&object.base);
        if (node.property != Property::BaseColor && object.detail.present) colors.push_back(&object.detail);
        if (colors.empty()) return Truth::Unknown;
        bool any = std::any_of(colors.begin(), colors.end(), [&node](ColorFacts const* color) {
            return std::any_of(node.colors.begin(), node.colors.end(), [color](Color const& value) {
                return shows(*color, value);
            });
        });
        bool none = node.test == Test::NotEqual || node.negated;
        return truth(none ? !any : any);
    }

    auto values = valuesOf(node.property, object);
    if (!values.known) return Truth::Unknown;
    if (!isList(node.property)) {
        bool holds = passes(node.test, node.numbers, values.items[0]);
        return truth(node.negated ? !holds : holds);
    }
    // A list holds when one of its numbers does; != and the NOT forms when none does, so
    // group != 5 is "not in group 5".
    bool none = node.test == Test::NotEqual || node.negated;
    auto each = node.test == Test::NotEqual ? Test::Equal : node.test;
    bool any = false;
    for (int i = 0; i < values.count && !any; ++i) any = passes(each, node.numbers, values.items[i]);
    return truth(none ? !any : any);
}

carbon::query::Compiled carbon::query::compile(std::string_view text, Catalog const& catalog) {
    auto parsed = parse(text);
    if (parsed.error) {
        Compiled compiled;
        compiled.error = std::move(parsed.error);
        return compiled;
    }
    return Compiler(catalog).run(parsed.statement);
}

std::vector<std::string> const& carbon::query::propertyNames() {
    static auto const names = [] {
        std::vector<std::string> out;
        for (auto const& spec : kProperties) out.emplace_back(spec.name);
        return out;
    }();
    return names;
}

std::vector<std::string> const& carbon::query::optionNames() {
    static auto const names = [] {
        std::vector<std::string> out;
        for (auto const& spec : kOptions) out.emplace_back(spec.name);
        return out;
    }();
    return names;
}

bool carbon::query::isPropertyName(std::string_view name) {
    return propertySpellings().contains(std::string(name));
}

bool carbon::query::isOptionName(std::string_view name) {
    return optionSpellings().contains(std::string(name));
}

std::optional<carbon::query::ValueKind> carbon::query::valueKindOf(std::string_view propertyName) {
    auto it = propertySpellings().find(std::string(propertyName));
    if (it == propertySpellings().end()) return std::nullopt;
    switch (specOf(it->second).type) {
        case ValueType::Color: return ValueKind::Color;
        case ValueType::Layer: return ValueKind::ZLayer;
        default: return ValueKind::Number;
    }
}

std::vector<std::string> const& carbon::query::colorNames() {
    static std::vector<std::string> const names{"red", "black", "light_bg", "player_1", "player_2", "default"};
    return names;
}

std::vector<std::string> const& carbon::query::zLayerNames() {
    static auto const names = [] {
        std::vector<std::string> out;
        for (auto const& layer : kZLayers) out.emplace_back(layer.name);
        return out;
    }();
    return names;
}
