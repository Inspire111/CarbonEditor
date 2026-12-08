#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The Select tool's query language (PLAN.md, "Select tool and rail changes"): text in the style of
// SQL that names sets of objects and the conditions they must meet. This part reads the text into
// its parts; query/Query.hpp looks the names up and runs it. Nothing here knows about GD, so it can
// be built and tested on its own.
namespace carbon::query {
    // A stretch of the query's text: a byte offset and a length.
    struct Span {
        std::size_t start = 0;
        std::size_t length = 0;
        std::size_t end() const { return start + length; }
    };

    // Why a query can't run, and the text it is about.
    struct Error {
        std::string message;
        Span span;
    };

    enum class TokenKind { Name, Number, String, Symbol, End };

    struct Token {
        TokenKind kind = TokenKind::End;
        std::string text;   // a name, number or symbol as written, or a string's contents
        std::string lower;  // the text in lower case, for keywords and lookups
        double number = 0.0;
        bool whole = true;  // a number written without a decimal point
        Span span;

        bool isSymbol(std::string_view symbol) const { return kind == TokenKind::Symbol && text == symbol; }
        // Keywords are names, in any case.
        bool isKeyword(std::string_view keyword) const { return kind == TokenKind::Name && lower == keyword; }
    };

    // The text as tokens, ending with an End token. Spaces, line breaks and comments (from -- to
    // the end of the line) are left out.
    struct Tokens {
        std::vector<Token> tokens;
        std::optional<Error> error;
    };
    Tokens tokenize(std::string_view text);

    // SELECT, AS, WHERE, AND, OR, NOT, IS, BETWEEN and IN, given in lower case.
    bool isKeyword(std::string_view lower);

    // A dotted name, such as `t.group` or `base_color.hue`: its parts, each a Name token.
    using Path = std::vector<Token>;
    Span spanOf(Path const& path);
    // The parts joined with dots, in lower case.
    std::string joined(Path const& path);

    // One entry of SELECT: `*`, a tab, or tab.object, with an alias after AS.
    struct Source {
        bool all = false;
        Path path;  // tab.* is written as the tab alone
        std::optional<Token> alias;
        Span span;
    };

    // A value a condition compares with: a number, or a name or string (in lower case).
    struct Value {
        bool isNumber = false;
        double number = 0.0;
        bool whole = true;
        std::string name;
        Span span;
    };

    enum class Comparison { Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual };

    struct Condition {
        enum class Kind { And, Or, Not, Compare, Between, In, Option };
        Kind kind = Kind::Option;
        std::vector<std::unique_ptr<Condition>> children;  // And and Or: two or more; Not: one
        // The property compared, or the option tested, with an alias in front if any (t.group).
        // `t IS hide` and `base_color IS blending` are read as t.hide and base_color.blending.
        Path subject;
        std::size_t beforeIs = 0;  // how many of the subject's parts came before IS
        Span isSpan;               // the IS, for errors about what goes before it
        Comparison comparison = Comparison::Equal;
        bool negated = false;       // NOT BETWEEN, NOT IN, IS NOT
        std::vector<Value> values;  // Compare: one; Between: two; In: one or more
        Span span;
    };

    struct Statement {
        bool hasSelect = false;
        std::vector<Source> sources;
        std::unique_ptr<Condition> where;  // null without WHERE
    };

    struct Parsed {
        Statement statement;
        std::optional<Error> error;
    };
    // Reads a query. Names stay as written until compile() looks them up.
    Parsed parse(std::string_view text);
}
