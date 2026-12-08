#include "ui/Shell.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/LeftRail.hpp"
#include "ui/TopBar.hpp"
#include "ui/drawer/Drawer.hpp"
#include "ui/panel/Panel.hpp"
#include "ui/select/SelectWindow.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

using namespace geode::prelude;

namespace {
    // Every vanilla node Carbon hides, by Node IDs (Phase 0 findings list EditorUI's children).
    // Build tab bars are matched separately, since Editor Tab API rebuilds them.
    constexpr std::array<std::string_view, 22> kHiddenNodes{
        "object-info-label",
        "background-sprite",
        "position-slider",
        "zoom-menu",
        "spacer-line-left",
        "spacer-line-right",
        "layer-locked-sprite",
        "toolbar-categories-menu",
        "toolbar-toggles-menu",
        "undo-menu",
        "playback-menu",
        "playtest-menu",
        "link-menu",
        "delete-category-menu",
        "zoom-label",
        "dpad-move-node",
        "settings-menu",
        "show-ui-menu",
        "layer-menu",
        "editor-buttons-menu",
        "lock-layer-menu",
        "build-tabs-menu",
    };

    constexpr std::string_view kTabBarSuffix = "-tab-bar";
    constexpr std::string_view kCarbonPrefix = GEODE_MOD_ID "/";

    // Above vanilla's canvas overlays, below Carbon's marquee. The drawer slides over the rail's
    // corner, and the context menu opens over everything else of Carbon's. The panel sits with
    // the rail.
    constexpr int kRailZOrder = 50;
    // Above the panel, whose contents scroll up under it.
    constexpr int kTopBarZOrder = 52;
    constexpr int kDrawerZOrder = 55;
    // The Select window floats above the panel and the drawer, below the context menu.
    constexpr int kSelectWindowZOrder = 58;
    constexpr int kContextMenuZOrder = 60;
}

carbon::Shell::Shell(EditorUI* ui, EditorBridge& bridge, CarbonEditor& editor)
    : m_ui(ui), m_bridge(bridge), m_editor(editor) {}

