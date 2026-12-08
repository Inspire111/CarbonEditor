#include "query/Syntax.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>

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

    // How many bytes the UTF-8 character starting with this byte takes, so an error underlines
    // all of it.
    std::size_t utf8Length(unsigned char lead) {
        if (lead < 0x80) return 1;
        if ((lead >> 5) == 0x6) return 2;
        if ((lead >> 4) == 0xE) return 3;
        if ((lead >> 3) == 0x1E) return 4;
        return 1;
    }

    constexpr std::array<std::string_view, 9> kKeywords{
        "select", "as", "where", "and", "or", "not", "is", "between", "in",
    };

    // Two-character symbols are matched before one-character ones.
    constexpr std::array<std::string_view, 5> kLongSymbols{"<=", ">=", "!=", "<>", "=="};
    constexpr std::string_view kShortSymbols = "=<>(),.*-;";

    // A token as an error message names it.
    std::string describe(Token const& token) {
        switch (token.kind) {
            case TokenKind::End: return "the end of the query";
            case TokenKind::String: return std::format("\"{}\"", token.text);
            case TokenKind::Name:
                if (isKeyword(token.lower)) return uppered(token.text);
                return std::format("'{}'", token.text);
            default: return std::format("'{}'", token.text);
        }
    }

    std::optional<Comparison> comparisonOf(Token const& token) {
        if (token.kind != TokenKind::Symbol) return std::nullopt;
        if (token.text == "=" || token.text == "==") return Comparison::Equal;
        if (token.text == "!=" || token.text == "<>") return Comparison::NotEqual;
        if (token.text == "<") return Comparison::Less;
        if (token.text == "<=") return Comparison::LessEqual;
        if (token.text == ">") return Comparison::Greater;
        if (token.text == ">=") return Comparison::GreaterEqual;
        return std::nullopt;
    }

    // Reads the tokens from the top down: SELECT's entries, then WHERE's conditions, with OR
    // binding looser than AND, and AND looser than NOT. The first problem found stops it.
    class Parser {
    public:
        explicit Parser(std::vector<Token> tokens) : m_tokens(std::move(tokens)) {}

        Parsed run() {
            Parsed result;
            result.statement = this->statement();
            result.error = std::move(m_error);
            return result;
        }

    private:
        Token const& peek(std::size_t ahead = 0) const {
            return m_tokens[std::min(m_index + ahead, m_tokens.size() - 1)];
        }

        Token const& take() {
            auto const& token = m_tokens[m_index];
            m_lastEnd = token.span.end();
            if (m_index + 1 < m_tokens.size()) ++m_index;
            return token;
        }

        bool failed() const {
            return m_error.has_value();
        }

        void fail(std::string message, Span span) {
            if (!m_error) m_error = Error{std::move(message), span};
        }

        // A name that isn't a keyword: a tab, an object, an alias, a property or an option.
        static bool isPlainName(Token const& token) {
            return token.kind == TokenKind::Name && !isKeyword(token.lower);
        }

        Statement statement() {
            Statement statement;
            auto const& first = this->peek();
            if (first.kind == TokenKind::End) {
                this->fail("The query is empty. Start it with SELECT or WHERE.", first.span);
                return statement;
            }
            if (first.isKeyword("select")) {
                this->take();
                statement.hasSelect = true;
                if (!this->sources(statement)) return statement;
            }
            if (this->peek().isKeyword("where")) {
                this->take();
                statement.where = this->anyOf();
                if (this->failed()) return statement;
            }
            else if (!statement.hasSelect) {
                this->fail("Start the query with SELECT or WHERE.", first.span);
                return statement;
            }
            if (this->peek().isSymbol(";")) this->take();

            auto const& rest = this->peek();
            if (rest.kind == TokenKind::End) return statement;
            if (rest.isSymbol(")")) this->fail("This ) closes nothing.", rest.span);
            else if (statement.where) this->fail(std::format("Expected AND or OR before {}.", describe(rest)), rest.span);
            else this->fail(std::format("Expected WHERE before {}.", describe(rest)), rest.span);
            return statement;
        }

        bool sources(Statement& statement) {
            while (true) {
                Source source;
                auto const& start = this->peek();
                source.span.start = start.span.start;
                if (start.isSymbol("*")) {
                    this->take();
                    source.all = true;
                }
                else if (isPlainName(start)) {
                    source.path.push_back(this->take());
                    if (this->peek().isSymbol(".")) {
                        this->take();
                        auto const& part = this->peek();
                        if (part.isSymbol("*")) {
                            this->take();  // tab.* is the whole tab
                        }
                        else if (isPlainName(part)) {
                            source.path.push_back(this->take());
                        }
                        else {
                            this->fail(std::format("Expected an object's name or * after '{}.'.", source.path.front().text), part.span);
                            return false;
                        }
                        if (this->peek().isSymbol(".")) {
                            this->fail("A SELECT entry is a tab or tab.object, with one dot at most.", this->peek().span);
                            return false;
                        }
                    }
                }
                else {
                    auto message = start.kind == TokenKind::End || start.isKeyword("where")
                        ? std::string("Expected a tab, tab.object or * here.")
                        : std::format("Expected a tab, tab.object or * instead of {}.", describe(start));
                    this->fail(std::move(message), start.span);
                    return false;
                }

                if (this->peek().isKeyword("as")) {
                    this->take();
                    auto const& alias = this->peek();
                    if (!isPlainName(alias)) {
                        this->fail("Expected a name for the entry after AS, like AS t.", alias.span);
                        return false;
                    }
                    source.alias = this->take();
                }
                source.span.length = m_lastEnd - source.span.start;
                statement.sources.push_back(std::move(source));

                if (this->peek().isSymbol(",")) {
                    this->take();
                    continue;
                }
                // A name right after an entry is most likely the next one, with its comma missing,
                // or a condition with its WHERE missing.
                if (isPlainName(this->peek())) {
                    auto const& after = this->peek(1);
                    bool condition = comparisonOf(after).has_value() || after.isKeyword("is")
                        || after.isKeyword("between") || after.isKeyword("in") || after.isKeyword("not");
                    auto message = condition
                        ? std::format("Expected WHERE before {}.", describe(this->peek()))
                        : std::format("Expected a comma or AS before {}.", describe(this->peek()));
                    this->fail(std::move(message), this->peek().span);
                    return false;
                }
                return true;
            }
        }

        // Conditions joined by OR.
        std::unique_ptr<Condition> anyOf() {
            auto first = this->allOf();
            if (!first || !this->peek().isKeyword("or")) return first;
            auto node = std::make_unique<Condition>();
            node->kind = Condition::Kind::Or;
            node->span.start = first->span.start;
            node->children.push_back(std::move(first));
            while (this->peek().isKeyword("or")) {
                this->take();
                auto next = this->allOf();
                if (!next) return nullptr;
                node->children.push_back(std::move(next));
            }
            node->span.length = m_lastEnd - node->span.start;
            return node;
        }

        // Conditions joined by AND.
        std::unique_ptr<Condition> allOf() {
            auto first = this->negation();
            if (!first || !this->peek().isKeyword("and")) return first;
            auto node = std::make_unique<Condition>();
            node->kind = Condition::Kind::And;
            node->span.start = first->span.start;
            node->children.push_back(std::move(first));
            while (this->peek().isKeyword("and")) {
                this->take();
                auto next = this->negation();
                if (!next) return nullptr;
                node->children.push_back(std::move(next));
            }
            node->span.length = m_lastEnd - node->span.start;
            return node;
        }

        std::unique_ptr<Condition> negation() {
            if (!this->peek().isKeyword("not")) return this->condition();
            auto start = this->take().span.start;
            auto child = this->negation();
            if (!child) return nullptr;
            auto node = std::make_unique<Condition>();
            node->kind = Condition::Kind::Not;
            node->span = {start, m_lastEnd - start};
            node->children.push_back(std::move(child));
            return node;
        }

        // One condition: a comparison, an IS test, a bare option, or conditions in parentheses.
        std::unique_ptr<Condition> condition() {
            auto const& token = this->peek();

            if (token.isSymbol("(")) {
                auto open = this->take().span;
                auto const& first = this->peek();
                if (first.isKeyword("and") || first.isKeyword("or")) {
                    auto word = uppered(first.text);
                    this->fail(std::format("{0} goes before the parenthesis, like {0} (n.group = 1 OR n.group = 2).", word), first.span);
                    return nullptr;
                }
                auto inner = this->anyOf();
                if (!inner) return nullptr;
                auto const& close = this->peek();
                if (!close.isSymbol(")")) {
                    if (close.kind == TokenKind::End) this->fail("This ( is never closed.", open);
                    else this->fail(std::format("Expected AND, OR or ) before {}.", describe(close)), close.span);
                    return nullptr;
                }
                this->take();
                return inner;
            }

            if (token.isKeyword("is")) {
                auto node = std::make_unique<Condition>();
                node->kind = Condition::Kind::Option;
                node->span.start = this->take().span.start;
                if (this->peek().isKeyword("not")) {
                    this->take();
                    node->negated = true;
                }
                if (!isPlainName(this->peek())) {
                    this->fail("Expected an option after IS, like IS hide.", this->peek().span);
                    return nullptr;
                }
                if (!this->path(node->subject)) return nullptr;
                node->span.length = m_lastEnd - node->span.start;
                return node;
            }

            if (isPlainName(token)) {
                auto node = std::make_unique<Condition>();
                node->span.start = token.span.start;
                if (!this->path(node->subject)) return nullptr;

                if (this->peek().isKeyword("is")) return this->aliasTest(std::move(node));

                if (this->peek().isKeyword("not") && (this->peek(1).isKeyword("between") || this->peek(1).isKeyword("in"))) {
                    this->take();
                    node->negated = true;
                }
                if (this->peek().isKeyword("between")) {
                    this->take();
                    node->kind = Condition::Kind::Between;
                    Value low, high;
                    if (!this->value(low, "BETWEEN")) return nullptr;
                    if (!this->peek().isKeyword("and")) {
                        this->fail("Expected AND between the two values, like BETWEEN 10 AND 20.", this->peek().span);
                        return nullptr;
                    }
                    this->take();
                    if (!this->value(high, "AND")) return nullptr;
                    node->values = {std::move(low), std::move(high)};
                }
                else if (this->peek().isKeyword("in")) {
                    this->take();
                    node->kind = Condition::Kind::In;
                    if (!this->peek().isSymbol("(")) {
                        this->fail("Expected a list after IN, like IN (1, 2, 3).", this->peek().span);
                        return nullptr;
                    }
                    this->take();
                    while (true) {
                        Value item;
                        if (!this->value(item, node->values.empty() ? "(" : ",")) return nullptr;
                        node->values.push_back(std::move(item));
                        if (this->peek().isSymbol(",")) {
                            this->take();
                            continue;
                        }
                        if (this->peek().isSymbol(")")) {
                            this->take();
                            break;
                        }
                        this->fail(std::format("Expected a comma or ) before {}.", describe(this->peek())), this->peek().span);
                        return nullptr;
                    }
                }
                else if (auto comparison = comparisonOf(this->peek())) {
                    auto symbol = this->take().text;
                    node->kind = Condition::Kind::Compare;
                    node->comparison = *comparison;
                    Value item;
                    if (!this->value(item, "'" + symbol + "'")) return nullptr;
                    node->values = {std::move(item)};
                }
                else {
                    // A name alone tests an option: hide, or t.hide.
                    node->kind = Condition::Kind::Option;
                }
                node->span.length = m_lastEnd - node->span.start;
                return node;
            }

            if (token.kind == TokenKind::End) {
                this->fail("Expected a condition here.", token.span);
            }
            else if (token.kind == TokenKind::Number || token.kind == TokenKind::String) {
                this->fail(std::format("Expected a property before {}, like x = 15.", describe(token)), token.span);
            }
            else if (token.kind == TokenKind::Name) {
                this->fail(std::format("Expected a condition before {}.", describe(token)), token.span);
            }
            else {
                this->fail(std::format("Expected a condition instead of {}.", describe(token)), token.span);
            }
            return nullptr;
        }

        // `alias IS option` or `color IS blending`, once what comes before IS has been read as the
        // condition's subject: the option joins it, and compiling decides what it all names.
        std::unique_ptr<Condition> aliasTest(std::unique_ptr<Condition> node) {
            node->isSpan = this->take().span;
            node->kind = Condition::Kind::Option;
            node->beforeIs = node->subject.size();
            if (this->peek().isKeyword("not")) {
                this->take();
                node->negated = true;
            }
            if (!isPlainName(this->peek())) {
                auto const& before = node->subject.back().text;
                this->fail(std::format("Expected an option after {0} IS, like {0} IS hide.", before), this->peek().span);
                return nullptr;
            }
            if (!this->path(node->subject)) return nullptr;
            node->span.length = m_lastEnd - node->span.start;
            return node;
        }

        bool path(Path& out) {
            out.push_back(this->take());
            while (this->peek().isSymbol(".")) {
                this->take();
                if (!isPlainName(this->peek())) {
                    this->fail(std::format("Expected a name after '{}.'.", out.back().text), this->peek().span);
                    return false;
                }
                out.push_back(this->take());
            }
            return true;
        }

        // A number (a minus sign may lead it), a name, or a string. `after` names what came before
        // it, for the error when it's missing.
        bool value(Value& out, std::string const& after) {
            out.span.start = this->peek().span.start;
            bool negative = false;
            if (this->peek().isSymbol("-")) {
                this->take();
                negative = true;
                if (this->peek().kind != TokenKind::Number) {
                    this->fail("Expected a number after the minus sign.", this->peek().span);
                    return false;
                }
            }
            auto const& item = this->peek();
            if (item.kind == TokenKind::Number) {
                this->take();
                out.isNumber = true;
                out.number = negative ? -item.number : item.number;
                out.whole = item.whole;
            }
            else if (item.kind == TokenKind::String || isPlainName(item)) {
                this->take();
                out.name = item.lower;
            }
            else {
                this->fail(std::format("Expected a value after {}.", after), item.span);
                return false;
            }
            out.span.length = m_lastEnd - out.span.start;
            return true;
        }

        std::vector<Token> m_tokens;
        std::size_t m_index = 0;
        std::size_t m_lastEnd = 0;
        std::optional<Error> m_error;
    };
}

