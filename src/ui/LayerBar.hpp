#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

namespace carbon {
    class EditorBridge;
    class IconButton;

    // Editor layer controls, at the right end of the top bar: previous, current layer, next, lock,
    // and all layers.
    class LayerBar : public cocos2d::CCNode {
    public:
        static LayerBar* create(EditorBridge& bridge);

        static float width();
        void refresh();

    private:
        explicit LayerBar(EditorBridge& bridge);
        bool init() override;

        EditorBridge& m_bridge;
        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        geode::Label* m_label = nullptr;
        std::string m_labelText;

        IconButton* m_prev = nullptr;
        IconButton* m_next = nullptr;
        IconButton* m_lock = nullptr;
        IconButton* m_all = nullptr;
    };
}
