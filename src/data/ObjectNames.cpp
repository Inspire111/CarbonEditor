#include "data/ObjectNames.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/web.hpp>

#include <charconv>
#include <optional>
#include <unordered_map>

using namespace geode::prelude;

namespace {
    using NameMap = std::unordered_map<int, std::string>;

    constexpr char const* kVersionURL = "https://raw.githubusercontent.com/Alphalaneous/GDObjectNames/main/version";
    constexpr char const* kNamesURL = "https://raw.githubusercontent.com/Alphalaneous/GDObjectNames/main/objects.csv";
    constexpr int kTimeoutSeconds = 20;

    // The cached copy, in the mod's save directory.
    constexpr char const* kNamesFile = "object-names.csv";
    constexpr char const* kVersionFile = "object-names-version.txt";

    // Only used on the main thread. Web callbacks run there too.
    NameMap s_names;
    int s_version = 0;
    unsigned s_generation = 0;

    std::string_view trim(std::string_view text) {
        constexpr std::string_view kSpace = " \t\r\n";
        auto first = text.find_first_not_of(kSpace);
        if (first == std::string_view::npos) return {};
        return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
    }

    std::optional<int> parseInt(std::string_view text) {
        text = trim(text);
        if (text.empty()) return std::nullopt;
        int value = 0;
        auto end = text.data() + text.size();
        auto [stop, error] = std::from_chars(text.data(), end, value);
        if (error != std::errc() || stop != end) return std::nullopt;
        return value;
    }

    // A CSV field without its quotes, if it has them ("" inside quotes is one quote).
    std::string unquote(std::string_view field) {
        if (field.size() < 2 || field.front() != '"' || field.back() != '"') return std::string(field);
        field = field.substr(1, field.size() - 2);
        std::string text;
        for (std::size_t i = 0; i < field.size(); ++i) {
            text += field[i];
            if (field[i] == '"' && i + 1 < field.size() && field[i + 1] == '"') ++i;
        }
        return text;
    }

    // objects.csv has one "id,name" row per object, no header, and CRLF line ends. Rows that don't
    // parse are skipped.
    NameMap parseNames(std::string_view csv) {
        NameMap names;
        while (!csv.empty()) {
            auto lineEnd = csv.find('\n');
            auto line = csv.substr(0, lineEnd);
            csv = lineEnd == std::string_view::npos ? std::string_view() : csv.substr(lineEnd + 1);

            auto comma = line.find(',');
            if (comma == std::string_view::npos) continue;
            auto id = parseInt(line.substr(0, comma));
            auto name = unquote(trim(line.substr(comma + 1)));
            if (id && *id > 0 && !name.empty()) names.emplace(*id, std::move(name));
        }
        return names;
    }

    asp::fs::Path cachePath(char const* file) {
        return Mod::get()->getSaveDir() / file;
    }

    void use(NameMap names, int version) {
        s_names = std::move(names);
        s_version = version;
        ++s_generation;
    }

    void loadCache() {
        auto csv = file::readString(cachePath(kNamesFile));
        if (!csv.isOk()) return;  // nothing cached yet

        auto names = parseNames(csv.unwrap());
        if (names.empty()) return;

        // Without a readable version file the cache counts as version 0, so any download replaces it.
        int version = 0;
        auto versionText = file::readString(cachePath(kVersionFile));
        if (versionText.isOk()) version = parseInt(versionText.unwrap()).value_or(0);
        use(std::move(names), version);
    }

    void saveCache(std::string_view csv, int version) {
        // A failure here shows up as a failed write below.
        (void) file::createDirectoryAll(Mod::get()->getSaveDir());

        // The version goes last, so a failed write leaves a cache that the next launch replaces.
        auto names = file::writeStringSafe(cachePath(kNamesFile), csv);
        if (!names.isOk()) {
            log::warn("Couldn't cache the object names: {}", names.unwrapErr());
            return;
        }
        auto versionFile = file::writeStringSafe(cachePath(kVersionFile), std::to_string(version));
        if (!versionFile.isOk()) log::warn("Couldn't cache the object names' version: {}", versionFile.unwrapErr());
    }

    std::string describe(web::WebResponse const& response) {
        auto message = response.errorMessage();
        return message.empty() ? fmt::format("HTTP {}", response.code()) : std::string(message);
    }

    void reportFailure(std::string const& reason) {
        // Without names, search still finds objects by ID.
        if (s_names.empty()) {
            log::warn("Couldn't download object names ({}), so search finds objects by ID only until GD restarts", reason);
        }
        else {
            log::info("Couldn't update the object names ({}), so the cached version {} stays in use", reason, s_version);
        }
    }

    web::WebFuture fetch(char const* url) {
        return web::WebRequest().timeout(asp::Duration::fromSecs(kTimeoutSeconds)).get(url);
    }

    void downloadNames(int version) {
        async::spawn(fetch(kNamesURL), [version](web::WebResponse response) {
            if (!response.ok()) return reportFailure(describe(response));

            auto csv = response.string();
            NameMap names;
            if (csv.isOk()) names = parseNames(csv.unwrap());
            if (names.empty()) return reportFailure("the downloaded file has no names in it");

            saveCache(csv.unwrap(), version);
            use(std::move(names), version);
            log::info("Downloaded object names version {} ({} names)", version, s_names.size());
        });
    }

    void checkForUpdate() {
        async::spawn(fetch(kVersionURL), [](web::WebResponse response) {
            if (!response.ok()) return reportFailure(describe(response));

            auto text = response.string();
            std::optional<int> remote;
            if (text.isOk()) remote = parseInt(text.unwrap());
            if (!remote || *remote <= 0) return reportFailure("the version file is unreadable");

            if (!s_names.empty() && *remote <= s_version) {
                log::info("Object names are up to date (version {}, {} names)", s_version, s_names.size());
                return;
            }
            downloadNames(*remote);
        });
    }
}

void carbon::names::load() {
    loadCache();
    checkForUpdate();
}

std::string_view carbon::names::find(int objectID) {
    auto it = s_names.find(objectID);
    return it == s_names.end() ? std::string_view() : std::string_view(it->second);
}

std::string carbon::names::displayName(int objectID) {
    auto name = carbon::names::find(objectID);
    return name.empty() ? fmt::format("Object {}", objectID) : std::string(name);
}

unsigned carbon::names::generation() {
    return s_generation;
}

std::size_t carbon::names::count() {
    return s_names.size();
}

int carbon::names::version() {
    return s_version;
}
