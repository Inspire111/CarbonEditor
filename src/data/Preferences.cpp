#include "data/Preferences.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace {
    constexpr char const* kPivotEach = "transform-pivot-each";
    constexpr char const* kScaleLocked = "transform-scale-locked";
}

bool carbon::preferences::pivotEach() {
    return Mod::get()->getSavedValue<bool>(kPivotEach, false);
}

void carbon::preferences::setPivotEach(bool each) {
    Mod::get()->setSavedValue(kPivotEach, each);
}

bool carbon::preferences::scaleLocked() {
    return Mod::get()->getSavedValue<bool>(kScaleLocked, true);
}

void carbon::preferences::setScaleLocked(bool locked) {
    Mod::get()->setSavedValue(kScaleLocked, locked);
}
