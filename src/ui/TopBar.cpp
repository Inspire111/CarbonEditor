#include "ui/TopBar.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/LayerBar.hpp"
#include "ui/widgets/IconButton.hpp"
#include "ui/widgets/TextButton.hpp"

using namespace geode::prelude;

namespace {
    struct ControlSpec {
        carbon::EditorControl control;
        char const* text;
    };
    // Keys 1 to 4 by default, in this order.
    constexpr ControlSpec kControls[] = {
        {carbon::EditorControl::Move, "Transform"},
        {carbon::EditorControl::Warp, "Warp"},
        {carbon::EditorControl::Rotate, "Rotate"},
        {carbon::EditorControl::Scale, "Scale"},
    };
}

carbon::TopBar::TopBar(EditorBridge& bridge, CarbonEditor& editor) : m_bridge(bridge), m_editor(editor) {}

carbon::TopBar* carbon::TopBar::create(EditorBridge& bridge, CarbonEditor& editor) {
    auto ret = new TopBar(bridge, editor);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::TopBar::init() {
    if (!CCNode::init()) return false;

    m_background = CCLayerColor::create(ccc4(theme::bgPanel.r, theme::bgPanel.g, theme::bgPanel.b, 255));
    this->addChild(m_background);
    m_border = CCLayerColor::create(ccc4(theme::border.r, theme::border.g, theme::border.b, 255));
    this->addChild(m_border);

    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    this->addChild(m_menu);

    auto& bridge = m_bridge;
    m_pause = IconButton::create(Icon::Pause, theme::topBarButton, [&bridge] { bridge.openPauseMenu(); });
    m_settings = IconButton::create(Icon::Settings, theme::topBarButton, [&bridge] { bridge.openSettings(); });
    m_menu->addChild(m_pause);
    m_menu->addChild(m_settings);

    auto& editor = m_editor;
    for (std::size_t i = 0; i < m_controls.size(); ++i) {
        auto control = kControls[i].control;
        m_controls[i] = TextButton::create(kControls[i].text, [&editor, control] { editor.toggleControl(control); });
        m_menu->addChild(m_controls[i]);
    }

    m_layers = LayerBar::create(m_bridge);
    m_layers->setID("layer-bar"_spr);
    this->addChild(m_layers);
    return true;
}

void carbon::TopBar::layout(CCSize screen, float left) {
    float width = std::max(0.f, screen.width - left);
    float height = theme::topBarHeight;
    this->setPosition({left, screen.height - height});
    this->setContentSize({width, height});
    m_background->setContentSize({width, height});
    m_border->setContentSize({width, theme::dividerWidth});
    m_border->setPosition({0.f, 0.f});
    m_menu->setContentSize({width, height});

    // Pause and settings from the left.
    float middle = height / 2.f;
    float x = theme::topBarPadding + theme::topBarButton / 2.f;
    m_pause->setPosition({x, middle});
    x += theme::topBarButton + theme::topBarGap;
    m_settings->setPosition({x, middle});

    // From the right: the layers, then the controls.
    float right = width - theme::topBarPadding - LayerBar::width();
    m_layers->setPosition({right, (height - theme::layerBarHeight) / 2.f});
    right -= theme::topBarGroupGap;
    for (auto it = m_controls.rbegin(); it != m_controls.rend(); ++it) {
        auto button = *it;
        right -= button->getContentSize().width;
        button->setPosition({right, (height - theme::panelButtonHeight) / 2.f});
        right -= theme::topBarGap;
    }
}

void carbon::TopBar::refresh() {
    bool playtesting = m_bridge.isPlaytesting();
    auto stamp = m_bridge.selectionStamp();
    bool selected = stamp.single || stamp.count > 0;
    for (std::size_t i = 0; i < m_controls.size(); ++i) {
        bool shown = m_editor.isControlShown(kControls[i].control);
        m_controls[i]->setActive(shown);
        // A control opens on the selection; one that shows can always close.
        m_controls[i]->setEnabled(shown || (selected && !playtesting));
    }
    m_layers->refresh();
}

void carbon::TopBar::hover(CCPoint screenPoint) {
    bool inside = this->isVisible() && this->contains(screenPoint);
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto button : m_controls) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
}

void carbon::TopBar::clearHover() {
    for (auto button : m_controls) button->setHovered(false);
}

bool carbon::TopBar::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}
