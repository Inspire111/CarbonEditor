#pragma once

#include <Geode/Geode.hpp>

#include <array>

namespace carbon {
    class CarbonEditor;
    class EditorBridge;
    class IconButton;
    class LayerBar;
    class TextButton;

    // The bar across the whole top of the screen, above the rail: pause and settings on the left, and
    // on the right the four canvas controls (Transform, Warp, Rotate, Scale, keys 1 to 4 by
    // default) and the editor layer controls. Its owner feeds it hover.
    class TopBar : public cocos2d::CCNode {
    public:
        static TopBar* create(EditorBridge& bridge, CarbonEditor& editor);

        // Lays it out across the top of a screen of this size, from `left` to the right edge.
        void layout(cocos2d::CCSize screen, float left);
        // Mirrors which control shows and what vanilla allows.
        void refresh();
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        bool contains(cocos2d::CCPoint screenPoint);

    private:
        TopBar(EditorBridge& bridge, CarbonEditor& editor);
        bool init() override;

        EditorBridge& m_bridge;
        CarbonEditor& m_editor;
        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_border = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        IconButton* m_pause = nullptr;
        IconButton* m_settings = nullptr;
        std::array<TextButton*, 4> m_controls{};  // in EditorControl's order
        LayerBar* m_layers = nullptr;
    };
}
