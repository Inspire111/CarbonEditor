#pragma once

#include "core/EditorBridge.hpp"
#include "data/ObjectCatalog.hpp"
#include "data/SearchIndex.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace carbon {
    class HitTest;
    class InputRouter;
    class LassoOverlay;
    class Shell;

    // Carbon's root object for one open editor. Created in the EditorUI::init hook when Carbon is
    // enabled, and destroyed with that EditorUI.
    class CarbonEditor {
    public:
        explicit CarbonEditor(EditorUI* ui);
        ~CarbonEditor();

        CarbonEditor(CarbonEditor const&) = delete;
        CarbonEditor& operator=(CarbonEditor const&) = delete;

        // Runs on the first frame after the editor opened, once vanilla has restored its
        // last-used mode and every mod has set up its build tabs.
        void onEditorReady();

        ObjectCatalog const& catalog() const { return m_catalog; }
        // Catalog objects matching a search, best first. Rebuilds the index first if new object
        // names arrived since it was built (on the first launch they download while the editor
        // may already be open).
        std::vector<SearchIndex::Match> search(std::string_view query);

    private:
        void buildCatalog();
        void logSampleSearches();

        EditorBridge m_bridge;
        Shell* m_shell;         // child of the EditorUI
        LassoOverlay* m_lasso;  // child of the EditorUI
        std::unique_ptr<HitTest> m_hitTest;
        std::unique_ptr<InputRouter> m_input;
        ObjectCatalog m_catalog;
        SearchIndex m_index;
    };
}
