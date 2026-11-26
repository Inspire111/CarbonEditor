#include "core/CarbonEditor.hpp"

#include "core/Settings.hpp"
#include "data/ObjectNames.hpp"
#include "input/HitTest.hpp"
#include "input/InputRouter.hpp"
#include "ui/LassoOverlay.hpp"
#include "ui/Shell.hpp"

#include <Geode/modify/EditorUI.hpp>

#include <algorithm>
#include <chrono>

using namespace geode::prelude;

namespace {
    // Carbon's UI sits above the canvas overlays vanilla keeps (its rotate and scale controls),
    // and the marquee above Carbon's UI.
    constexpr int kShellZOrder = 100;
    constexpr int kLassoZOrder = 1000;

    using Clock = std::chrono::steady_clock;

    double millisecondsSince(Clock::time_point start) {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
}

carbon::CarbonEditor::CarbonEditor(EditorUI* ui) : m_bridge(ui) {
    m_shell = Shell::create(ui, m_bridge);
    ui->addChild(m_shell, kShellZOrder);

    m_lasso = LassoOverlay::create();
    m_lasso->setID("lasso-overlay"_spr);
    ui->addChild(m_lasso, kLassoZOrder);

    m_hitTest = std::make_unique<HitTest>(m_shell);
    m_input = std::make_unique<InputRouter>(m_bridge, *m_hitTest, m_lasso, m_shell->contextMenu());
}

carbon::CarbonEditor::~CarbonEditor() = default;

void carbon::CarbonEditor::onEditorReady() {
    // Nothing is armed when the editor opens, so it starts in Edit mode.
    m_bridge.enterEditMode();
    this->buildCatalog();
}

void carbon::CarbonEditor::buildCatalog() {
    auto start = Clock::now();
    m_catalog = ObjectCatalog(m_bridge.buildTabs());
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
    this->logSampleSearches();
}

void carbon::CarbonEditor::logSampleSearches() {
    // Phase 4's in-game check: until the drawer (Phase 5) shows search results, the log does.
    for (std::string_view query : {"move", "movetrig", "trigger", "color", "901"}) {
        auto matches = this->search(query);
        std::string best;
        for (std::size_t i = 0; i < std::min<std::size_t>(matches.size(), 3); ++i) {
            if (i > 0) best += ", ";
            best += fmt::format("{} ({})", names::displayName(matches[i].objectID), matches[i].objectID);
        }
        log::info("Search \"{}\": {} matches. Best: {}", query, matches.size(), best.empty() ? "none" : best);
    }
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
};
