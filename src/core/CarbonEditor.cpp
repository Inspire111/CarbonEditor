#include "core/CarbonEditor.hpp"

#include "core/Settings.hpp"
#include "input/HitTest.hpp"
#include "input/InputRouter.hpp"
#include "ui/LassoOverlay.hpp"
#include "ui/Shell.hpp"

#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

namespace {
    // Carbon's UI sits above the canvas overlays vanilla keeps (its rotate and scale controls),
    // and the marquee above Carbon's UI.
    constexpr int kShellZOrder = 100;
    constexpr int kLassoZOrder = 1000;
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
