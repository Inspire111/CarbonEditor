#include "core/PropertyUndo.hpp"

using namespace geode::prelude;

namespace {
    // Not one of vanilla's UndoCommand values (1 to 6), so vanilla's undo handler does nothing
    // with the step except move it to the other list.
    constexpr auto kCarbonCommand = static_cast<UndoCommand>(0);
}

carbon::PropertyUndo::PropertyUndo(std::vector<Change> changes) : m_changes(std::move(changes)) {
    m_command = kCarbonCommand;
}

carbon::PropertyUndo* carbon::PropertyUndo::create(std::vector<Change> changes) {
    auto ret = new PropertyUndo(std::move(changes));
    ret->autorelease();
    return ret;
}