bool carbon::query::isKeyword(std::string_view lower) {
    return std::find(kKeywords.begin(), kKeywords.end(), lower) != kKeywords.end();
}

carbon::query::Span carbon::query::spanOf(Path const& path) {
    if (path.empty()) return {};
    auto start = path.front().span.start;
    return {start, path.back().span.end() - start};
}

std::string carbon::query::joined(Path const& path) {
    std::string out;
    for (auto const& part : path) {
        if (!out.empty()) out += '.';
        out += part.lower;
    }
    return out;
}

carbon::query::Tokens carbon::query::tokenize(std::string_view text) {
    Tokens out;
    std::size_t i = 0;
    while (i < text.size()) {
        char c = text[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            ++i;
            continue;
        }
        // A comment runs to the end of its line.
        if (c == '-' && i + 1 < text.size() && text[i + 1] == '-') {
            while (i < text.size() && text[i] != '\n') ++i;
            continue;
        }

        Token token;
        token.span.start = i;
        if (isWordChar(c)) {
            std::size_t end = i;
            bool digits = true;
            while (end < text.size() && isWordChar(text[end])) {
                if (!isDigit(text[end])) digits = false;
                ++end;
            }
            // Names may start with a digit (the 3d tab), so only a run of digits is a number.
            if (digits) {
                if (end + 1 < text.size() && text[end] == '.' && isDigit(text[end + 1])) {
                    token.whole = false;
                    ++end;
                    while (end < text.size() && isDigit(text[end])) ++end;
                }
                token.kind = TokenKind::Number;
                token.text = std::string(text.substr(i, end - i));
                std::from_chars(token.text.data(), token.text.data() + token.text.size(), token.number);
            }
            else {
                token.kind = TokenKind::Name;
                token.text = std::string(text.substr(i, end - i));
            }
            token.lower = lowered(token.text);
            token.span.length = end - i;
            i = end;
        }
        else if (c == '\'' || c == '"') {
            // A string stays on one line.
            std::size_t close = i + 1;
            while (close < text.size() && text[close] != c && text[close] != '\n') ++close;
            if (close >= text.size() || text[close] != c) {
                out.error = Error{"This string has no closing quote.", {i, close - i}};
                return out;
            }
            token.kind = TokenKind::String;
            token.text = std::string(text.substr(i + 1, close - i - 1));
            token.lower = lowered(token.text);
            token.span.length = close + 1 - i;
            i = close + 1;
        }
        else {
            for (auto symbol : kLongSymbols) {
                if (text.substr(i, 2) == symbol) {
                    token.kind = TokenKind::Symbol;
                    token.text = std::string(symbol);
                    break;
                }
            }
            if (token.kind != TokenKind::Symbol && kShortSymbols.find(c) != std::string_view::npos) {
                token.kind = TokenKind::Symbol;
                token.text = std::string(1, c);
            }
            if (token.kind != TokenKind::Symbol) {
                auto length = std::min(utf8Length(static_cast<unsigned char>(c)), text.size() - i);
                auto message = c == '!'
                    ? std::string("Write != for \"is not\".")
                    : std::format("Queries can't use the character {}.", text.substr(i, length));
                out.error = Error{std::move(message), {i, length}};
                return out;
            }
            token.lower = token.text;
            token.span.length = token.text.size();
            i += token.text.size();
        }
        out.tokens.push_back(std::move(token));
    }

    Token end;
    end.kind = TokenKind::End;
    end.span = {text.size(), 0};
    out.tokens.push_back(std::move(end));
    return out;
}

carbon::query::Parsed carbon::query::parse(std::string_view text) {
    auto tokens = tokenize(text);
    if (tokens.error) {
        Parsed parsed;
        parsed.error = std::move(tokens.error);
        return parsed;
    }
    return Parser(std::move(tokens.tokens)).run();
}
