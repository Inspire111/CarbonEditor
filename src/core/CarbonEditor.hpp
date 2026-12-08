#pragma once

#include "core/EditorBridge.hpp"
#include "core/UnifiedColors.hpp"
#include "data/ObjectCatalog.hpp"
#include "data/SearchIndex.hpp"
#include "query/Query.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace carbon {
    class HitTest;
    class InputRouter;
    class LassoOverlay;
    class MoveControl;
    class Shell;

    // The four canvas controls the top bar and keys 1 to 4 switch: Carbon's own move control and
    // vanilla's warp, rotate and scale controls. One shows at a time.
    enum class EditorControl { Move, Warp, Rotate, Scale };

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
        // Unified Colors for this editor session.
        UnifiedColors& unifiedColors() { return m_unifiedColors; }
        // Reads vanilla's build tabs again (saving an object changes the custom tab). True if the
        // catalog changed; the search index is rebuilt when its objects did.
        bool refreshCatalog();
        // Catalog objects matching a search, best first. Rebuilds the index first if new object
        // names arrived since it was built (on the first launch they download while the editor
        // may already be open).
        std::vector<SearchIndex::Match> search(std::string_view query);
        // The build tabs and object names the Select tool's queries look names up in (saved
        // objects left out), made again when the catalog or the names change.
        query::Catalog const& queryCatalog();

        // A vanilla editor action from GD's keybinds, after vanilla ran it.
        void onVanillaAction(int action, bool down);
        // Runs a vanilla editor action Carbon does its own way. True if Carbon took it, so vanilla
        // never runs it.
        bool takeVanillaAction(int action, bool down);
        // Vanilla is about to undo (or redo) the last step of the list: applies it first if it is
        // one of the panel's steps.
        void beforeUndoStep(bool undo, cocos2d::CCArray* list);

        // Shows the control for the selection, closing the others, or closes it when it shows.
        // Nothing opens with nothing selected or during a playtest.
        void toggleControl(EditorControl control);
        bool isControlShown(EditorControl control) const;

    private:
        void buildCatalog();

        EditorBridge m_bridge;
        UnifiedColors m_unifiedColors;
        Shell* m_shell;         // child of the EditorUI
        LassoOverlay* m_lasso;  // child of the EditorUI
        MoveControl* m_moveControl = nullptr;  // child of the EditorUI, made after the shell
        std::unique_ptr<HitTest> m_hitTest;
        std::unique_ptr<InputRouter> m_input;
        ObjectCatalog m_catalog;
        SearchIndex m_index;
        query::Catalog m_queryCatalog;
        bool m_queryCatalogStale = true;
        unsigned m_queryNamesGeneration = 0;  // the names it was made with
    };
}
