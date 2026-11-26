#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// Object names from GDObjectNames (PLAN.md, Phase 4). GDObjectNames has no license file, so the
// names are downloaded at runtime and cached in the mod's save directory, never bundled.
// Everything here runs on the main thread.
namespace carbon::names {
    // Loads the cached names, then checks GDObjectNames for a newer version and downloads it when
    // there is one. Runs once, when the mod loads.
    void load();

    // The object's GDObjectNames name, or "" when it has none or no names are loaded. The view
    // stays valid until the next set of names is loaded.
    std::string_view find(int objectID);
    // The name to show for an object: its GDObjectNames name, or "Object <id>".
    std::string displayName(int objectID);

    // Goes up each time a set of names is loaded, so a search index built from older names can
    // tell it is out of date.
    unsigned generation();
    // How many names are loaded, and the GDObjectNames data version they came from (0 if unknown).
    std::size_t count();
    int version();
}
