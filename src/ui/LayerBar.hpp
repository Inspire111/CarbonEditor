#pragma once

#include <Geode/Geode.hpp>

namespace carbon {
    class EditorBridge;
    class IconButton;
    class NumberField;

    // Editor layer controls, at the right end of the top bar: previous, the current layer, next,
    // lock, and all layers. The current layer is a number field: a click on it starts typing, and
    // Enter (or clicking elsewhere) goes to the layer typed. It shows "All" while every layer
    // shows. Like the panel's fields it takes no clicks itself: InputRouter routes them.
    class LayerBar : public cocos2d::CCNode {
    public:
        static LayerBar* create(EditorBridge& bridge);

        static float width();
        void refresh();

        bool fieldContains(cocos2d::CCPoint screenPoint);
        void setFieldHovered(bool hovered);
        void editLayer();
        bool isEditing() const;
        void confirmEdit();
        void cancelEdit();
        void stepEdit(int delta);

    private:
        explicit LayerBar(EditorBridge& bridge);
        bool init() override;

        EditorBridge& m_bridge;
        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        NumberField* m_field = nullptr;

        IconButton* m_prev = nullptr;
        IconButton* m_next = nullptr;
        IconButton* m_lock = nullptr;
        IconButton* m_all = nullptr;
    };
}
