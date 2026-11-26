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
        ~EditorBridge();

        EditorBridge(EditorBridge const&) = delete;
        EditorBridge& operator=(EditorBridge const&) = delete;

        // Coordinates
        cocos2d::CCPoint toWorld(cocos2d::CCPoint touchPoint) const;
        cocos2d::CCPoint toScreen(cocos2d::CCPoint worldPoint) const;
        // A point on the screen (the mouse, not rotated with the camera) in the level.
        cocos2d::CCPoint screenToWorld(cocos2d::CCPoint screenPoint) const;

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

        // Identifies the current selection cheaply, to notice when it changes.
        struct SelectionStamp {
            GameObject* single = nullptr;
            unsigned count = 0;
            GameObject* first = nullptr;
            GameObject* last = nullptr;
            bool operator==(SelectionStamp const&) const = default;
        };
        SelectionStamp selectionStamp() const;

        // The edit actions the context menu offers. Each runs vanilla's own handler, so undo,
        // sounds and GD's own rules stay vanilla.
        enum class EditAction {
            Deselect,
            GoToLayer,
            Copy,
            Paste,
            Duplicate,
            CopyValues,
            PasteState,
            PasteColor,
        };
        // Whether the action would do anything now, by the rules vanilla's handlers check.
        bool canRun(EditAction action) const;
        // worldPoint is only used by Paste, which centers the pasted objects there.
        void run(EditAction action, cocos2d::CCPoint worldPoint);
        // The action's first keyboard keybind in GD's keybind settings, or "" if it has none.
        std::string shortcutFor(EditAction action) const;

        // Camera
        void pan(cocos2d::CCPoint delta);
        // Called instead of vanilla's MB1 camera drag (see the .cpp).
        void suppressCameraDrag(cocos2d::CCTouch* touch);

        // Hands the touch to vanilla's rotate/scale/transform controls. True if one took it.
        bool beginTouchControls(cocos2d::CCTouch* touch);

        // The armed drawer item (PLAN.md, Architecture rule 3): vanilla in Build mode with that
        // object selected for building. It is read from vanilla every time, so Carbon never keeps a
        // copy that could disagree with what a click places. 0 when nothing is armed.
        int armedObjectID() const;
        void arm(int objectID);
        void disarm();

        // Placing the armed object. A stroke is one press of the left button. Each placeAt runs
        // vanilla's own click placement (grid snapping, one object per cell, sounds and its alerts),
        // and endStroke merges the undo steps the stroke recorded into one.
        void beginStroke();
        // Touch point, as for toWorld. False when vanilla opened an alert instead of placing (a
        // locked layer, the object limit), so the stroke stops rather than open one per cell.
        bool placeAt(cocos2d::CCPoint touchPoint);
        void endStroke();
        // The editor grid's cell size, in level units.
        float gridSize() const;

        // The object's icon as vanilla draws it on its build-tab button, over the button background
        // BuildTab lists for it (0 for the usual one). Saved objects (negative IDs) work too, and
        // need no background. Null if vanilla can't make a button for the ID.
        cocos2d::CCNode* createObjectIcon(int objectID, int background) const;

        // Whether keyboard input goes to the editor itself, so no popup is open over it.
        bool isFrontmost() const;

        // Editor state
        bool isEditMode() const;
        void enterEditMode();
        bool isPlaytesting() const;      // playing or paused
        bool isPlaytestRunning() const;  // playing, not paused
        bool isMusicPlaying() const;
        bool areLinkControlsOn() const;  // vanilla's link quick toggle
        std::string currentLayerLabel() const;
        bool isCurrentLayerLocked() const;

        // Vanilla's hidden buttons. Carbon's own buttons press these, so vanilla's handlers and
        // enable rules keep working, and mirror whether vanilla shows and enables them.
        enum class VanillaButton {
            MusicPlayback,
            Playtest,
            StopPlaytest,
            Link,
            Unlink,
            EnableLink,
            PrevLayer,
            NextLayer,
            LockLayer,
            AllLayers,
        };
        bool isShown(VanillaButton button) const;
        bool isEnabled(VanillaButton button) const;
        void press(VanillaButton button);

        void openSettings();
        void openPauseMenu();
        // Saves the level and opens it in play mode, as the pause menu's Save and Play does.
        void saveAndPlay();

        // Vanilla's build tabs and the objects each holds, in vanilla's order. Read from the
        // editor's create bars, which Editor Tab API rebuilds with the same fields.
        struct BuildTab {
            int index = 0;       // vanilla's tab index (13 is the custom tab)
            bool saved = false;  // the custom tab, which holds the player's saved objects
            std::vector<int> objectIDs;  // saved objects have negative IDs, their custom object keys
            // Each object's button background (getCreateBtn's bg, 1 to 6), in the same order. 0 when
            // unknown, and for saved objects, which have none.
            std::vector<int> backgrounds;
        };
        std::vector<BuildTab> buildTabs() const;

        // Vanilla's toolbar strip at the bottom of the screen swallows canvas touches; Carbon's
        // canvas reaches the bottom edge.
        void removeToolbarStrip();

    private:
        cocos2d::CCMenuItem* vanillaButton(VanillaButton button) const;
        cocos2d::CCMenuItem* buttonByID(char const* id, cocos2d::CCMenuItem* fallback) const;

        bool isSelectable(GameObject* object) const;
        bool hasSelection() const;
        void refreshAfterSelectionChange();
        void pasteAt(cocos2d::CCPoint worldPoint);
        void storeSoleSelectionAsSingle();
        void mergeStrokeUndo(cocos2d::CCObject* marker);

        EditorUI* m_ui;
        bool m_strokeActive = false;
        // The newest undo step when the stroke began (retained), or null if there was none.
        cocos2d::CCObject* m_strokeMarker = nullptr;
    };
}
