#include "core/ModTabs.hpp"

#include "core/EditorBridge.hpp"

#include <alphalaneous.editortab_api/API.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

using namespace geode::prelude;
namespace tabs = alpha::editor_tabs;

namespace {
    // Vanilla's tabs, by the IDs Editor Tab API gives them (read from its source): the build tabs
    // in the Build mode, and one tab each in the Edit, Delete and View modes. Carbon's own UI
    // replaces what vanilla puts in them, so only what other mods add to the last three is listed.
    // The View tab holds vanilla's 22 view buttons (setupViewMode moves vanilla's view menu in).
    constexpr std::array<std::string_view, 14> kVanillaBuildTabs{
        "block", "outline", "slope", "hazard", "3d", "portal", "monster",
        "pixel", "collectible", "icon", "deco", "sawblade", "trigger", "custom",
    };

    struct VanillaTab {
        std::string_view id;
        char const* title;
        char const* origin;
    };
    constexpr VanillaTab kEditTab{"edit", "Edit Tab", "Added to the Edit tab by another mod"};
    constexpr VanillaTab kDeleteTab{"delete", "Delete Tab", "Added to the Delete tab by another mod"};
    constexpr VanillaTab kViewTab{"view", "View Tab", "Added to the View tab by another mod"};

    // The buttons Editor Tab API puts in vanilla's Edit tab itself (populateEditButtons): vanilla's
    // transform buttons, which Carbon's own controls replace. They keep vanilla's tags, which
    // EditorUI::transformObjectCall reads, and the names Node IDs gives them.
    constexpr int kFirstTransformTag = 37;
    constexpr int kLastTransformTag = 47;
    constexpr std::array<std::string_view, 11> kTransformButtons{
        "flip-x-button", "flip-y-button", "rotate-cw-button", "rotate-ccw-button",
        "rotate-cw-45-button", "rotate-ccw-45-button", "rotate-free-button", "rotate-snap-button",
        "scale-button", "scale-xy-button", "warp-button",
    };

    // Other mods' tools that draw on the canvas, by the node each puts in the level's object layer
    // while it is on. Read from their source.
    constexpr std::array<std::string_view, 1> kCanvasTools{
        // Allium's brushes (line, curve, free, polygon, text): its BrushDrawer, from a brush toggle
        // in its tab until the toggle goes off (AlliumButtonBar::resetToggles removes it).
        "alk.allium/brush-drawer",
    };

    bool isTransformButton(CCNode* node) {
        int tag = node->getTag();
        if (tag >= kFirstTransformTag && tag <= kLastTransformTag) return true;
        std::string_view id(node->getID());
        return std::find(kTransformButtons.begin(), kTransformButtons.end(), id) != kTransformButtons.end();
    }

    // Whether code lives in GD's own executable rather than in a mod.
    bool isGameCode(std::uintptr_t address) {
        auto base = geode::base::get();
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(base);
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS const*>(base + dos->e_lfanew);
        return address >= base && address < base + nt->OptionalHeader.SizeOfImage;
    }

    // Whether a button calls one of GD's own handlers: vanilla's own buttons do (the View tab's
    // call EditorUI::onViewButton, which Editor Tab API moves there from vanilla's view menu, read
    // from the 2.2091 binary), while mods' buttons call into their own code or Geode's.
    bool callsGameCode(CCMenuItem* button) {
        // The selector's first bytes are its code address in the MSVC ABI.
        static_assert(sizeof(SEL_MenuHandler) >= sizeof(std::uintptr_t));
        std::uintptr_t address = 0;
        std::memcpy(&address, &button->m_pfnSelector, sizeof(address));
        return address != 0 && isGameCode(address);
    }

    // Vanilla's own buttons in its Edit, Delete and View tabs, which Carbon's own UI replaces. The
    // Edit tab's transform buttons are Editor Tab API's own copies, with handlers in its code.
    bool isVanillaButton(CCMenuItem* button, bool editTab) {
        return callsGameCode(button) || (editTab && isTransformButton(button));
    }

