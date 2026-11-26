#pragma once

#include "core/EditorBridge.hpp"

#include <memory>

namespace carbon {
    class InputRouter;
    class LassoOverlay;

    // Carbon's root object for one open editor. Created in the EditorUI::init hook when Carbon is
    // enabled, and destroyed with that EditorUI.
    class CarbonEditor {
    public:
        explicit CarbonEditor(EditorUI* ui);
        ~CarbonEditor();

        CarbonEditor(CarbonEditor const&) = delete;
        CarbonEditor& operator=(CarbonEditor const&) = delete;

        // Runs on the first frame after the editor opened, once vanilla has restored its
        // last-used mode.
        void onEditorReady();

    private:
        EditorBridge m_bridge;
        LassoOverlay* m_lasso;  // child of the EditorUI
        std::unique_ptr<InputRouter> m_input;
    };
}
