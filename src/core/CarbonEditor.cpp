#include "core/CarbonEditor.hpp"

#include "core/Settings.hpp"
#include "data/ObjectNames.hpp"
#include "input/HitTest.hpp"
#include "input/InputRouter.hpp"
#include "ui/LassoOverlay.hpp"
#include "ui/MoveControl.hpp"
#include "ui/Shell.hpp"
#include "ui/panel/Panel.hpp"

#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

#include <algorithm>
#include <chrono>

using namespace geode::prelude;

namespace {
    // Carbon's UI sits above the canvas overlays vanilla keeps (its rotate and scale controls).
    // The marquee draws on the canvas, under Carbon's UI.
    constexpr int kShellZOrder = 100;
    constexpr int kLassoZOrder = 90;
    // On the canvas with vanilla's controls, under the marquee and Carbon's UI.
    constexpr int kMoveControlZOrder = 80;

    using Clock = std::chrono::steady_clock;

    double millisecondsSince(Clock::time_point start) {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
}

carbon::CarbonEditor::CarbonEditor(EditorUI* ui) : m_bridge(ui), m_unifiedColors(m_bridge) {
    m_shell = Shell::create(ui, m_bridge, *this);
    ui->addChild(m_shell, kShellZOrder);

    m_lasso = LassoOverlay::create();
    m_lasso->setID("lasso-overlay"_spr);
    ui->addChild(m_lasso, kLassoZOrder);

    m_moveControl = MoveControl::create(m_bridge);
    m_moveControl->setID("move-control"_spr);
    ui->addChild(m_moveControl, kMoveControlZOrder);

    m_hitTest = std::make_unique<HitTest>(m_shell);
    m_input = std::make_unique<InputRouter>(
        m_bridge, *this, *m_hitTest, m_lasso, m_moveControl,
        m_shell->contextMenu(), m_shell->drawer(), m_shell->panel(), m_shell->topBar(), m_shell->selectWindow()
    );
}

namespace {
    std::optional<carbon::EditorBridge::Control> vanillaControl(carbon::EditorControl control) {
        using carbon::EditorControl;
        using Control = carbon::EditorBridge::Control;
        switch (control) {
            case EditorControl::Warp: return Control::Warp;
            case EditorControl::Rotate: return Control::Rotate;
            case EditorControl::Scale: return Control::Scale;
            case EditorControl::Move: return std::nullopt;
        }
        return std::nullopt;
    }
}

bool carbon::CarbonEditor::isControlShown(EditorControl control) const {
    if (auto vanilla = vanillaControl(control)) return m_bridge.isShown(*vanilla);
    return m_moveControl && m_moveControl->isActive();
}

void carbon::CarbonEditor::toggleControl(EditorControl control) {
    if (!m_moveControl) return;
    if (this->isControlShown(control)) {
        if (auto vanilla = vanillaControl(control)) m_bridge.hideControl(*vanilla);
        else m_moveControl->setActive(false);
        return;
    }
    auto stamp = m_bridge.selectionStamp();
    if (m_bridge.isPlaytesting() || (!stamp.single && stamp.count == 0)) return;
    // One at a time.
    m_moveControl->setActive(false);
    if (auto vanilla = vanillaControl(control)) {
        m_bridge.showControl(*vanilla);
    }
    else {
        m_bridge.hideControls();
        m_moveControl->setActive(true);
    }
}

carbon::CarbonEditor::~CarbonEditor() = default;

void carbon::CarbonEditor::onEditorReady() {
    // Nothing is armed when the editor opens, so it starts in Edit mode.
    m_bridge.enterEditMode();
    this->buildCatalog();
    // The level is loaded by now, objects and channels.
    m_unifiedColors.start();
}

void carbon::CarbonEditor::buildCatalog() {
    auto start = Clock::now();
    m_catalog = ObjectCatalog(m_bridge.buildTabs());
    m_queryCatalogStale = true;
    double readTime = millisecondsSince(start);

    start = Clock::now();
    m_index.build(m_catalog);
    double indexTime = millisecondsSince(start);

    auto const& categories = m_catalog.categories();
    auto tabs = std::count_if(categories.begin(), categories.end(), [](auto const& category) {
        return !category.saved;
    });
    auto namesSource = names::count() > 0
        ? fmt::format("object names version {}", names::version())
        : std::string("no object names loaded yet, so only IDs match");
    log::info(
        "Object catalog: {} objects in {} build tabs, plus {} saved objects, read in {:.2f} ms. "
        "Search index: {} named objects ({}), built in {:.2f} ms",
        m_catalog.objects().size(), tabs, m_catalog.savedCount(), readTime,
        m_index.namedCount(), namesSource, indexTime
    );
}

void carbon::CarbonEditor::onVanillaAction(int action, bool down) {
    m_input->onVanillaAction(action, down);
}

bool carbon::CarbonEditor::takeVanillaAction(int action, bool down) {
    return m_input->takeVanillaAction(action, down);
}

void carbon::CarbonEditor::beforeUndoStep(bool undo, CCArray* list) {
    // A number being dragged in the panel, or the move control's drag, becomes its undo step
    // first, so this undo takes it.
    m_shell->panel()->endDrag();
    m_bridge.endTransformDrag();
    m_bridge.applyUndoStep(undo, list);
    // Any undo may change what the panel shows.
    m_shell->panel()->markDirty();
}

bool carbon::CarbonEditor::refreshCatalog() {
    ObjectCatalog fresh(m_bridge.buildTabs());
    if (fresh == m_catalog) return false;
    bool objectsChanged = fresh.objects() != m_catalog.objects();
    m_catalog = std::move(fresh);
    if (objectsChanged) {
        m_index.build(m_catalog);
        m_queryCatalogStale = true;
    }
    return true;
}

carbon::query::Catalog const& carbon::CarbonEditor::queryCatalog() {
    if (m_queryCatalogStale || m_queryNamesGeneration != names::generation()) {
        // Saved objects are ordinary objects once placed, so queries have no saved tab.
        std::vector<query::Catalog::Tab> tabs;
        for (auto const& category : m_catalog.categories()) {
            if (!category.saved) tabs.push_back({category.key, category.title, category.objectIDs});
        }
        m_queryCatalog = query::Catalog(std::move(tabs), [](int objectID) {
            return std::string(names::find(objectID));
        });
        m_queryCatalogStale = false;
        m_queryNamesGeneration = names::generation();
    }
    return m_queryCatalog;
}

std::vector<carbon::SearchIndex::Match> carbon::CarbonEditor::search(std::string_view query) {
    if (m_index.namesGeneration() != names::generation()) m_index.build(m_catalog);
    return m_index.search(query);
}

class $modify(CarbonEditorUI, EditorUI) {
    struct Fields {
        std::unique_ptr<carbon::CarbonEditor> carbon;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // The escape hatch, read once per editor session. With it off, Carbon adds nothing.
        if (!carbon::settings::enabled()) {
            log::info("Carbon Editor is turned off in its settings, so the vanilla editor runs");
            return true;
        }

