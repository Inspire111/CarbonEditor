#include "query/Assist.hpp"

#include <algorithm>
#include <optional>

namespace {
    using namespace carbon::query;

    bool isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    bool isWordChar(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || isDigit(c) || c == '_';
    }

    std::string lowered(std::string_view text) {
        std::string out(text);
        for (auto& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    }

    std::string uppered(std::string_view text) {
        std::string out(text);
        for (auto& c : out) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        }
        return out;
    }

    std::size_t utf8Length(unsigned char lead) {
        if (lead < 0x80) return 1;
        if ((lead >> 5) == 0x6) return 2;
        if ((lead >> 4) == 0xE) return 3;
        if ((lead >> 3) == 0x1E) return 4;
        return 1;
    }

    // A piece of the text as highlight() and suggest() read it: tokenize's tokens, except that a
    // string without its closing quote runs to the end of its line, any other character is a
    // symbol, and comments are kept.
    struct Piece {
        Highlight kind = Highlight::Symbol;
        Span span;
        std::string lower;  // names and keywords in lower case; symbols as written
        bool closed = true; // a string with its closing quote
    };

    std::vector<Piece> piecesOf(std::string_view text) {
        std::vector<Piece> out;
        std::size_t i = 0;
        while (i < text.size()) {
            char c = text[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++i;
                continue;
            }
            Piece piece;
            piece.span.start = i;
            std::size_t end = i;
            if (c == '-' && i + 1 < text.size() && text[i + 1] == '-') {
                end = std::min(text.find('\n', i), text.size());
                piece.kind = Highlight::Comment;
            }
            else if (isWordChar(c)) {
                bool digits = true;
                while (end < text.size() && isWordChar(text[end])) {
                    if (!isDigit(text[end])) digits = false;
                    ++end;
                }
                if (digits) {
                    if (end + 1 < text.size() && text[end] == '.' && isDigit(text[end + 1])) {
                        ++end;
                        while (end < text.size() && isDigit(text[end])) ++end;
                    }
                    piece.kind = Highlight::Number;
                }
                else {
                    piece.lower = lowered(text.substr(i, end - i));
                    if (isKeyword(piece.lower)) piece.kind = Highlight::Keyword;
                    else if (isPropertyName(piece.lower)) piece.kind = Highlight::Property;
                    else if (isOptionName(piece.lower)) piece.kind = Highlight::Option;
                    else piece.kind = Highlight::Name;
                }
            }
            else if (c == '\'' || c == '"') {
                end = i + 1;
                while (end < text.size() && text[end] != c && text[end] != '\n') ++end;
                piece.closed = end < text.size() && text[end] == c;
                if (piece.closed) ++end;
                piece.kind = Highlight::String;
            }
            else {
                auto two = text.substr(i, 2);
                bool pair = two == "<=" || two == ">=" || two == "!=" || two == "<>" || two == "==";
                end = i + (pair ? 2 : std::min(utf8Length(static_cast<unsigned char>(c)), text.size() - i));
                piece.kind = Highlight::Symbol;
                piece.lower = std::string(text.substr(i, end - i));
            }
            piece.span.length = end - i;
            i = end;
            out.push_back(std::move(piece));
        }
        return out;
    }

    bool isNameLike(Piece const* piece) {
        return piece && (piece->kind == Highlight::Name || piece->kind == Highlight::Property || piece->kind == Highlight::Option);
    }

    // A keyword or a symbol.
    bool is(Piece const* piece, std::string_view what) {
        return piece && (piece->kind == Highlight::Keyword || piece->kind == Highlight::Symbol) && piece->lower == what;
    }

    bool isComparison(Piece const* piece) {
        if (!piece || piece->kind != Highlight::Symbol) return false;
        auto const& s = piece->lower;
        return s == "=" || s == "==" || s == "!=" || s == "<>" || s == "<" || s == "<=" || s == ">" || s == ">=";
    }

    bool isColorPrefix(std::string_view name) {
        for (auto prefix : {"base_color", "base", "main_color", "main", "color", "detail_color", "detail"}) {
            if (name == prefix) return true;
        }
        return false;
    }

