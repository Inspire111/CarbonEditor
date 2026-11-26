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

        EditorUI* m_ui;
    };
}
