#include "core/Settings.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

bool carbon::settings::enabled() {
    return Mod::get()->getSettingValue<bool>("enabled");
}
