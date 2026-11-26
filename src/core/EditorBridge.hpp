#pragma once

#include <Geode/Geode.hpp>

#include <vector>

namespace carbon {
    // The only place Carbon calls vanilla editor functions (PLAN.md, Architecture rule 1), so a
    // signature change in a GD update touches this file only.
    //
    // "Touch" points are editor touch locations as Editor Touch API delivers them. "World" points
    // are positions in the level (the object layer).
    class EditorBridge {
    public:
        explicit EditorBridge(EditorUI* ui);

        // Coordinates
        cocos2d::CCPoint toWorld(cocos2d::CCPoint touchPoint) const;
        cocos2d::CCPoint toScreen(cocos2d::CCPoint worldPoint) const;

        // Hit testing. Returns only objects the player may select (not on a locked layer and
        // accepted by vanilla's canSelectObject), the one drawn on top first.
        std::vector<GameObject*> objectsAt(cocos2d::CCPoint worldPoint) const;
        std::vector<GameObject*> objectsInRect(cocos2d::CCRect const& worldRect) const;

        // Selection. Each change records one vanilla selection undo step, plays vanilla's
        // selection sound and refreshes the editor's buttons and info label.
        bool isSelected(GameObject* object) const;
        // The selected object when exactly one is selected, otherwise null.
        GameObject* soleSelection() const;
        void selectOnly(GameObject* object);
        void toggle(GameObject* object);
        void selectMany(std::vector<GameObject*> const& objects, bool additive);
        void deselectAll();

        // Camera
        void pan(cocos2d::CCPoint delta);
        // Called instead of vanilla's MB1 camera drag (see the .cpp).
        void suppressCameraDrag(cocos2d::CCTouch* touch);

        // Hands the touch to vanilla's rotate/scale/transform controls. True if one took it.
        bool beginTouchControls(cocos2d::CCTouch* touch);

        // Editor state
        bool isEditMode() const;
        void enterEditMode();
        bool isPlaytesting() const;

    private:
        bool isSelectable(GameObject* object) const;
        bool hasSelection() const;
        void refreshAfterSelectionChange();

        EditorUI* m_ui;
    };
}
