#include "data/SearchIndex.hpp"

#include "data/ObjectCatalog.hpp"
#include "data/ObjectNames.hpp"

#include <algorithm>
#include <optional>
#include <tuple>

namespace {
    using Tier = carbon::SearchIndex::Tier;

    // The lower-case form of a letter or digit, or 0 for anything else.
    char keyChar(char c) {
        if (c >= 'a' && c <= 'z') return c;
        if (c >= '0' && c <= '9') return c;
        if (c >= 'A' && c <= 'Z') return static_cast<char>(c - 'A' + 'a');
        return 0;
    }

    // Appends text's letters and digits to key in lower case, and where each word (a run of
    // them) starts to wordStarts.
    void normalize(std::string_view text, std::string& key, std::vector<std::size_t>* wordStarts) {
        bool inWord = false;
        for (char c : text) {
            char k = keyChar(c);
            if (!k) {
                inWord = false;
                continue;
            }
            if (!inWord && wordStarts) wordStarts->push_back(key.size());
            inWord = true;
            key += k;
        }
    }

    struct Rank {
        Tier tier;
        bool partialWord;  // the match ends inside a word
    };

    std::optional<Rank> rank(
        std::string_view key, std::vector<std::size_t> const& wordStarts, std::string_view idText, std::string_view query
    ) {
        auto endsWord = [&](std::size_t pos) {
            return pos == key.size() || std::binary_search(wordStarts.begin(), wordStarts.end(), pos);
        };

        if (!key.empty()) {
            if (key == query) return Rank{Tier::ExactName, false};
            if (key.starts_with(query)) return Rank{Tier::NameStart, !endsWord(query.size())};

            std::optional<Rank> word;
            for (auto start : wordStarts) {
                if (start == 0 || key.compare(start, query.size(), query) != 0) continue;
                if (endsWord(start + query.size())) return Rank{Tier::WordStart, false};
                word = Rank{Tier::WordStart, true};
            }
            if (word) return word;

            if (key.find(query) != std::string_view::npos) return Rank{Tier::Substring, false};
        }
        if (idText == query) return Rank{Tier::ID, false};
        return std::nullopt;
    }
}

void carbon::SearchIndex::build(ObjectCatalog const& catalog) {
    m_entries.clear();
    m_entries.reserve(catalog.objects().size());
    for (int id : catalog.objects()) {
        Entry entry;
        entry.objectID = id;
        normalize(names::find(id), entry.key, &entry.wordStarts);
        entry.idText = std::to_string(id);
        m_entries.push_back(std::move(entry));
    }
    m_namesGeneration = names::generation();
}

std::vector<carbon::SearchIndex::Match> carbon::SearchIndex::search(std::string_view query) const {
    std::string key;
    normalize(query, key, nullptr);
    if (key.empty()) return {};

    struct Ranked {
        Rank rank;
        std::size_t order;
        int objectID;
    };
    std::vector<Ranked> ranked;
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        auto const& entry = m_entries[i];
        if (auto result = rank(entry.key, entry.wordStarts, entry.idText, key)) {
            ranked.push_back({*result, i, entry.objectID});
        }
    }

    std::sort(ranked.begin(), ranked.end(), [](Ranked const& a, Ranked const& b) {
        return std::tie(a.rank.tier, a.rank.partialWord, a.order) < std::tie(b.rank.tier, b.rank.partialWord, b.order);
    });

    std::vector<Match> matches;
    matches.reserve(ranked.size());
    for (auto const& item : ranked) {
        matches.push_back({item.objectID, item.rank.tier});
    }
    return matches;
}

std::optional<carbon::SearchIndex::Tier> carbon::SearchIndex::matchTitle(std::string_view title, std::string_view query) {
    std::string queryKey;
    normalize(query, queryKey, nullptr);
    if (queryKey.empty()) return std::nullopt;

    std::string titleKey;
    std::vector<std::size_t> wordStarts;
    normalize(title, titleKey, &wordStarts);
    auto result = rank(titleKey, wordStarts, {}, queryKey);
    if (!result || result->tier == Tier::Substring) return std::nullopt;
    return result->tier;
}

std::size_t carbon::SearchIndex::namedCount() const {
    return std::count_if(m_entries.begin(), m_entries.end(), [](Entry const& entry) {
        return !entry.key.empty();
    });
}
