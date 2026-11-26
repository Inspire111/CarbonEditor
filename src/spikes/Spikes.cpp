// Phase 0 throwaway spikes (PLAN.md, "Phase 0 — Toolchain and spikes").
// Delete the src/spikes folder once the results are recorded in PLAN.md.
//
// Everything logs with a "[spike:...]" prefix. Keys, active only while the editor is open:
//   F5  toggle the font samples panel
//   F6  hide the bottom toolbar and arm Build mode with object 1 (the default block)
//   F7  switch to Edit mode (toolbar stays hidden)
//   F8  show the toolbar again
//   F9  Save and Play through a hidden EditorPauseLayer

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <alphalaneous.editor-touch-api/EditorTouch.hpp>

#include <cmath>
#include <fstream>
#include <regex>
#include <sstream>

using namespace geode::prelude;

namespace {
    char const* buttonName(MouseInputData::Button button) {
        switch (button) {
            case MouseInputData::Button::Left: return "Left";
            case MouseInputData::Button::Right: return "Right";
            case MouseInputData::Button::Middle: return "Middle";
            case MouseInputData::Button::Button4: return "Button4";
            case MouseInputData::Button::Button5: return "Button5";
        }
        return "Unknown";
    }

    int tagOf(CCNode* node) {
        return node ? node->getTag() : -1;
    }

    // Vanilla bottom-toolbar menus, by Node IDs. The create and edit button bars are hidden separately.
    constexpr char const* kToolbarIDs[] = {
        "toolbar-categories-menu",
        "toolbar-toggles-menu",
        "build-tabs-menu",
        "edit-tab-bar",
        "delete-category-menu",
        "view-tab-bar",
    };

    // The em size of a bitmap font in points: the label's line height in points, times
    // size / lineHeight from the .fnt file (both in pixels, so the ratio holds at any quality).
    float emPoints(Label* label, char const* fntFile) {
        float lineHeightPt = label->getLineHeight();
        auto path = CCFileUtils::get()->fullPathForFilename(fntFile, false);
        std::ifstream file(path, std::ios::binary);
        std::stringstream buffer;
        buffer << file.rdbuf();
        auto text = buffer.str();

        static std::regex const sizeRe(R"(\bsize=(-?\d+(?:\.\d+)?))");
        static std::regex const lineRe(R"(\blineHeight=(\d+(?:\.\d+)?))");
        std::smatch size, line;
        if (std::regex_search(text, size, sizeRe) && std::regex_search(text, line, lineRe)) {
            float sizePx = std::abs(std::stof(size[1].str()));
            float linePx = std::stof(line[1].str());
            if (sizePx > 0.f && linePx > 0.f) {
                return lineHeightPt * sizePx / linePx;
            }
        }
        log::warn("[spike:font] could not read size from {} ({}), assuming line height = 1.2 em", fntFile, path);
        return lineHeightPt / 1.2f;
    }
}

class $modify(SpikeEditorUI, EditorUI) {
    struct Fields {
        // Nodes hidden by F6/F7 and whether they were visible before.
        std::vector<std::pair<Ref<CCNode>, bool>> hidden;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        log::info(
            "[spike:modes] mode button tags: build={} edit={} delete={} view={}; m_selectedMode={}",
            tagOf(m_buildModeBtn), tagOf(m_editModeBtn), tagOf(m_deleteModeBtn), tagOf(m_viewModeBtn), m_selectedMode
        );
        log::info("[spike:shell] m_toolbarHeight={}", m_toolbarHeight);
        for (auto child : this->getChildrenExt()) {
            log::info(
                "[spike:tree] {} id='{}' visible={} z={}",
                getObjectName(child), std::string_view(child->getID()), child->isVisible(), child->getZOrder()
            );
        }

        this->setupInputSpike();
        this->setupSpikeKeys();
        return true;
    }

    void toggleMode(CCObject* sender) {
        int before = m_selectedMode;
        EditorUI::toggleMode(sender);
        log::info(
            "[spike:modes] toggleMode(sender tag {}): m_selectedMode {} -> {}",
            tagOf(typeinfo_cast<CCNode*>(sender)), before, m_selectedMode
        );
    }

