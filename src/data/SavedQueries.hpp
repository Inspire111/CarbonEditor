#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// The Select tool's saved queries (PLAN.md, "Select tool and rail changes", part 3), in the mod's
// saved values, so they last across levels and restarts. Main thread only.
namespace carbon::savedQueries {
    struct Query {
        std::string name;
        std::string code;
    };

    // In the order they were first saved, which the top bar shows.
    std::vector<Query> const& all();
    // The one with this name, in any case.
    std::optional<std::size_t> find(std::string const& name);
    // Keeps the query under this name: a new one goes last, and one with the same name (in any
    // case) is replaced where it is. True when one was replaced.
    bool save(std::string const& name, std::string const& code);
    void remove(std::size_t index);
    // Goes up on every change, so what shows them knows to update.
    unsigned generation();
}
