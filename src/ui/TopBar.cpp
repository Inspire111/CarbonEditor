#include "ui/TopBar.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/ContextMenu.hpp"
#include "data/SavedQueries.hpp"
#include "ui/LayerBar.hpp"
#include "ui/select/SelectWindow.hpp"
#include "ui/widgets/IconButton.hpp"
#include "ui/widgets/TextButton.hpp"
#include "ui/widgets/Tooltip.hpp"

using namespace geode::prelude;

namespace {
    // A saved query's button shows this many characters of its name at most, then an ellipsis.
    constexpr std::size_t kShownNameLength = 18;
    // How long the note a saved query leaves under its button stays, in seconds.
    constexpr float kNoteDuration = 2.5f;

    std::string shownName(std::string const& name) {
        // Characters, not bytes: a UTF-8 character's later bytes start with the bits 10.
        std::size_t characters = 0;
        for (std::size_t i = 0; i < name.size(); ++i) {
            if ((static_cast<unsigned char>(name[i]) & 0xC0) == 0x80) continue;
            if (characters == kShownNameLength) return name.substr(0, i) + "\xE2\x80\xA6";
            ++characters;
        }
        return name;
    }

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
        {22, "Live Trace Out", true},
    };

    using Window = carbon::EditorBridge::EditorWindow;
    struct WindowSpec {
        Window window;
        char const* text;
    };
    // Vanilla's editor windows, which open from buttons Carbon hides. Each shows a tick while it is
    // open. Editor Commands is left out: the Tools menu holds its commands.
    constexpr WindowSpec kWindows[] = {
        {Window::FindObject, "Find Object"},
        {Window::GridSettings, "Grid Settings"},
        {Window::MoveStep, "Move Step"},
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
    m_pause = IconButton::create(Icon::Leave, theme::topBarButton, [&bridge] { bridge.openPauseMenu(); });
    m_settings = IconButton::create(Icon::Settings, theme::topBarButton, [&bridge] { bridge.openSettings(); });
    m_menu->addChild(m_pause);
    m_menu->addChild(m_settings);
    m_tools = this->addDropdown("Tools", Tools);
    m_view = this->addDropdown("View", View);
    m_select = TextButton::create("Select", [this] {
        if (m_selectWindow) m_selectWindow->toggle();
    });
    m_menu->addChild(m_select);

    auto& editor = m_editor;
    for (std::size_t i = 0; i < m_controls.size(); ++i) {
        auto control = kControls[i].control;
        m_controls[i] = TextButton::create(kControls[i].text, [&editor, control] { editor.toggleControl(control); });
        m_menu->addChild(m_controls[i]);
    }

    m_layers = LayerBar::create(m_bridge);
    m_layers->setID("layer-bar"_spr);
    this->addChild(m_layers);

    m_note = Tooltip::create();
    m_note->hide();
    this->addChild(m_note, 10);
    return true;
}

void carbon::TopBar::rebuildSaved() {
    for (auto const& saved : m_savedButtons) m_menu->removeChild(saved.button, true);
    m_savedButtons.clear();
    auto const& queries = savedQueries::all();
    for (std::size_t i = 0; i < queries.size(); ++i) {
        // The button runs the query with the index it had when the buttons were made, which they
        // are again on every change.
        auto button = TextButton::create(shownName(queries[i].name), [this, i] {
            for (auto const& saved : m_savedButtons) {
                if (saved.index == i) this->runSaved(i, saved.button);
            }
        });
        m_menu->addChild(button);
        m_savedButtons.push_back({button, i});
    }
    m_savedGeneration = savedQueries::generation();
}

void carbon::TopBar::layoutSaved(float from, float to) {
    if (m_moreButton) {
        m_menu->removeChild(m_moreButton, true);
        m_moreButton = nullptr;
    }
    m_hiddenSaved.clear();
    float y = (theme::topBarHeight - theme::panelButtonHeight) / 2.f;
    float room = std::max(0.f, to - from);
    float all = 0.f;
    for (auto const& saved : m_savedButtons) all += saved.button->getContentSize().width + theme::topBarGap;

    // All of them, or as many as fit beside a "+N" button for the rest.
    float x = from;
    float limit = to;
    if (all > room + theme::topBarGap) {
        auto sample = TextButton::create("+99", [] {});
        limit = to - sample->getContentSize().width - theme::topBarGap;
    }
    for (auto const& saved : m_savedButtons) {
        float width = saved.button->getContentSize().width;
        bool fits = m_hiddenSaved.empty() && x + width <= limit;
        saved.button->setVisible(fits);
        if (!fits) {
            m_hiddenSaved.push_back(saved.index);
            continue;
        }
        saved.button->setPosition({x, y});
        x += width + theme::topBarGap;
    }
    if (m_hiddenSaved.empty()) return;

    m_moreButton = TextButton::create(fmt::format("+{}", m_hiddenSaved.size()), [this] { this->openSavedDropdown(); });
    m_moreButton->setOnPress([this] { m_closedByPress = m_dropdownMenu->closedThisFrame(Saved); });
    m_moreButton->setPosition({x, y});
    m_menu->addChild(m_moreButton);
}