    // Spike 1: which mouse buttons reach the editor through Editor Touch API, and through Geode itself.
    void setupInputSpike() {
        this->addEventListener(
            alpha::editor_touch::TouchBegin(),
            [](alpha::editor_touch::TouchAction& ret, alpha::dispatcher::Touch* touch) {
                auto location = touch->getLocation();
                log::info(
                    "[spike:input] Editor Touch API TouchBegin: button={} at ({:.0f}, {:.0f})",
                    buttonName(touch->getButton()), location.x, location.y
                );
                return ListenerResult::Propagate;
            }
        );
        this->addEventListener(MouseInputEvent(), [](MouseInputData& data) {
            if (data.action == MouseInputData::Action::Press) {
                log::info("[spike:input] Geode MouseInputEvent: button={} pressed", buttonName(data.button));
            }
            return ListenerResult::Propagate;
        });
    }

    void setupSpikeKeys() {
        this->addEventListener(KeyboardInputEvent(), [this](KeyboardInputData& data) {
            if (data.action != KeyboardInputData::Action::Press) return ListenerResult::Propagate;
            switch (data.key) {
                case KEY_F5: this->spikeToggleFontSamples(); return ListenerResult::Stop;
                case KEY_F6: this->spikeArmBuild(); return ListenerResult::Stop;
                case KEY_F7: this->spikeEditMode(); return ListenerResult::Stop;
                case KEY_F8: this->spikeRestoreToolbar(); return ListenerResult::Stop;
                case KEY_F9: this->spikeSaveAndPlay(); return ListenerResult::Stop;
                default: return ListenerResult::Propagate;
            }
        });
        log::info("[spike] keys ready: F5 font samples, F6 hide toolbar + arm block, F7 edit mode, F8 show toolbar, F9 save and play");
    }

    // Spike 2: hidden modes. Build mode with an armed object while vanilla's toolbar is hidden.
    void spikeHideToolbar() {
        auto hide = [this](CCNode* node) {
            if (!node) return;
            auto& hidden = m_fields->hidden;
            bool known = std::any_of(hidden.begin(), hidden.end(), [node](auto const& entry) {
                return entry.first == node;
            });
            if (!known) hidden.emplace_back(node, node->isVisible());
            node->setVisible(false);
        };
        for (auto id : kToolbarIDs) {
            auto node = this->getChildByID(id);
            if (!node) log::warn("[spike:modes] no node with ID '{}'", id);
            hide(node);
        }
        for (auto bar : CCArrayExt<EditButtonBar*>(m_createButtonBars)) {
            hide(bar);
        }
        hide(m_editButtonBar);
    }

    void spikeArmBuild() {
        EditorUI::toggleMode(m_buildModeBtn);
        m_selectedObjectIndex = 1;
        this->spikeHideToolbar();
        log::info(
            "[spike:modes] F6: toolbar hidden, Build mode armed with object {} (m_selectedMode={})",
            m_selectedObjectIndex, m_selectedMode
        );
    }

    void spikeEditMode() {
        EditorUI::toggleMode(m_editModeBtn);
        // vanilla's resetUI shows its bars again, so hide them once more
        if (!m_fields->hidden.empty()) this->spikeHideToolbar();
        log::info("[spike:modes] F7: Edit mode (m_selectedMode={})", m_selectedMode);
    }

    void spikeRestoreToolbar() {
        for (auto& [node, wasVisible] : m_fields->hidden) {
            node->setVisible(wasVisible);
        }
        m_fields->hidden.clear();
        this->resetUI();
        log::info("[spike:modes] F8: toolbar restored (m_selectedMode={})", m_selectedMode);
    }