carbon::Shell* carbon::Shell::create(EditorUI* ui, EditorBridge& bridge, CarbonEditor& editor) {
    auto ret = new Shell(ui, bridge, editor);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::Shell::init() {
    if (!CCNode::init()) return false;

    this->setID("shell"_spr);

    m_vanillaUI = CCNode::create();
    m_vanillaUI->setID("vanilla-ui"_spr);
    m_vanillaUI->setVisible(false);
    m_ui->addChild(m_vanillaUI);

    m_rail = LeftRail::create(m_bridge, [this] { this->setUIHidden(!m_uiHidden); });
    m_rail->setID("left-rail"_spr);
    this->addChild(m_rail, kRailZOrder);

    // The top bar's Tools and View menus open in the context menu, so that comes first.
    m_contextMenu = ContextMenu::create(m_bridge);
    m_contextMenu->setID("context-menu"_spr);
    this->addChild(m_contextMenu, kContextMenuZOrder);

    m_topBar = TopBar::create(m_bridge, m_editor, m_contextMenu);
    m_topBar->setID("top-bar"_spr);
    this->addChild(m_topBar, kTopBarZOrder);

    m_panel = Panel::create(m_bridge, m_editor.unifiedColors());
    m_panel->setID("settings-panel"_spr);
    this->addChild(m_panel, kRailZOrder);

    m_drawer = Drawer::create(m_bridge, m_editor);
    m_drawer->setID("drawer"_spr);
    this->addChild(m_drawer, kDrawerZOrder);

    m_selectWindow = SelectWindow::create(m_bridge, m_editor);
    m_selectWindow->setID("select-window"_spr);
    this->addChild(m_selectWindow, kSelectWindowZOrder);
    m_topBar->setSelectWindow(m_selectWindow);
    // What floats above takes the presses there: the window over the panel and the drawer, and the
    // context menu over the window.
    auto window = m_selectWindow;
    auto menu = m_contextMenu;
    m_panel->setCoveredBy([window](CCPoint point) { return window->contains(point); });
    m_drawer->setCoveredBy([window](CCPoint point) { return window->contains(point); });
    m_selectWindow->setCoveredBy([menu](CCPoint point) { return menu->contains(point); });
    m_selectWindow->setFramingArea([this](CCSize content) { return this->framingArea(content); });

    // Vanilla's UI is hidden from the first frame on, once every mod's EditorUI::init hook has run.
    this->layout(CCDirector::get()->getWinSize());
    this->scheduleUpdate();
    return true;
}

bool carbon::Shell::shouldHide(CCNode* node) const {
    std::string_view id(node->getID());
    if (id.starts_with(kCarbonPrefix)) return false;
    if (id.ends_with(kTabBarSuffix)) return true;
    if (typeinfo_cast<EditButtonBar*>(node)) return true;
    return std::find(kHiddenNodes.begin(), kHiddenNodes.end(), id) != kHiddenNodes.end();
}

void carbon::Shell::hideVanillaUI() {
    std::vector<CCNode*> toHide;
    for (auto child : CCArrayExt<CCNode*>(m_ui->getChildren())) {
        if (child == m_vanillaUI) continue;
        if (this->shouldHide(child)) {
            toHide.push_back(child);
        }
        else if (m_reportedNodes.insert(child).second) {
            // Log each node Carbon leaves alone once, so the hide table is easy to audit.
            std::string_view id(child->getID());
            if (!id.starts_with(kCarbonPrefix) && !typeinfo_cast<FLAlertLayer*>(child)) {
                log::debug("Leaving editor node visible: {} ({})", id.empty() ? "no ID" : id, getObjectName(child));
            }
        }
    }

    for (auto node : toHide) {
        // Keep the node alive and its actions running while it changes parent. The container has
        // no transform, so the node stays where it was.
        node->retain();
        node->removeFromParentAndCleanup(false);
        m_vanillaUI->addChild(node, node->getZOrder());
        node->release();
    }
}

void carbon::Shell::layout(CCSize screen) {
    m_screen = screen;
    m_rail->layout(screen);
    m_topBar->layout(screen, 0.f);
    m_panel->layout(screen, theme::topBarHeight);
    m_selectWindow->layout(screen);
    this->layoutBesidePanel();
    this->updateCanvas();
    // Its screen position no longer matches the point it was opened at.
    m_contextMenu->close();
}

void carbon::Shell::layoutBesidePanel() {
    // The drawer and the context menu keep clear of the panel while it shows at all. The drawer
    // narrows as the panel starts sliding in and widens once it is gone, so they never overlap.
    m_panelReserved = m_panel->isVisible() ? theme::panelWidth : 0.f;
    m_drawer->layout(m_screen, theme::railWidth, m_panelReserved);
    m_contextMenu->setArea({0.f, 0.f, std::max(0.f, m_screen.width - m_panelReserved), std::max(0.f, m_screen.height - theme::topBarHeight)});
}

void carbon::Shell::updateCanvas() {
    // With the UI hidden the level gets the whole screen.
    if (m_uiHidden) {
        m_canvas = {0.f, 0.f, m_screen.width, m_screen.height};
        return;
    }
    // The top bar covers the top of the canvas, the drawer the bottom while it is open, and the
    // panel the right side while something is selected.
    float bottom = m_drawer->coveredHeight();
    float width = std::max(0.f, m_screen.width - theme::railWidth - m_panel->coveredWidth());
    m_canvas = {theme::railWidth, bottom, width, std::max(0.f, m_screen.height - theme::topBarHeight - bottom)};
}

CCRect carbon::Shell::framingArea(CCSize content) {
    // The canvas once the panel shows and the drawer is where it is heading.
    float bottom = m_drawer->isOpen() ? theme::drawerHeight : 0.f;
    CCRect canvas{
        theme::railWidth, bottom,
        std::max(0.f, m_screen.width - theme::railWidth - theme::panelWidth),
        std::max(0.f, m_screen.height - theme::topBarHeight - bottom),
    };

    // The sides of the Select window, where it covers the canvas: left, right, below and above it.
    std::vector<CCRect> areas;
    if (m_selectWindow->isVisible()) {
        auto window = m_selectWindow->boundingBox();
        if (window.intersectsRect(canvas)) {
            areas = {
                {canvas.getMinX(), canvas.getMinY(), window.getMinX() - canvas.getMinX(), canvas.size.height},
                {window.getMaxX(), canvas.getMinY(), canvas.getMaxX() - window.getMaxX(), canvas.size.height},
                {canvas.getMinX(), canvas.getMinY(), canvas.size.width, window.getMinY() - canvas.getMinY()},
                {canvas.getMinX(), window.getMaxY(), canvas.size.width, canvas.getMaxY() - window.getMaxY()},
            };
            std::erase_if(areas, [](CCRect const& area) {
                return area.size.width < theme::framingMinSide || area.size.height < theme::framingMinSide;
            });
        }
    }
    if (areas.empty()) areas.push_back(canvas);

    // The side that could show the shape largest.
    auto fit = [&content](CCRect const& area) {
        return std::min(area.size.width / std::max(content.width, 1.f), area.size.height / std::max(content.height, 1.f));
    };
    auto best = *std::max_element(areas.begin(), areas.end(), [&fit](CCRect const& a, CCRect const& b) {
        return fit(a) < fit(b);
    });
    float margin = std::min({theme::framingMargin, best.size.width / 4.f, best.size.height / 4.f});
    return {best.getMinX() + margin, best.getMinY() + margin, best.size.width - 2 * margin, best.size.height - 2 * margin};
}

void carbon::Shell::setUIHidden(bool hidden) {
    // Hides Carbon's UI but the rail's toggle button, to see the level alone. The drawer steps
    // aside as for a playtest, keeping the armed object, and the panel drops a field being typed in.
    m_uiHidden = hidden;
    m_rail->setUIHidden(hidden);
    m_topBar->setVisible(!hidden);
    m_topBar->clearHover();
    m_panel->setAway(hidden);
    m_drawer->setAway(hidden);
    m_selectWindow->setUIHidden(hidden);
    if (hidden) {
        m_panel->cancelEdit();
        m_contextMenu->close();
    }
    this->updateCanvas();
}

void carbon::Shell::update(float dt) {
    this->hideVanillaUI();
    m_bridge.removeToolbarStrip();
    m_bridge.updateCamera(dt);
    // Channels 1 to 4 go back before anything draws with them.
    m_editor.unifiedColors().enforce();

    // The screen size in points changes with the window's aspect ratio.
    auto screen = CCDirector::get()->getWinSize();
    if (screen.width != m_screen.width || screen.height != m_screen.height) {
        this->layout(screen);
    }

    m_rail->refresh();
    m_topBar->refresh(dt);
    m_contextMenu->refresh();
    m_drawer->refresh(dt);
    m_panel->refresh(dt);
    m_selectWindow->refresh(dt);
    if ((m_panel->isVisible() ? theme::panelWidth : 0.f) != m_panelReserved) this->layoutBesidePanel();
    this->updateCanvas();
}

bool carbon::Shell::contains(CCPoint screenPoint) const {
    return m_rail->contains(screenPoint)
        || m_topBar->contains(screenPoint)
        || m_contextMenu->contains(screenPoint)
        || m_selectWindow->contains(screenPoint)
        || m_drawer->contains(screenPoint)
        || m_panel->contains(screenPoint);
}