void carbon::TopBar::openSavedDropdown() {
    if (m_closedByPress) {
        m_closedByPress = false;
        return;
    }
    if (m_dropdownMenu->isOpenFor(Saved)) {
        m_dropdownMenu->close();
        return;
    }
    auto const& queries = savedQueries::all();
    std::vector<ContextMenu::Item> items;
    auto& bridge = m_bridge;
    for (auto index : m_hiddenSaved) {
        if (index >= queries.size()) continue;
        ContextMenu::Item item{
            queries[index].name, "",
            [&bridge] { return !bridge.isPlaytesting(); },
            [this, index] { this->runSaved(index, m_moreButton); },
            false,
        };
        item.rightClick = [this, index] { return this->savedMenu(index); };
        items.push_back(std::move(item));
    }
    if (!m_moreButton || items.empty()) return;
    auto corner = m_moreButton->convertToWorldSpace({0.f, 0.f});
    m_dropdownMenu->open(corner, std::move(items), true, Saved);
}

void carbon::TopBar::runSaved(std::size_t index, CCNode* from) {
    if (!m_selectWindow) return;
    bool failed = false;
    // Shift-click adds what it finds to the selection; a click replaces the selection.
    auto status = m_selectWindow->runSaved(index, m_pressShift, &failed);
    if (!status.empty()) this->showNote(status, from);
}

std::vector<carbon::ContextMenu::Item> carbon::TopBar::savedMenu(std::size_t index) {
    auto const& queries = savedQueries::all();
    if (index >= queries.size()) return {};
    auto name = queries[index].name;
    auto window = m_selectWindow;
    std::vector<ContextMenu::Item> items;
    items.push_back({
        "Edit code", "", nullptr,
        [window, index] { if (window) window->editSaved(index); },
        false,
    });
    items.push_back({
        "Copy code", "", nullptr,
        [index] {
            auto const& all = savedQueries::all();
            if (index < all.size()) clipboard::write(all[index].code);
        },
        true,
    });
    items.push_back({
        fmt::format("Delete \"{}\"", shownName(name)), "", nullptr,
        [index] { savedQueries::remove(index); },
        false,
    });
    return items;
}

std::vector<carbon::ContextMenu::Item> carbon::TopBar::menuItemsAt(CCPoint screenPoint) {
    if (!this->contains(screenPoint)) return {};
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto const& saved : m_savedButtons) {
        if (saved.button->isVisible() && saved.button->boundingBox().containsPoint(local)) return this->savedMenu(saved.index);
    }
    return {};
}

void carbon::TopBar::showNote(std::string const& text, CCNode* under) {
    if (!under) return;
    m_note->setText(text, {});
    auto size = under->getContentSize();
    auto origin = under->convertToWorldSpace({0.f, 0.f});
    m_note->showAt({origin.x, origin.y, size.width, size.height});
    m_noteTime = kNoteDuration;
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
        // A window opens over the menu (windows draw above Carbon's UI); the menu closes on the
        // next press outside it, as always.
        for (auto const& spec : kWindows) {
            auto window = spec.window;
            ContextMenu::Item item{
                spec.text, "",
                [&bridge] { return !bridge.isPlaytesting(); },
                [&bridge, window] { bridge.toggleWindow(window); },
                false,
            };
            item.checked = [&bridge, window] { return bridge.isWindowOpen(window); };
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
    for (auto button : {m_tools, m_view, m_select}) {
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

    // The saved queries between Select and the controls.
    m_savedFrom = x - theme::topBarGap + theme::topBarGroupGap;
    m_savedTo = right + theme::topBarGap - theme::topBarGroupGap;
    if (m_savedGeneration != savedQueries::generation()) this->rebuildSaved();
    this->layoutSaved(m_savedFrom, m_savedTo);
    m_note->hide();
}

void carbon::TopBar::refresh(float dt) {
    if (m_savedGeneration != savedQueries::generation()) {
        m_dropdownMenu->close();
        this->rebuildSaved();
        this->layoutSaved(m_savedFrom, m_savedTo);
    }
    if (m_noteTime > 0.f) {
        m_noteTime -= dt;
        if (m_noteTime <= 0.f) m_note->hide();
    }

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
    // Select shows while its window is open; during a playtest the window steps aside.
    m_select->setActive(m_selectWindow && m_selectWindow->isOpen());
    m_select->setEnabled(!playtesting);
    // The canvas is the playtest's, so saved queries wait.
    for (auto const& saved : m_savedButtons) saved.button->setEnabled(!playtesting);
    if (m_moreButton) {
        m_moreButton->setEnabled(!playtesting);
        m_moreButton->setActive(m_dropdownMenu->isOpenFor(Saved));
    }
}

void carbon::TopBar::hover(CCPoint screenPoint) {
    bool inside = this->isVisible() && this->contains(screenPoint);
    auto local = m_menu->convertToNodeSpace(screenPoint);
    for (auto button : m_controls) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
    for (auto button : {m_tools, m_view, m_select}) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
    for (auto const& saved : m_savedButtons) {
        saved.button->setHovered(inside && saved.button->isVisible() && saved.button->boundingBox().containsPoint(local));
    }
    if (m_moreButton) m_moreButton->setHovered(inside && m_moreButton->boundingBox().containsPoint(local));
    m_layers->setFieldHovered(inside && m_layers->fieldContains(screenPoint));
}

void carbon::TopBar::clearHover() {
    for (auto button : m_controls) button->setHovered(false);
    m_tools->setHovered(false);
    m_view->setHovered(false);
    m_select->setHovered(false);
    for (auto const& saved : m_savedButtons) saved.button->setHovered(false);
    if (m_moreButton) m_moreButton->setHovered(false);
    m_layers->setFieldHovered(false);
}

bool carbon::TopBar::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}