    // Vanilla's modes first, in the order its mode buttons show them.
    int modeRank(std::string_view mode) {
        if (mode == tabs::Build) return 0;
        if (mode == tabs::Edit) return 1;
        if (mode == tabs::Delete) return 2;
        if (mode == tabs::View) return 3;
        return 4;
    }

    // "pixel-art-tab" becomes "Pixel Art".
    std::string humanize(std::string_view name) {
        if (name.ends_with("-tab")) name.remove_suffix(4);
        std::string text;
        bool wordStart = true;
        for (char c : name) {
            if (c == '-' || c == '_' || c == '.' || c == ' ') {
                if (!text.empty() && text.back() != ' ') text.push_back(' ');
                wordStart = true;
                continue;
            }
            text.push_back(wordStart ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c);
            wordStart = false;
        }
        while (!text.empty() && text.back() == ' ') text.pop_back();
        return text;
    }

    // A button's name from the node ID its mod gave it: "pixel-art-button", or with the mod's
    // prefix ("some.mod/pixel-art-button"), becomes "Pixel Art". "" when it has none.
    std::string buttonName(CCNode* button) {
        std::string_view id(button->getID());
        auto slash = id.rfind('/');
        if (slash != std::string_view::npos) id.remove_prefix(slash + 1);
        for (std::string_view suffix : {std::string_view("-button"), std::string_view("-btn"), std::string_view("-toggle")}) {
            if (id.ends_with(suffix)) {
                id.remove_suffix(suffix.size());
                break;
            }
        }
        return humanize(id);
    }

    // The objects and buttons a tab holds. Saved objects (negative keys) have their own section,
    // and nodes that aren't menu items (labels, spacers) have nothing to press. In one of vanilla's
    // tabs, vanilla's own buttons are left out too.
    std::vector<carbon::ModTabItem> readItems(CCArray* items, VanillaTab const* vanilla) {
        std::vector<carbon::ModTabItem> result;
        if (!items) return result;
        for (auto node : CCArrayExt<CCNode*>(items)) {
            if (!node) continue;
            carbon::ModTabItem item;
            if (auto create = typeinfo_cast<CreateMenuItem*>(node)) {
                if (create->m_objectID <= 0) continue;
                item.objectID = create->m_objectID;
            }
            else if (auto button = typeinfo_cast<CCMenuItem*>(node)) {
                if (vanilla && isVanillaButton(button, vanilla == &kEditTab)) continue;
                item.button = button;
                item.name = buttonName(button);
            }
            else {
                continue;
            }
            result.push_back(std::move(item));
        }
        return result;
    }

    struct Found {
        int rank = 0;          // the mode's
        bool vanilla = false;  // one of vanilla's tabs, which come first in their mode
        std::size_t order = 0; // Editor Tab API's order within the mode
        std::string modID;     // the mod whose tab it is, "" for vanilla's
        std::string tabName;   // the tab's own name, for a mod with several
        carbon::ModTab tab;
    };
}

