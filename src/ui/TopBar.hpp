#pragma once

#include "ui/ContextMenu.hpp"

#include <Geode/Geode.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace carbon {
    class CarbonEditor;
    class EditorBridge;
    class IconButton;
    class LayerBar;
    class SelectWindow;
    class TextButton;
    class Tooltip;

    // The bar across the whole top of the screen, above the rail: pause, settings, the Tools and
    // View menus and the Select button on the left, and on the right the four canvas controls
    // (Transform, Warp, Rotate, Scale, keys 1 to 4 by default) and the editor layer controls. Its
    // owner feeds it hover. Tools holds vanilla's Editor Commands; View the options of vanilla's
    // View tab, as ticks, then vanilla's Find Object, Grid Settings and Move Step windows. Select
    // opens and closes the Select window, and the saved queries follow it by name (part 3): a click
    // runs one, Shift-click adds what it finds to the selection, and a right click offers Delete,
    // Copy code and Edit code. Those that don't fit go into a "+N" dropdown.
    class TopBar : public cocos2d::CCNode {
    public:
        static TopBar* create(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu);

        // Lays it out across the top of a screen of this size, from `left` to the right edge.
        void layout(cocos2d::CCSize screen, float left);
        // Mirrors which control shows and what vanilla allows, follows the saved queries, and
        // times the note a saved query leaves when it runs.
        void refresh(float dt);
        // Whether Shift was held when the left button last went down, which InputRouter tells it
        // before the click: Shift-clicking a saved query adds what it finds.
        void notePress(bool shift) { m_pressShift = shift; }
        // The rows of the right-click menu at a screen point (a saved query's), or none.
        std::vector<ContextMenu::Item> menuItemsAt(cocos2d::CCPoint screenPoint);
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        bool contains(cocos2d::CCPoint screenPoint);
        // The layer controls, whose layer field InputRouter feeds presses and keys.
        LayerBar* layers() const { return m_layers; }
        // The window the Select button opens, made after the bar.
        void setSelectWindow(SelectWindow* window) { m_selectWindow = window; }

    private:
        enum Dropdown { Tools = 1, View = 2, Saved = 3 };  // the context menu's owners

        TopBar(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu);
        bool init() override;
        TextButton* addDropdown(char const* text, Dropdown dropdown);
        void openDropdown(Dropdown dropdown, TextButton* button);

        // The saved queries: a button each, remade when they change, and the "+N" dropdown of
        // those that don't fit.
        void rebuildSaved();
        void layoutSaved(float from, float to);
        void openSavedDropdown();
        void runSaved(std::size_t index, cocos2d::CCNode* from);
        // Delete, Copy code and Edit code, for one saved query.
        std::vector<ContextMenu::Item> savedMenu(std::size_t index);
        void showNote(std::string const& text, cocos2d::CCNode* under);

        EditorBridge& m_bridge;
        CarbonEditor& m_editor;
        ContextMenu* m_dropdownMenu;  // the shell's context menu, a sibling of this bar
        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_border = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        IconButton* m_pause = nullptr;
        IconButton* m_settings = nullptr;
        TextButton* m_tools = nullptr;
        TextButton* m_view = nullptr;
        TextButton* m_select = nullptr;
        SelectWindow* m_selectWindow = nullptr;  // a sibling of this bar in the shell
        struct SavedButton {
            TextButton* button;
            std::size_t index;  // into savedQueries::all()
        };
        std::vector<SavedButton> m_savedButtons;
        TextButton* m_moreButton = nullptr;  // "+N", while some don't fit
        std::vector<std::size_t> m_hiddenSaved;  // the indices the dropdown lists
        unsigned m_savedGeneration = ~0u;
        float m_savedFrom = 0.f;  // the room the saved queries have, from the last layout
        float m_savedTo = 0.f;
        bool m_pressShift = false;
        Tooltip* m_note = nullptr;
        float m_noteTime = 0.f;  // seconds the note still shows
        // The press on a dropdown's button closed its menu: the click leaves it closed.
        bool m_closedByPress = false;
        std::array<TextButton*, 4> m_controls{};  // in EditorControl's order
        LayerBar* m_layers = nullptr;
    };
}
