#include "data/SavedQueries.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace {
    // Two lists of the same length, names and codes, which saved values store as they are.
    constexpr char const* kNamesKey = "saved-query-names";
    constexpr char const* kCodesKey = "saved-query-codes";

    std::optional<std::vector<carbon::savedQueries::Query>> s_queries;
    unsigned s_generation = 0;

    std::string lowered(std::string text) {
        for (auto& c : text) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return text;
    }

    std::vector<carbon::savedQueries::Query>& stored() {
        if (!s_queries) {
            auto names = Mod::get()->getSavedValue<std::vector<std::string>>(kNamesKey, {});
            auto codes = Mod::get()->getSavedValue<std::vector<std::string>>(kCodesKey, {});
            s_queries.emplace();
            for (std::size_t i = 0; i < names.size() && i < codes.size(); ++i) {
                if (!names[i].empty()) s_queries->push_back({names[i], codes[i]});
            }
        }
        return *s_queries;
    }

    void persist() {
        std::vector<std::string> names, codes;
        for (auto const& query : stored()) {
            names.push_back(query.name);
            codes.push_back(query.code);
        }
        Mod::get()->setSavedValue(kNamesKey, names);
        Mod::get()->setSavedValue(kCodesKey, codes);
        ++s_generation;
        // Geode also saves when the game closes; saving now keeps them if it crashes first.
        auto saved = Mod::get()->saveData();
        if (!saved) log::warn("Couldn't save the saved queries: {}", saved.unwrapErr());
    }
}

std::vector<carbon::savedQueries::Query> const& carbon::savedQueries::all() {
    return stored();
}

std::optional<std::size_t> carbon::savedQueries::find(std::string const& name) {
    auto key = lowered(name);
    auto const& queries = stored();
    for (std::size_t i = 0; i < queries.size(); ++i) {
        if (lowered(queries[i].name) == key) return i;
    }
    return std::nullopt;
}

bool carbon::savedQueries::save(std::string const& name, std::string const& code) {
    auto& queries = stored();
    bool replaced = false;
    if (auto index = find(name)) {
        queries[*index] = {name, code};
        replaced = true;
    }
    else {
        queries.push_back({name, code});
    }
    persist();
    return replaced;
}

void carbon::savedQueries::remove(std::size_t index) {
    auto& queries = stored();
    if (index >= queries.size()) return;
    queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(index));
    persist();
}

unsigned carbon::savedQueries::generation() {
    return s_generation;
}
