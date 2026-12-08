#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

namespace carbon {
    class EditorBridge;

    // What other mods add to the editor's tabs through Editor Tab API, which Carbon's hidden
    // vanilla UI would otherwise take away (PLAN.md, Phase 7): their own tabs, and the buttons they
    // add to vanilla's Edit, Delete and View tabs. The drawer shows each as a section after Saved.
    // Objects other mods add to vanilla's build tabs need nothing here: those tabs are vanilla's
    // create bars, which the catalog reads.
    //
    // This is the only place Carbon calls Editor Tab API. It is an optional dependency whose
    // functions are reached through Geode events, so without it there are no mod tabs.
    struct ModTabItem {
        int objectID = 0;  // an object to build (the tab's CreateMenuItem), or 0 for a button
        // The mod's own button, which stays where the mod put it (hidden with vanilla's UI) and
        // which the drawer presses. Null for an object.
        geode::Ref<cocos2d::CCMenuItem> button;
        std::string name;  // the button's name for its tooltip, from its node ID; "" if it has none
        bool operator==(ModTabItem const&) const = default;
    };

    struct ModTab {
        std::string key;     // unique among the drawer's sections: "tab:" and the tab's ID
        std::string title;   // the section's title: the mod's name, or vanilla's tab's
        std::string origin;  // where the buttons come from, for their tooltips
        std::vector<ModTabItem> items;  // in the tab's order
        bool operator==(ModTab const&) const = default;
    };

    // In the editor's mode order (Build, Edit, Delete, View, then modes other mods add), vanilla's
    // tabs first within a mode. Tabs with nothing Carbon can show are left out.
    std::vector<ModTab> readModTabs();

    // Presses a mod's button where it sits, as a click on it would (CCMenuItem::activate). A button
    // that is off does nothing.
    void pressModTabButton(cocos2d::CCMenuItem* button);

    // Whether another mod's canvas tool is on, such as one of Allium's brushes. These tools take
    // the editor's touches in their own hook on EditorUI::ccTouchBegan, which Editor Touch API
    // calls only for a touch Carbon lets through, so while one is on and nothing is armed, Carbon
    // lets left clicks on the canvas through to it.
    bool modToolHasCanvas(EditorBridge const& bridge);
}