    // Spike 3: Save and Play through an invisible pause layer.
    void spikeSaveAndPlay() {
        if (m_editorLayer->m_playbackMode != PlaybackMode::Not) {
            log::warn("[spike:saveplay] F9 ignored: stop the playtest first");
            return;
        }
        auto pause = EditorPauseLayer::create(m_editorLayer);
        if (!pause) {
            log::error("[spike:saveplay] EditorPauseLayer::create returned null");
            return;
        }
        pause->setVisible(false);
        CCDirector::get()->getRunningScene()->addChild(pause);
        // If the scene never changes, take the invisible layer away again so it can't block input.
        pause->runAction(CCSequence::create(
            CCDelayTime::create(5.f),
            CallFuncExt::create([] {
                log::error("[spike:saveplay] still in the editor after 5 s: onSaveAndPlay did not switch scenes");
            }),
            CCRemoveSelf::create(),
            nullptr
        ));
        log::info("[spike:saveplay] F9: calling EditorPauseLayer::onSaveAndPlay on a hidden pause layer");
        pause->onSaveAndPlay(nullptr);
    }

    // Spike 4: Inter at the planned sizes, on the planned colors.
    void spikeToggleFontSamples() {
        if (auto old = this->getChildByID("font-spike"_spr)) {
            old->removeFromParent();
            return;
        }

        auto director = CCDirector::get();
        auto win = director->getWinSize();
        auto frame = director->getOpenGLView()->getFrameSize();
        float pxPerPt = frame.height / win.height;

        ccColor3B const primary{0xD4, 0xD4, 0xD4};
        ccColor3B const secondary{0x8A, 0x8A, 0x8A};
        ccColor3B const accent{0xE8, 0x82, 0x3A};

        struct Sample {
            char const* font;
            float pt;
            ccColor3B color;
            std::string text;
        };
        std::vector<Sample> samples = {
            {"inter.fnt"_spr, 3.8f, secondary, fmt::format(
                "Window {:.0f}x{:.0f} px = {:.0f}x{:.0f} pt, {:.2f} px per pt, texture scale {:.0f}",
                frame.width, frame.height, win.width, win.height, pxPerPt, director->getContentScaleFactor()
            )},
            {"inter-semibold.fnt"_spr, 5.f, primary, "Section title 5 pt - Groups"},
            {"inter.fnt"_spr, 4.5f, primary, "Body 4.5 pt - Move Trigger, Group 12, Z Order -3"},
            {"inter.fnt"_spr, 3.8f, primary, "Small 3.8 pt - Move Trigger, Group 12, Z Order -3"},
            {"inter.fnt"_spr, 4.5f, secondary, "Secondary 4.5 pt - units, hints, placeholder text"},
            {"inter.fnt"_spr, 4.5f, accent, "Accent 4.5 pt - armed item, focused field"},
            {"inter.fnt"_spr, 6.f, primary, "Body 6 pt - fallback if 4.5 pt is too soft"},
            {"chatFont.fnt", 4.5f, primary, "Vanilla chatFont 4.5 pt, for comparison"},
        };

        constexpr float kWidth = 280.f;
        constexpr float kPadding = 8.f;
        auto panel = CCLayerColor::create({0x1C, 0x1C, 0x1C, 255}, kWidth, 0.f);
        panel->setID("font-spike"_spr);

        float y = -kPadding;
        for (auto const& sample : samples) {
            auto label = Label::create(sample.text, sample.font);
            if (!label) {
                log::error("[spike:font] could not create a label with {}", sample.font);
                continue;
            }
            float em = emPoints(label, sample.font);
            float scale = sample.pt / em;
            label->setScale(scale);
            label->setColor(sample.color);
            label->setAnchorPoint({0.f, 1.f});
            label->setPosition({kPadding, y});
            panel->addChild(label);
            y -= label->getLineHeight() * scale + 3.f;
            log::info(
                "[spike:font] {} at {} pt: em {:.2f} pt, scale {:.3f}, {:.1f} px tall on screen",
                sample.font, sample.pt, em, scale, sample.pt * pxPerPt
            );
        }

        // Labels were laid out downwards from 0; size the panel to fit and shift them inside it.
        float height = -y + kPadding;
        panel->setContentSize({kWidth, height});
        for (auto child : panel->getChildrenExt()) {
            child->setPositionY(child->getPositionY() + height);
        }
        panel->setPosition({(win.width - kWidth) / 2.f, (win.height - height) / 2.f});
        this->addChild(panel, 1000);
    }
};
