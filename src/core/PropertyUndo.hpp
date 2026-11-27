#pragma once

#include "core/ObjectState.hpp"

#include <Geode/Geode.hpp>

#include <vector>

namespace carbon {
    // One settings panel edit as one step in vanilla's undo list (PLAN.md, Phase 6).
    //
    // Vanilla can't undo group or layer edits: its undo steps only hold placing, deleting,
    // pasting, transforms and selections, and its Edit Group popup records nothing. This step
    // holds each changed object's state from before and after the edit instead. Its command is
    // one vanilla doesn't know, and vanilla's undo handler (LevelEditorLayer::handleAction, read
    // from the 2.2091 binary) skips the commands it doesn't know but still moves them between the
    // undo and redo lists, so vanilla keeps this step in order with its own. Carbon's hook on that
    // handler applies the step just before vanilla moves it.
    class PropertyUndo : public UndoObject {
    public:
        struct Change {
            geode::Ref<GameObject> object;
            ObjectState before;
            ObjectState after;
        };

        static PropertyUndo* create(std::vector<Change> changes);

        std::vector<Change> const& changes() const { return m_changes; }

    private:
        explicit PropertyUndo(std::vector<Change> changes);

        std::vector<Change> m_changes;
    };
}