        m_fields->carbon = std::make_unique<carbon::CarbonEditor>(this);
        // Vanilla switches to its last-used mode after init returns, so wait a frame.
        this->scheduleOnce(schedule_selector(CarbonEditorUI::onCarbonEditorReady), 0.f);
        return true;
    }

    void onCarbonEditorReady(float) {
        if (m_fields->carbon) m_fields->carbon->onEditorReady();
    }

    // GD's keybinds reach the editor as actions. Vanilla runs them, except the few Carbon's own
    // keybinds replace, and Carbon follows some of them.
    bool handleAction(int action, bool down, double timestamp) {
        auto carbon = m_fields->carbon.get();
        // Reported as handled, so GD doesn't try the key some other way.
        if (carbon && carbon->takeVanillaAction(action, down)) return true;
        bool handled = EditorUI::handleAction(action, down, timestamp);
        if (carbon) carbon->onVanillaAction(action, down);
        return handled;
    }
};

namespace {
    // The editor's Carbon, or null when Carbon was off when the editor opened.
    carbon::CarbonEditor* carbonFor(EditorUI* ui) {
        return ui ? static_cast<CarbonEditorUI*>(ui)->m_fields->carbon.get() : nullptr;
    }
}

class $modify(CarbonLevelEditorLayer, LevelEditorLayer) {
    // Vanilla's undo and redo both come here (undoLastAction, redoLastAction), with the list to
    // take the step from. A panel step is applied first; vanilla then moves it to the other list.
    void handleAction(bool undo, CCArray* list) {
        if (auto carbon = carbonFor(m_editorUI)) carbon->beforeUndoStep(undo, list);
        LevelEditorLayer::handleAction(undo, list);
    }
};