    // The names SELECT's entries go by: their AS names, and the last names of entries without one.
    std::vector<std::string> aliasesOf(std::vector<Piece> const& pieces) {
        std::vector<std::string> aliases;
        bool inSelect = false;
        std::string last;   // the entry's last name so far
        bool named = false; // the entry has an AS name
        auto endEntry = [&] {
            if (!named && !last.empty()) aliases.push_back(last);
            last.clear();
            named = false;
        };
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            auto const* piece = &pieces[i];
            if (piece->kind == Highlight::Comment) continue;
            if (is(piece, "select")) {
                inSelect = true;
                continue;
            }
            if (!inSelect) continue;
            if (is(piece, "where")) break;
            if (is(piece, ",")) {
                endEntry();
                continue;
            }
            if (is(piece, "as")) {
                std::size_t next = i + 1;
                while (next < pieces.size() && pieces[next].kind == Highlight::Comment) ++next;
                if (next < pieces.size() && isNameLike(&pieces[next])) {
                    aliases.push_back(pieces[next].lower);
                    named = true;
                    i = next;
                }
                continue;
            }
            if (isNameLike(piece)) last = piece->lower;
        }
        endEntry();
        return aliases;
    }

    // When the word is a value (after a comparison, BETWEEN or its AND, or in an IN list): what
    // the property before it compares with.
    std::optional<ValueKind> valueContext(std::vector<Piece const*> const& before) {
        auto count = static_cast<long long>(before.size());
        auto at = [&](long long k) -> Piece const* { return k >= 0 && k < count ? before[k] : nullptr; };
        // Past a NOT in front of BETWEEN or IN.
        auto skipNot = [&](long long k) { return is(at(k), "not") ? k - 1 : k; };
        long long last = count - 1;
        std::optional<long long> propertyEnd;
        if (isComparison(at(last))) {
            propertyEnd = last - 1;
        }
        else if (is(at(last), "between")) {
            propertyEnd = skipNot(last - 1);
        }
        else if (is(at(last), "and")) {
            // BETWEEN low AND: the low value may have a minus sign.
            long long low = last - 1;
            long long between = is(at(low - 1), "-") ? low - 2 : low - 1;
            if (is(at(between), "between")) propertyEnd = skipNot(between - 1);
        }
        else if (is(at(last), "(") && is(at(last - 1), "in")) {
            propertyEnd = skipNot(last - 2);
        }
        else if (is(at(last), ",")) {
            // Inside an IN list: back to its parenthesis.
            for (long long k = last - 1; k >= 0; --k) {
                if (is(at(k), ")")) break;
                if (is(at(k), "(")) {
                    if (is(at(k - 1), "in")) propertyEnd = skipNot(k - 2);
                    break;
                }
            }
        }
        if (!propertyEnd) return std::nullopt;

        // The property's name, dotted parts and all, maybe after an alias.
        std::vector<std::string> parts;
        long long k = *propertyEnd;
        while (isNameLike(at(k))) {
            parts.insert(parts.begin(), at(k)->lower);
            if (!is(at(k - 1), ".")) break;
            k -= 2;
        }
        if (parts.empty()) return std::nullopt;
        auto join = [&parts](std::size_t first) {
            std::string out;
            for (std::size_t i = first; i < parts.size(); ++i) out += (out.empty() ? "" : "_") + parts[i];
            return out;
        };
        if (auto kind = valueKindOf(join(0))) return kind;
        if (parts.size() >= 2) {
            if (auto kind = valueKindOf(join(1))) return kind;
        }
        // An unknown property: no suggestions, and no keywords where a value belongs.
        return ValueKind::Number;
    }
}

std::vector<carbon::query::HighlightSpan> carbon::query::highlight(std::string_view text) {
    std::vector<HighlightSpan> spans;
    for (auto const& piece : piecesOf(text)) spans.push_back({piece.span, piece.kind});
    return spans;
}