std::vector<carbon::ModTab> carbon::readModTabs() {
    std::vector<Found> found;
    // Empty when Editor Tab API isn't loaded (its functions answer through Geode events).
    auto all = tabs::getAllTabs();
    for (std::size_t i = 0; i < all.size(); ++i) {
        auto tab = all[i].get();
        if (!tab) continue;
        auto mode = tab->getMode();
        auto node = tab->getNode();
        if (!mode || !node) continue;

        std::string modeID(mode->getID());
        std::string tabID(tab->getID());
        Found entry;
        entry.rank = modeRank(modeID);
        entry.order = i;
        entry.tab.key = "tab:" + tabID;

        VanillaTab const* vanilla = nullptr;
        if (modeID == tabs::Build) {
            // Vanilla's build tabs are the catalog's.
            if (std::find(kVanillaBuildTabs.begin(), kVanillaBuildTabs.end(), tabID) != kVanillaBuildTabs.end()) continue;
        }
        else if (modeID == tabs::Edit && tabID == kEditTab.id) vanilla = &kEditTab;
        else if (modeID == tabs::Delete && tabID == kDeleteTab.id) vanilla = &kDeleteTab;
        else if (modeID == tabs::View && tabID == kViewTab.id) vanilla = &kViewTab;

        if (vanilla) {
            // These tabs hold some of vanilla's own buttons (the Edit tab's transform buttons, the
            // View tab's view buttons), which readItems leaves out, next to what mods add.
            entry.vanilla = true;
            entry.tab.title = vanilla->title;
            entry.tab.origin = vanilla->origin;
            entry.tab.items = readItems(node->getItems(), vanilla);
        }
        else {
            // A tab that holds its own UI instead of items can't become cells. Said once per tab,
            // since the drawer reads the tabs each time it opens.
            if (node->isItemless()) {
                static std::unordered_set<std::string> reported;
                if (reported.insert(tabID).second) {
                    log::info("Editor tab {} holds its own UI instead of items, so the drawer can't show it", tabID);
                }
                continue;
            }
            auto slash = tabID.find('/');
            if (slash != std::string::npos) {
                entry.modID = tabID.substr(0, slash);
                entry.tabName = humanize(std::string_view(tabID).substr(slash + 1));
            }
            else {
                entry.tabName = humanize(tabID);
            }
            entry.tab.items = readItems(node->getItems(), nullptr);
        }
        if (entry.tab.items.empty()) continue;
        found.push_back(std::move(entry));
    }

    std::stable_sort(found.begin(), found.end(), [](Found const& a, Found const& b) {
        if (a.rank != b.rank) return a.rank < b.rank;
        if (a.vanilla != b.vanilla) return a.vanilla;
        return a.order < b.order;
    });

    // A mod's tab is titled by the mod's name, with the tab's own name when the mod has several.
    std::unordered_map<std::string, int> tabsPerMod;
    for (auto const& entry : found) {
        if (!entry.vanilla && !entry.modID.empty()) ++tabsPerMod[entry.modID];
    }

    std::vector<ModTab> result;
    std::unordered_set<std::string> keys;
    for (auto& entry : found) {
        if (!entry.vanilla) {
            std::string modName;
            if (!entry.modID.empty()) {
                auto mod = Loader::get()->getLoadedMod(entry.modID);
                modName = mod ? std::string(mod->getName()) : humanize(entry.modID);
            }
            if (modName.empty()) {
                entry.tab.title = entry.tabName;
            }
            else {
                bool several = tabsPerMod[entry.modID] > 1 && !entry.tabName.empty();
                entry.tab.title = several ? fmt::format("{} · {}", modName, entry.tabName) : modName;
            }
            entry.tab.origin = modName.empty() ? "From another mod's editor tab" : fmt::format("From {}", modName);
        }
        // Tab IDs are unique within a mode; the same ID in two modes gets its mode's rank too.
        if (!keys.insert(entry.tab.key).second) {
            entry.tab.key += fmt::format("#{}", entry.rank);
            keys.insert(entry.tab.key);
        }
        result.push_back(std::move(entry.tab));
    }
    return result;
}

void carbon::pressModTabButton(CCMenuItem* button) {
    // Not "is it in the editor": a tab may keep the buttons of pages it isn't showing out of the
    // node tree, and those still work when pressed.
    if (!button || !button->isEnabled()) return;
    button->activate();
}

bool carbon::modToolHasCanvas(EditorBridge const& bridge) {
    return std::any_of(kCanvasTools.begin(), kCanvasTools.end(), [&bridge](std::string_view id) {
        return bridge.objectLayerHasChild(id);
    });
}
