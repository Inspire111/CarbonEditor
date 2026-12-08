#include "data/ObjectNames.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace {
    // The dependency versions Carbon was last tested against. mod.json can only require
    // ">=" a version (Geode rejects exact pins), so warn when a different one is loaded.
    struct TestedDependency {
        char const* id;
        char const* version;
    };

    constexpr TestedDependency kTestedDependencies[] = {
        {"geode.node-ids", "v1.24.0"},
        {"alphalaneous.editor-touch-api", "v1.0.0-beta.4"},
        {"alphalaneous.alphas-ui-pack", "v1.5.0-beta.2"},
        // Optional: other mods' editor tabs become drawer sections (core/ModTabs).
        {"alphalaneous.editortab_api", "v3.0.0-beta.6"},
    };
}

$on_mod(Loaded) {
    for (auto const& dep : kTestedDependencies) {
        auto mod = Loader::get()->getLoadedMod(dep.id);
        if (!mod) continue;
        auto loaded = mod->getVersion().toVString();
        if (loaded != dep.version) {
            log::warn("{} is {}, but Carbon was tested with {}", dep.id, loaded, dep.version);
        }
    }

    // Object names for the drawer's search: the cached copy now, and a newer one from
    // GDObjectNames when it has one.
    carbon::names::load();
}
