#include "ui/TopBar.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/ContextMenu.hpp"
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

    using Tool = carbon::EditorBridge::EditorTool;
    struct ToolSpec {
        Tool tool;
        char const* text;
        bool endsGroup;
    };
    // Vanilla's Editor Commands, grouped. Its own window lists them in another order.
    constexpr ToolSpec kTools[] = {
        {Tool::Regroup, "Regroup", false},
        {Tool::BuildHelper, "Build Helper", false},
        {Tool::CreateLoop, "Create Loop", false},
        {Tool::CreateGradient, "Create Gradient", false},
        {Tool::CreateExtras, "Create Extras", true},
        {Tool::AlignX, "Align X", false},
        {Tool::AlignY, "Align Y", false},
        {Tool::DistributeX, "Distribute X", false},
        {Tool::DistributeY, "Distribute Y", true},
        {Tool::SelectAll, "Select All", false},
        {Tool::SelectAllLeft, "Select All Left", false},
        {Tool::SelectAllRight, "Select All Right", true},
        {Tool::NewGroupX, "New Group X", false},
        {Tool::NewGroupY, "New Group Y", true},
        {Tool::CopyWithColor, "Copy + Color", false},
        {Tool::PasteWithColor, "Paste + Color", true},
        {Tool::UnlockLayers, "Unlock Layers", false},
        {Tool::ResetUnusedColors, "Reset Unused", false},
        {Tool::UncheckPortals, "Uncheck Portals", false},
    };

    struct ViewSpec {
        int tag;  // what vanilla's View tab button passes to toggleViewOption
        char const* text;
        bool endsGroup;
    };
    // Vanilla's View tab, named as its own "On" and "Off" notes name them. Object Info is left out:
    // Carbon hides that label.
    constexpr ViewSpec kViewOptions[] = {
        {9, "Preview Mode", false},
        {8, "Preview Animations", false},
        {7, "Preview Particles", false},
        {6, "Preview Shaders", false},
        {20, "Low Detail Mode", true},
        {11, "Show Hitboxes", false},
        {10, "Hide Invisible", false},
        {5, "Show Ground", false},
        {3, "Show Grid", false},
        {2, "Select Filter", false},
        {1, "Ignore Damage", true},
        {12, "Effect Lines", false},
        {13, "Duration Lines", false},
        {14, "Song Guidelines", false},
        {15, "BPM Lines", false},
        {-16, "Keyframe Lines", true},
        {17, "Local Markers", false},
        {18, "Global Markers", false},
        {19, "Marker Labels", true},
        {21, "Live Trace In", false},
        {22, "Live Trace Out", false},
    };
}

carbon::TopBar::TopBar(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu)
    : m_bridge(bridge), m_editor(editor), m_dropdownMenu(menu) {}

carbon::TopBar* carbon::TopBar::create(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu) {
    auto ret = new TopBar(bridge, editor, menu);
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
    m_tools = this->addDropdown("Tools", Tools);
    m_view = this->addDropdown("View", View);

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

carbon::TextButton* carbon::TopBar::addDropdown(char const* text, Dropdown dropdown) {
    // The click (on release) opens the menu; the button is the member it was stored in by then.
    auto button = TextButton::create(text, [this, dropdown] {
        this->openDropdown(dropdown, dropdown == Tools ? m_tools : m_view);
    });
    // InputRouter closes an open menu on any press outside it, before the button sees the press.
    // When that press closed this button's own menu, its click leaves the menu closed.
    button->setOnPress([this, dropdown] {
        m_closedByPress = m_dropdownMenu->closedThisFrame(dropdown);
    });
    m_menu->addChild(button);
    return button;
}

void carbon::TopBar::openDropdown(Dropdown dropdown, TextButton* button) {
    if (m_closedByPress) {
        m_closedByPress = false;
        return;
    }
    if (m_dropdownMenu->isOpenFor(dropdown)) {
        m_dropdownMenu->close();
        return;
    }
    std::vector<ContextMenu::Item> items;
    auto& bridge = m_bridge;
    if (dropdown == Tools) {
        for (auto const& spec : kTools) {
            auto tool = spec.tool;
            items.push_back({
                spec.text, "",
                [&bridge, tool] { return bridge.canRun(tool); },
                [&bridge, tool] { bridge.run(tool); },
                spec.endsGroup,
            });
        }
    }
    else {
        for (auto const& spec : kViewOptions) {
            int tag = spec.tag;
            ContextMenu::Item item{
                spec.text, "",
                [&bridge] { return !bridge.isPlaytesting(); },
                [&bridge, tag] { bridge.toggleViewOption(tag); },
                spec.endsGroup,
            };
            item.checked = [&bridge, tag] { return bridge.isViewOptionOn(tag); };
            item.keepsOpen = true;
            items.push_back(std::move(item));
        }
    }
    // Hanging from the button's bottom left corner.
    auto corner = button->convertToWorldSpace({0.f, 0.f});
    m_dropdownMenu->open(corner, std::move(items), true, dropdown);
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
    x += theme::topBarButton / 2.f + theme::topBarGroupGap;
    for (auto button : {m_tools, m_view}) {
        button->setPosition({x, (height - theme::panelButtonHeight) / 2.f});
        x += button->getContentSize().width + theme::topBarGap;
    }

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
    // A dropdown's button shows while its menu is open.
    m_tools->setActive(m_dropdownMenu->isOpenFor(Tools));
    m_view->setActive(m_dropdownMenu->isOpenFor(View));
    m_tools->setEnabled(!playtesting);
    m_view->setEnabled(!playtesting);
}

void carbon::TopBar::hover(CCPoint screenPoint) {
    bool inside = this->isVisible() && this->contains(screenPoint);
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto button : m_controls) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
    for (auto button : {m_tools, m_view}) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
    m_layers->setFieldHovered(inside && m_layers->fieldContains(screenPoint));
}

void carbon::TopBar::clearHover() {
    for (auto button : m_controls) button->setHovered(false);
    m_tools->setHovered(false);
    m_view->setHovered(false);
    m_layers->setFieldHovered(false);
}

bool carbon::TopBar::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}
