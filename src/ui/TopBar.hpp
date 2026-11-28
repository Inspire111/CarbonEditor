#pragma once

#include <Geode/Geode.hpp>

#include <array>

namespace carbon {
    class CarbonEditor;
    class ContextMenu;
    class EditorBridge;
    class IconButton;
    class LayerBar;
    class TextButton;

    // The bar across the whole top of the screen, above the rail: pause, settings and the Tools and
    // View menus on the left, and on the right the four canvas controls (Transform, Warp, Rotate,
    // Scale, keys 1 to 4 by default) and the editor layer controls. Its owner feeds it hover.
    // Tools holds vanilla's Editor Commands; View the options of vanilla's View tab, as ticks.
    class TopBar : public cocos2d::CCNode {
    public:
        static TopBar* create(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu);

        // Lays it out across the top of a screen of this size, from `left` to the right edge.
        void layout(cocos2d::CCSize screen, float left);
        // Mirrors which control shows and what vanilla allows.
        void refresh();
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        bool contains(cocos2d::CCPoint screenPoint);
        // The layer controls, whose layer field InputRouter feeds presses and keys.
        LayerBar* layers() const { return m_layers; }

    private:
        enum Dropdown { Tools = 1, View = 2 };  // the context menu's owners

        TopBar(EditorBridge& bridge, CarbonEditor& editor, ContextMenu* menu);
        bool init() override;
        TextButton* addDropdown(char const* text, Dropdown dropdown);
        void openDropdown(Dropdown dropdown, TextButton* button);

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
        // The press on a dropdown's button closed its menu: the click leaves it closed.
        bool m_closedByPress = false;
        std::array<TextButton*, 4> m_controls{};  // in EditorControl's order
        LayerBar* m_layers = nullptr;
    };
}
