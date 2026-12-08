// Tests for the Select tool's query engine (src/query), which has no GD code, so it runs outside
// the game. From the project folder, with LLVM's clang-cl on the PATH:
//
//   clang-cl /nologo /std:c++latest /EHsc /W4 /I src tests\query_test.cpp src\query\Syntax.cpp src\query\Query.cpp src\query\BasicQuery.cpp src\query\Assist.cpp /Fe:build\query_test.exe /Fo:build\
//   build\query_test.exe
//
// It prints every error message it checks, then how many checks passed (exit code 1 if any failed).
#include "query/Assist.hpp"
#include "query/BasicQuery.hpp"
#include "query/Query.hpp"

#include <algorithm>

#include <cstdio>
#include <string>
#include <unordered_map>

using namespace carbon;
using namespace carbon::query;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static Catalog makeCatalog() {
    std::unordered_map<int, std::string> names{
        {1, "Black Gradient Square"}, {2, "Grid Patterned Top Square"}, {3, "Grid Patterned Outer Corner Square"},
        {467, "Outline Square"}, {468, "Outline Top"}, {472, "Outline Inner Corner"},
        {289, "Outline Slope"}, {291, "Outline Wide Slope"},
        {901, "Move Trigger"}, {1006, "Pulse Trigger"},
        {665, "Non-Colorable Outline Slope"},
    };
    std::vector<Catalog::Tab> tabs{
        {"block", "Blocks", {1, 2, 3}},
        {"outline", "Outlines", {467, 468, 472}},
        {"slope", "Slopes", {289, 291, 665}},
        {"3d", "3D", {}},
        {"pixel", "Pixel Art", {}},
        {"trigger", "Triggers", {901, 1006}},
    };
    return Catalog(tabs, [names](int id) {
        auto it = names.find(id);
        return it == names.end() ? std::string() : it->second;
    });
}

static Catalog const catalog = makeCatalog();

static std::optional<Query> compiled(std::string const& text) {
    auto result = compile(text, catalog);
    if (result.error) {
        std::printf("  (compile error for: %s) -> %s\n", text.c_str(), result.error->message.c_str());
        return std::nullopt;
    }
    return result.query;
}

static std::string errorOf(std::string const& text) {
    auto result = compile(text, catalog);
    return result.error ? result.error->message : std::string("<no error>");
}

static Object object(int id) {
    Object o;
    o.id = id;
    o.base.present = true;
    o.base.channel = 1;
    o.base.isDefault = false;
    return o;
}

static void group(Object& o, std::initializer_list<int> groups) {
    o.groupCount = 0;
    for (int g : groups) o.groups[o.groupCount++] = g;
}