carbon::query::Suggestions carbon::query::suggest(std::string_view text, std::size_t caret, Catalog const& catalog, bool explicitly, std::size_t limit) {
    Suggestions result;
    caret = std::min(caret, text.size());
    auto pieces = piecesOf(text);

    // Nothing is suggested in a comment or a string.
    for (auto const& piece : pieces) {
        if (piece.kind == Highlight::Comment && caret > piece.span.start && caret <= piece.span.end()) return result;
        if (piece.kind == Highlight::String && caret > piece.span.start && (caret < piece.span.end() || !piece.closed)) return result;
    }

    // The word being typed ends at the caret.
    std::size_t start = caret;
    while (start > 0 && isWordChar(text[start - 1])) --start;
    auto word = lowered(text.substr(start, caret - start));
    if (!word.empty() && std::all_of(word.begin(), word.end(), isDigit)) return result;
    result.start = start;

    // What comes before it, comments left out, and which clause it's in.
    std::vector<Piece const*> before;
    for (auto const& piece : pieces) {
        if (piece.span.end() > start) break;
        if (piece.kind != Highlight::Comment) before.push_back(&piece);
    }
    auto back = [&before](std::size_t n) -> Piece const* {
        return n < before.size() ? before[before.size() - 1 - n] : nullptr;
    };
    enum class Clause { Start, Select, Where };
    auto clause = Clause::Start;
    for (auto piece : before) {
        if (is(piece, "select")) clause = Clause::Select;
        else if (is(piece, "where")) clause = Clause::Where;
    }

    struct Candidate {
        std::string text;
        char const* kind;
    };
    std::vector<Candidate> candidates;
    auto add = [&candidates](std::string text, char const* kind) { candidates.push_back({std::move(text), kind}); };
    auto addAll = [&add](std::vector<std::string> const& names, char const* kind) {
        for (auto const& name : names) add(name, kind);
    };
    auto keywords = [&add](std::initializer_list<char const*> words) {
        for (auto keyword : words) add(uppered(keyword), "keyword");
    };

    auto prev = back(0);
    auto prev2 = back(1);
    bool afterDot = is(prev, ".") && isNameLike(prev2);
    bool show = explicitly || !word.empty() || afterDot;

    if (clause == Clause::Start) {
        keywords({"select", "where"});
    }
    else if (clause == Clause::Select) {
        if (afterDot) {
            if (auto tab = catalog.findTab(prev2->lower)) addAll(catalog.objectNames(*tab), "object");
        }
        else if (is(prev, "select") || is(prev, ",")) {
            for (std::size_t i = 0; i < catalog.tabs().size(); ++i) add(catalog.tabName(i), "tab");
            if (word.empty()) add("*", "everything");
        }
        else if (!is(prev, "as")) {
            // After an entry; after AS comes a name of the player's own.
            keywords({"as", "where"});
        }
    }
    else if (afterDot) {
        auto aliases = aliasesOf(pieces);
        if (std::find(aliases.begin(), aliases.end(), prev2->lower) != aliases.end()) {
            addAll(propertyNames(), "property");
            addAll(optionNames(), "option");
        }
        else if (isColorPrefix(prev2->lower)) {
            for (auto name : {"hue", "saturation", "brightness"}) add(name, "property");
            add("blending", "option");
        }
    }
    else if (is(prev, "is") || (is(prev, "not") && is(prev2, "is"))) {
        // After a color (base_color IS), only its blending.
        auto named = is(prev, "is") ? prev2 : back(2);
        if (isNameLike(named) && isColorPrefix(named->lower)) add("blending", "option");
        else addAll(optionNames(), "option");
        show = true;
    }
    else if (auto kind = valueContext(before)) {
        if (*kind == ValueKind::Color) addAll(colorNames(), "value");
        else if (*kind == ValueKind::ZLayer) addAll(zLayerNames(), "value");
    }
    else if (is(prev, "where") || is(prev, "and") || is(prev, "or") || is(prev, "not") || is(prev, "(")) {
        for (auto const& alias : aliasesOf(pieces)) add(alias, "alias");
        addAll(propertyNames(), "property");
        addAll(optionNames(), "option");
        keywords({"is", "not"});
    }
    else {
        keywords({"and", "or", "between", "in", "not", "is"});
    }
    if (!show) return result;

    // Those that start with the word, then (from two letters on) those that contain it; shorter
    // first. Before anything is typed, in their own order.
    struct Ranked {
        int rank;
        Candidate const* candidate;
    };
    std::vector<Ranked> ranked;
    std::vector<std::string> seen;
    for (auto const& candidate : candidates) {
        auto lower = lowered(candidate.text);
        if (std::find(seen.begin(), seen.end(), lower) != seen.end()) continue;
        int rank = 0;
        if (word.empty() || lower.starts_with(word)) rank = 0;
        else if (word.size() >= 2 && lower.find(word) != std::string::npos) rank = 1;
        else continue;
        seen.push_back(lower);
        ranked.push_back({rank, &candidate});
    }
    if (!word.empty()) {
        std::stable_sort(ranked.begin(), ranked.end(), [](Ranked const& a, Ranked const& b) {
            if (a.rank != b.rank) return a.rank < b.rank;
            return a.candidate->text.size() < b.candidate->text.size();
        });
    }
    // A word already written in full needs no list.
    if (ranked.size() == 1 && lowered(ranked.front().candidate->text) == word) return result;
    for (auto const& entry : ranked) {
        if (result.items.size() >= limit) break;
        result.items.push_back({entry.candidate->text, entry.candidate->kind});
    }
    return result;
}

carbon::query::Position carbon::query::positionOf(std::string_view text, std::size_t offset) {
    Position position;
    offset = std::min(offset, text.size());
    for (std::size_t i = 0; i < offset;) {
        if (text[i] == '\n') {
            ++position.line;
            position.column = 1;
            ++i;
            continue;
        }
        ++position.column;
        i += utf8Length(static_cast<unsigned char>(text[i]));
    }
    return position;
}