int main() {
    // --- Parse and compile errors ---
    std::printf("Errors:\n");
    auto e = [](std::string const& text) {
        auto message = errorOf(text);
        std::printf("  %-60s -> %s\n", text.c_str(), message.c_str());
        return message;
    };
    CHECK(e("") .find("empty") != std::string::npos);
    CHECK(e("SELECT outlines AS o slopes") .find("comma") != std::string::npos);
    CHECK(e("SELECT * WHERE (AND group = 1)").find("before the parenthesis") != std::string::npos);
    CHECK(e("SELECT outlines AS o WHERE o.group IS no_audio_scale").find("o IS no_audio_scale") != std::string::npos);
    CHECK(e("SELECT * WHERE (group = 1").find("never closed") != std::string::npos);
    CHECK(e("SELECT * WHERE group = 1)").find("closes nothing") != std::string::npos);
    CHECK(e("SELECT * WHERE group # 1").find("character") != std::string::npos);
    CHECK(e("SELECT * WHERE base_color = \"red").find("closing quote") != std::string::npos);
    CHECK(e("SELECT outlins").find("Did you mean outlines?") != std::string::npos);
    CHECK(e("SELECT saved").find("Saved objects") != std::string::npos);
    CHECK(e("SELECT outline_inner_corner").find("outlines.outline_inner_corner") != std::string::npos);
    CHECK(e("SELECT slopes.outline_inner_corner").find("isn't in Slopes") != std::string::npos);
    CHECK(e("SELECT outlines.outline_inner_cornr").find("Did you mean outline_inner_corner?") != std::string::npos);
    CHECK(e("SELECT outlines.outline_inner").find("Did you mean outline_inner_corner?") != std::string::npos);
    CHECK(e("SELECT * WHERE grup = 1").find("Did you mean group?") != std::string::npos);
    CHECK(e("SELECT * WHERE base_colr.hue = 1").find("Did you mean base_color.hue?") != std::string::npos);
    CHECK(e("SELECT * WHERE hide = 1").find("IS hide") != std::string::npos);
    CHECK(e("SELECT * WHERE IS group").find("property") != std::string::npos);
    CHECK(e("SELECT * WHERE IS extra_stiky").find("Did you mean extra_sticky?") != std::string::npos);
    CHECK(e("SELECT outlines AS o WHERE q.group = 1").find("'q' isn't an alias") != std::string::npos);
    CHECK(e("SELECT outlines AS o WHERE o").find("is an alias") != std::string::npos);
    CHECK(e("SELECT outlines AS group").find("can't be an alias") != std::string::npos);
    CHECK(e("SELECT outlines AS o, slopes AS o").find("already names") != std::string::npos);
    CHECK(e("SELECT outlines, outlines WHERE outlines.group = 1").find("more than one") != std::string::npos);
    CHECK(e("SELECT * WHERE base_color = purple").find("takes red") != std::string::npos);
    CHECK(e("SELECT * WHERE base_color < 3").find("can only be compared") != std::string::npos);
    CHECK(e("SELECT * WHERE z_layer = 3").find("Z layer") != std::string::npos);
    CHECK(e("SELECT * WHERE group = 1.5").find("whole numbers") != std::string::npos);
    CHECK(e("SELECT * WHERE group = red").find("takes numbers") != std::string::npos);
    CHECK(e("SELECT * WHERE group BETWEEN 1 20").find("AND between") != std::string::npos);
    CHECK(e("SELECT * WHERE group IN 1, 2").find("list after IN") != std::string::npos);
    CHECK(e("SELECT * WHERE group =").find("value after") != std::string::npos);
    CHECK(e("SELECT * WHERE").find("condition") != std::string::npos);
    CHECK(e("SELECT * group = 1").find("WHERE") != std::string::npos);
    CHECK(e("SELECT * WHERE group = 1 x = 2").find("AND or OR") != std::string::npos);
    CHECK(e("group = 1").find("SELECT or WHERE") != std::string::npos);
    CHECK(e("SELECT * WHERE a ! b").find("!=") != std::string::npos);
    CHECK(e("SELECT outlines.x.y").find("one dot") != std::string::npos);

    // --- What compiles ---
    std::printf("Compiles:\n");
    CHECK(compiled("select * where GROUP = 1 and Is Blending").has_value());
    CHECK(compiled("WHERE group = 1").has_value());
    CHECK(compiled("SELECT 3d, pixel_art, pixel, outline, outlines.*").has_value());
    CHECK(compiled("SELECT outlines.non_colorable_outline_slope").has_value() == false);  // it's in slopes
    CHECK(compiled("SELECT slopes.non_colorable_outline_slope").has_value());
    CHECK(compiled("SELECT * WHERE base_color_hue = 25 AND base_color.hue = 25 AND hue = 25 AND main.hue = 25").has_value());
    CHECK(compiled("SELECT * WHERE x = -15.5 AND rotation <= -90 AND scale_x >= 0.5;").has_value());
    CHECK(compiled("SELECT * WHERE NOT (group = 1 OR group = 2) AND group NOT IN (3, 4) AND group NOT BETWEEN 5 AND 6").has_value());
    CHECK(compiled("SELECT * -- every object\nWHERE IS NOT hide -- comment").has_value());

    // --- The request's example, with its slips fixed ---
    std::printf("Example:\n");
    auto example = compiled(
        "SELECT outlines.outline_inner_corner AS t,\n"
        "       slopes.outline_slope AS n,\n"
        "       outlines AS o\n"
        "WHERE base_color.hue = 25\n"
        "  AND base_color = \"red\"\n"
        "  AND IS blending\n"
        "  AND t.group = 123\n"
        "  AND (n.group = 123 OR n.group = 124)\n"
        "  AND o.group != 123\n"
        "  AND o IS no_audio_scale"
    );
    CHECK(example.has_value());
    if (example) {
        auto colored = [](int id) {
            auto o = object(id);
            o.base.hue = 25;
            o.base.blending = true;
            o.base.channel = 2;  // red with blending
            return o;
        };
        // t: inner corners in group 123.
        auto t = colored(472);
        group(t, {123});
        CHECK(example->lists(472));
        CHECK(example->matches(t));
        // An inner corner not in 123 is judged by t only (most specific), even with No Audio Scale.
        auto t2 = colored(472);
        group(t2, {5});
        t2.flags[static_cast<std::size_t>(ObjectFlag::NoAudioScale)] = true;
        CHECK(!example->matches(t2));
        // n: outline slopes in 123 or 124.
        auto n = colored(289);
        group(n, {124});
        CHECK(example->matches(n));
        group(n, {125});
        CHECK(!example->matches(n));
        // Other slopes aren't listed.
        CHECK(!example->lists(291));
        // o: the other outlines, not in 123, with No Audio Scale.
        auto o = colored(467);
        group(o, {7});
        o.flags[static_cast<std::size_t>(ObjectFlag::NoAudioScale)] = true;
        CHECK(example->matches(o));
        group(o, {123});
        CHECK(!example->matches(o));
        group(o, {});
        CHECK(example->matches(o));
        o.flags[static_cast<std::size_t>(ObjectFlag::NoAudioScale)] = false;
        CHECK(!example->matches(o));
        // The shared conditions apply to every entry.
        auto o2 = colored(467);
        o2.flags[static_cast<std::size_t>(ObjectFlag::NoAudioScale)] = true;
        o2.base.hue = 24;
        CHECK(!example->matches(o2));
        o2.base.hue = 25;
        o2.base.blending = false;
        CHECK(!example->matches(o2));
        o2.base.blending = true;
        o2.base.channel = 3;  // black
        CHECK(!example->matches(o2));
        // Blocks aren't listed at all.
        CHECK(!example->lists(1));
    }

    // --- Aliases inside OR ---
    std::printf("Aliases:\n");
    auto ors = compiled("SELECT outlines AS a, slopes AS b WHERE a.group = 1 OR b.group = 2");
    CHECK(ors.has_value());
    if (ors) {
        auto a = object(467);
        group(a, {1});
        CHECK(ors->matches(a));
        group(a, {2});
        CHECK(!ors->matches(a));
        auto b = object(289);
        group(b, {2});
        CHECK(ors->matches(b));
        group(b, {1});
        CHECK(!ors->matches(b));
    }
    // Without AS an entry goes by its name.
    auto implicitAlias = compiled("SELECT outlines, slopes WHERE outlines.group = 1 AND slopes.group = 2");
    CHECK(implicitAlias.has_value());
    if (implicitAlias) {
        auto a = object(467);
        group(a, {1});
        CHECK(implicitAlias->matches(a));
        auto b = object(291);
        group(b, {1});
        CHECK(!implicitAlias->matches(b));
    }
    // Conditions only about another entry leave an entry unconstrained.
    auto onlyOther = compiled("SELECT outlines AS a, slopes AS b WHERE a.group = 1");
    CHECK(onlyOther.has_value());
    if (onlyOther) {
        auto b = object(289);
        CHECK(onlyOther->matches(b));
        // NOT of a condition about another entry also drops out.
        auto notOther = compiled("SELECT outlines AS a, slopes AS b WHERE NOT a.group = 1");
        CHECK(notOther && notOther->matches(b));
    }

    // --- Groups ---
    std::printf("Groups:\n");
    {
        auto g = object(1);
        group(g, {10, 25});
        auto q = [&](std::string const& where) {
            auto query = compiled("SELECT * WHERE " + where);
            return query && query->matches(g);
        };
        CHECK(q("group = 10"));
        CHECK(q("group = 25"));
        CHECK(!q("group = 11"));
        CHECK(q("group != 11"));
        CHECK(!q("group != 10"));
        CHECK(q("groups BETWEEN 20 AND 30"));
        CHECK(q("group BETWEEN 30 AND 20"));
        CHECK(!q("group BETWEEN 11 AND 24"));
        CHECK(q("group NOT BETWEEN 11 AND 24"));
        CHECK(!q("group NOT BETWEEN 20 AND 30"));
        CHECK(q("group IN (1, 2, 25)"));
        CHECK(!q("group NOT IN (1, 2, 25)"));
        CHECK(q("group > 20"));
        CHECK(!q("group > 30"));
        CHECK(q("NOT group = 11"));
        auto none = object(1);
        auto query = compiled("SELECT * WHERE group != 5");
        CHECK(query && query->matches(none));
        query = compiled("SELECT * WHERE group = 5");
        CHECK(query && !query->matches(none));
    }

    // --- Missing values are unknown, so neither = nor != selects them ---
    std::printf("Unknown values:\n");
    {
        auto trigger = object(901);
        trigger.base.present = false;
        auto q = [&](std::string const& where) {
            auto query = compiled("SELECT * WHERE " + where);
            return query && query->matches(trigger);
        };
        CHECK(!q("detail_color.hue = 0"));
        CHECK(!q("detail_color.hue != 0"));
        CHECK(!q("NOT detail_color.hue = 0"));
        CHECK(!q("base_color = red"));
        CHECK(!q("base_color != red"));
        CHECK(!q("IS blending"));
        CHECK(!q("IS NOT blending"));
        CHECK(q("detail_color.hue = 0 OR id = 901"));
        CHECK(!q("detail_color.hue = 0 AND id = 901"));
        CHECK(!q("channel = 0"));
        trigger.channel = 3;
        CHECK(q("channel = 3"));
        CHECK(!q("control_id = 1"));
        CHECK(!q("hue = 0"));
        CHECK(!q("color = red"));
        CHECK(!q("color != red"));
    }

    // --- Either color, unless one is named ---
    std::printf("Either color:\n");
    {
        auto o = object(1);
        o.base.channel = 1;  // red, not blending, hue 0
        o.detail.present = true;
        o.detail.channel = 4;  // black with blending
        o.detail.isDefault = false;
        o.detail.blending = true;
        o.detail.hue = 30;
        auto q = [&](std::string const& where) {
            auto query = compiled("SELECT * WHERE " + where);
            return query && query->matches(o);
        };
        CHECK(q("blending"));
        CHECK(q("IS blending"));
        CHECK(!q("IS NOT blending"));
        CHECK(!q("base_color IS blending"));
        CHECK(q("base_color IS NOT blending"));
        CHECK(q("detail_color IS blending"));
        CHECK(q("detail IS blending"));
        CHECK(!q("base_color.blending"));
        CHECK(q("detail_color.blending"));
        CHECK(!q("base_blending"));
        CHECK(q("hue = 30"));
        CHECK(q("hue = 0"));
        CHECK(!q("hue = 15"));
        CHECK(!q("hue != 30"));
        CHECK(!q("base_color.hue = 30"));
        CHECK(q("color = red") && q("color = black"));
        CHECK(!q("color != black"));
        CHECK(!q("color = player_1"));
        CHECK(q("base_color = red") && !q("base_color = black"));
        o.detail.present = false;
        CHECK(!q("blending"));
        CHECK(q("NOT blending"));
        // An alias and a color before IS.
        auto aliased = compiled("SELECT * AS a WHERE a.base_color IS blending OR a IS hide");
        CHECK(aliased.has_value());
        CHECK(errorOf("SELECT * WHERE base_color IS hide").find("base_color IS blending") != std::string::npos);
        CHECK(errorOf("SELECT * WHERE q IS hide").find("alias from SELECT or a color") != std::string::npos);
        CHECK(errorOf("SELECT outlines AS o WHERE o IS hid").find("Did you mean hide?") != std::string::npos);
    }

    // --- Colors, layers, precision ---
    std::printf("Values:\n");
    {
        auto o = object(1);
        o.x = 15.004;
        o.y = 104.996;
        o.rotation = -89.995;
        o.scaleX = 1.2345;
        o.base.channel = 3;
        o.base.isDefault = false;
        o.detail.present = true;
        o.detail.channel = 1005;
        o.detail.isDefault = false;
        o.detail.saturation = 50;
        o.editorLayer = 4;
        o.editorLayer2 = 0;
        o.zLayer = 3;  // B1
        o.zOrder = -2;
        auto q = [&](std::string const& where) {
            auto query = compiled("SELECT * WHERE " + where);
            return query && query->matches(o);
        };
        CHECK(q("x = 15"));
        CHECK(q("y = 105"));
        CHECK(q("rotation = -90"));
        CHECK(q("scale_x = 1.235") || q("scale_x = 1.234"));
        CHECK(q("base_color = black"));
        CHECK(q("base_color = 3"));
        CHECK(q("base_color IN (red, black)"));
        CHECK(!q("base_color NOT IN (red, black)"));
        CHECK(q("base_color != red"));
        CHECK(!q("base_color = default"));
        CHECK(q("detail_color = player_1"));
        CHECK(q("detail_color = 'P1'"));
        CHECK(q("detail_color.saturation = 0.5"));
        CHECK(q("detail_color.sat < 0.51"));
        CHECK(q("editor_layer = 4"));
        CHECK(!q("editor_layer = 0"));  // layer 2 of 0 is none
        CHECK(q("editor_layer_2 = 0"));
        o.editorLayer2 = 7;
        CHECK(q("editor_layer = 7"));
        CHECK(q("editor_layer BETWEEN 6 AND 8"));
        CHECK(q("z_layer = b1"));
        CHECK(q("z_layer = B1"));
        CHECK(q("z_layer < t1"));
        CHECK(q("z_layer BETWEEN b3 AND b1"));
        CHECK(!q("z_layer IN (t1, t2)"));
        CHECK(q("z_order = -2"));
        CHECK(q("IS NOT hide AND NOT hide AND NOT IS hide"));
        o.flags[static_cast<std::size_t>(ObjectFlag::Hide)] = true;
        CHECK(q("hide"));
        CHECK(q("IS hide"));
        CHECK(!q("IS NOT hide"));
        CHECK(q("id = 1 AND object_id IN (1, 2)"));
    }

    // --- Specificity across * and tabs ---
    std::printf("Specificity:\n");
    {
        auto query = compiled("SELECT *, outlines AS o WHERE o.group = 1");
        CHECK(query.has_value());
        if (query) {
            auto outline = object(467);
            CHECK(!query->matches(outline));  // outlines follow o
            group(outline, {1});
            CHECK(query->matches(outline));
            auto block = object(1);
            CHECK(query->matches(block));  // * has no conditions of its own
            auto unknown = object(99999);  // in no tab
            CHECK(query->lists(99999));
            CHECK(query->matches(unknown));
        }
        auto tabOnly = compiled("SELECT outlines");
        CHECK(tabOnly && !tabOnly->lists(99999) && tabOnly->lists(468));
        CHECK(tabOnly && tabOnly->needs() == 0);
        auto needs = compiled("SELECT * WHERE x = 1 AND group = 1 AND IS hide AND hue = 0 AND z_order = 0 AND material = 0");
        CHECK(needs && needs->needs() == (NeedTransform | NeedGroups | NeedFlags | NeedColors | NeedLayers | NeedFlow));
    }

    // --- The Basic tab's code ---
    std::printf("Basic:\n");
    {
        BasicFilters filters;
        CHECK(filters.isEmpty());
        CHECK(toCode(filters) == "SELECT *");
        filters[Filter::Group].from = 10;
        filters[Filter::Group].to = 20;
        filters[Filter::X].from = 1550;
        filters[Filter::Rotation].to = -9000;
        filters[Filter::ScaleX].from = 2000;
        filters[Filter::ScaleX].to = 500;
        filters[Filter::BaseSaturation].from = 50;
        filters[Filter::DetailHue].from = -25;
        filters.blending = false;
        filters.zLayers = {5, -5};
        auto code = toCode(filters);
        std::printf("%s\n", code.c_str());
        CHECK(code ==
            "SELECT *\n"
            "WHERE group BETWEEN 10 AND 20\n"
            "  AND x = 15.5\n"
            "  AND rotation = -90\n"
            "  AND scale_x BETWEEN 0.5 AND 2\n"
            "  AND base_color.saturation = 0.5\n"
            "  AND detail_color.hue = -25\n"
            "  AND IS NOT blending\n"
            "  AND z_layer IN (b5, t1)");
        CHECK(compiled(code).has_value());
        CHECK(formatValue(-5, 2) == "-0.05");
        CHECK(formatValue(100, 2) == "1");
        CHECK(formatValue(1005, 3) == "1.005");
        CHECK(formatValue(0, 2) == "0");
        CHECK(formatValue(-180, 0) == "-180");
    }

    // --- The Code tab's help: colors, suggestions, positions ---
    std::printf("Highlight:\n");
    {
        std::string text = "SELECT outlines AS o -- note\nWHERE o.group = 12 AND IS hide AND base_color = 'red' AND hue > -5";
        auto spans = highlight(text);
        auto kindAt = [&](std::string const& piece) {
            auto at = text.find(piece);
            for (auto const& span : spans) {
                if (span.span.start == at) return span.kind;
            }
            return Highlight::Symbol;
        };
        CHECK(kindAt("SELECT") == Highlight::Keyword);
        CHECK(kindAt("outlines") == Highlight::Name);
        CHECK(kindAt("-- note") == Highlight::Comment);
        CHECK(kindAt("group") == Highlight::Property);
        CHECK(kindAt("12") == Highlight::Number);
        CHECK(kindAt("hide") == Highlight::Option);
        CHECK(kindAt("'red'") == Highlight::String);
        CHECK(kindAt("hue") == Highlight::Property);
        CHECK(kindAt("=") == Highlight::Symbol);
        // A string missing its quote stops at the end of its line, and odd characters don't stop it.
        auto open = highlight("WHERE x = 'abc\n# AND y");
        CHECK(open.size() == 7);
        CHECK(open[3].kind == Highlight::String && open[3].span.length == 4);
        CHECK(open[4].kind == Highlight::Symbol);
    }

    std::printf("Suggest:\n");
    {
        auto texts = [](std::string const& text, bool explicitly = false) {
            auto result = suggest(text, text.size(), catalog, explicitly);
            std::vector<std::string> out;
            for (auto const& item : result.items) out.push_back(item.text);
            std::string joined;
            for (auto const& t : out) joined += (joined.empty() ? "" : ", ") + t;
            std::printf("  %-50s -> %s\n", text.c_str(), joined.c_str());
            return out;
        };
        auto has = [](std::vector<std::string> const& items, std::string const& item) {
            return std::find(items.begin(), items.end(), item) != items.end();
        };
        CHECK(texts("SEL") == std::vector<std::string>{"SELECT"});
        CHECK(has(texts("SELECT out"), "outlines"));
        CHECK(texts("SELECT outlines.outline_in") == std::vector<std::string>{"outline_inner_corner"});
        CHECK(texts("SELECT outlines.").size() == 3);
        CHECK(has(texts("SELECT 3d, sl"), "slopes"));
        CHECK(texts("SELECT outlines AS ").empty());
        CHECK(has(texts("SELECT outlines w"), "WHERE"));
        CHECK(texts("SELECT outlines AS o WHERE o.gr").front() == "group");
        CHECK(has(texts("SELECT outlines AS o WHERE o.ext"), "extra_sticky"));
        CHECK(has(texts("SELECT * WHERE IS "), "hide"));
        CHECK(has(texts("SELECT * WHERE IS NOT pas"), "passable"));
        CHECK(texts("SELECT * WHERE base_color IS ") == std::vector<std::string>{"blending"});
        CHECK(texts("SELECT * WHERE detail_color IS NOT ") == std::vector<std::string>{"blending"});
        CHECK(texts("SELECT * WHERE base_color = r") == std::vector<std::string>{"red"});
        CHECK(has(texts("SELECT * WHERE detail_color IN (red, p"), "player_1"));
        CHECK(has(texts("SELECT * WHERE z_layer NOT IN (b1, t"), "t4"));
        CHECK(has(texts("SELECT * WHERE z_layer BETWEEN b"), "b5"));
        CHECK(has(texts("SELECT * WHERE z_layer BETWEEN b5 AND t"), "t1"));
        CHECK(texts("SELECT * WHERE group = 1").empty());
        CHECK(has(texts("SELECT * WHERE group = 1 a"), "AND"));
        CHECK(has(texts("SELECT * WHERE group b"), "BETWEEN"));
        CHECK(has(texts("SELECT * WHERE base_color.h"), "hue"));
        CHECK(has(texts("SELECT * WHERE detail.b"), "blending"));
        auto starts = texts("SELECT * WHERE gro");
        CHECK(!starts.empty() && starts.front() == "group");
        CHECK(texts("SELECT * WHERE ").empty());
        auto all = texts("SELECT outlines AS o, slopes WHERE ", true);
        CHECK(has(all, "o") && has(all, "slopes"));
        CHECK(texts("SELECT * -- gro").empty());
        CHECK(texts("SELECT * WHERE x = 'gro").empty());
        CHECK(texts("SELECT * WHERE group = 12").empty());
        // The word being typed is what accepting replaces.
        auto middle = suggest("SELECT * WHERE IS hid AND x = 1", 21, catalog, false);
        CHECK(middle.start == 18 && !middle.items.empty() && middle.items.front().text == "hide");
    }

    std::printf("Positions:\n");
    {
        auto at = positionOf("SELECT *\nWHERE grup = 1", 15);
        CHECK(at.line == 2 && at.column == 7);
        CHECK(positionOf("abc", 0).line == 1 && positionOf("abc", 0).column == 1);
        CHECK(positionOf("a\xC3\xA9z", 3).column == 3);  // a, é, then z
    }

    std::printf("\n%d of %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
