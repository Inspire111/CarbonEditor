#pragma once

#include "core/ObjectState.hpp"
#include "core/PropertyUndo.hpp"

#include <Geode/Geode.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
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
        // Takes the last stroke's placement back, when it placed something and nothing happened
        // since: a double-click while armed meant the object under it, not a new one.
        bool takeBackLastStroke();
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

        // The settings panel (PLAN.md, Phase 6).

        // Every selected object, in vanilla's order.
        std::vector<GameObject*> selection() const;
        ObjectFacts facts(GameObject* object) const;

        // The values the panel accepts. Vanilla's objects take group IDs 1 to 9999.
        static constexpr int kMinGroup = 1;
        static constexpr int kMaxGroup = 9999;
        static constexpr int kMaxGroupIDOffset = 9999;
        struct Range {
            int min;
            int max;
        };
        static Range range(ObjectValue value);

        // Panel edits. Each runs what vanilla's popups run for the same change on every given
        // object, then what the Edit Group popup runs when it closes, and records one undo step,
        // since vanilla records none for these. Objects the edit leaves as they were stay out of
        // the step.
        void addGroup(std::vector<GameObject*> const& objects, int group);
        // Paste Groups: adds every group, in order, as one edit.
        void addGroups(std::vector<GameObject*> const& objects, std::vector<int> const& groups);
        void removeGroup(std::vector<GameObject*> const& objects, int group);
        // Makes the object the group's parent, or takes that away when it is one already.
        void toggleGroupParent(GameObject* object, int group);
        void setValue(std::vector<GameObject*> const& objects, ObjectValue value, int to);
        // A ZLayer value. Objects whose Z layer vanilla keeps fixed don't change.
        void setZLayer(std::vector<GameObject*> const& objects, int zLayer);
        void setFlag(std::vector<GameObject*> const& objects, ObjectFlag flag, bool on);

        // A color edit: `change` gets each object's color as it is and returns what it becomes.
        // Runs what vanilla's color popup runs for the new channel and HSV (CustomizeObjectLayer::
        // updateSelected and hsvPopupClosed), on every given object that has the color.
        using ColorChange = std::function<ColorState(ObjectColor const&)>;
        void editColor(std::vector<GameObject*> const& objects, ColorPart part, ColorChange const& change);

        // A value the player drags. Each move sets every object to its value from before the drag
        // plus the offset, and the end records one undo step for the whole drag.
        void beginDrag(std::vector<GameObject*> const& objects);
        void dragValue(ObjectValue value, int offset);
        // The same for a color: each move gives `change` every object's color from before the drag.
        void dragColor(ColorPart part, ColorChange const& change);
        void endDrag();

        // The level's color channels (its Edit Level colors). The editor copies them onto the
        // colors it draws with every frame (LevelEditorLayer::transferDefaultColors).
        struct ChannelColor {
            std::uint8_t r = 255;
            std::uint8_t g = 255;
            std::uint8_t b = 255;
            bool blending = false;
            bool operator==(ChannelColor const&) const = default;
        };
        // Whether the channel holds just this color: full opacity, no player color, no copying.
        bool channelIs(int channel, ChannelColor const& color) const;
        // Whether the level never set the channel: it is GD's plain white.
        bool isChannelUnset(int channel) const;
        // Sets the channel to just this color, as vanilla's channel popup leaves it.
        void setChannel(int channel, ChannelColor const& color);
        // The channels from first to last (at most 32) that something in the level refers to, as
        // bits from first up: an object's color, a color or pulse trigger aimed at one or copying
        // one, or a channel copying one.
        unsigned channelsInUse(int first, int last) const;

        // The lowest group ID no object uses yet, from the level's GroupID Offset up, as vanilla's
        // Edit Group popup offers it.
        int nextFreeGroup() const;
        // The level's GroupID Offset, where Next Free starts (vanilla's Group ID options). A level
        // setting, so vanilla keeps no undo for it either.
        int groupIDOffset() const;
        void setGroupIDOffset(int offset);

        // Called by the hook on vanilla's undo handler, before it runs: if the step it is about
        // to take from the end of the list is a panel step, takes back what it changed (undo) or
        // makes the change again (redo). Vanilla then moves the step to the other list.
        void applyUndoStep(bool undo, cocos2d::CCArray* list);

        // Vanilla's edit popups for the selection.
        enum class Popup {
            EditObject,   // vanilla's Edit Object button: a trigger's settings, or the color popup
            EditSpecial,  // vanilla's Edit Special button: extra settings some objects have
            Colors,       // the color popup itself, as Edit Object opens it for colorable objects
            LiveColors,   // vanilla's live color and HSV button
        };
        // Whether the popup would open for the selection, by vanilla's own checks.
        bool canOpen(Popup popup) const;
        void open(Popup popup);
        // What double-clicking the selected object opens: a trigger's settings (Edit Object), the
        // extra settings of objects that have them (Edit Special), and Edit Object for the rest,
        // which is the color popup for plain objects.
        void openObjectSettings();

    private:
        cocos2d::CCMenuItem* vanillaButton(VanillaButton button) const;
        cocos2d::CCMenuItem* buttonByID(char const* id, cocos2d::CCMenuItem* fallback) const;

        bool isSelectable(GameObject* object) const;
        bool hasSelection() const;
        void refreshAfterSelectionChange();
        void pasteAt(cocos2d::CCPoint worldPoint);
        void storeSoleSelectionAsSingle();
        void mergeStrokeUndo(cocos2d::CCObject* marker);

        // What an edit changed that vanilla's popups refresh more for.
        struct EditEffects {
            bool groups = false;    // groups or group parents
            bool channels = false;  // trigger channels, which the spawn order follows
            void add(ObjectState const& before, ObjectState const& after);
        };

        ObjectState readState(GameObject* object) const;
        // Changes what differs between `from` and `to` on the object to its `to` value, through
        // vanilla's logic, and leaves everything else as it is now (vanilla's popups may have
        // changed it since, without an undo step).
        void applyChange(GameObject* object, ObjectState const& from, ObjectState const& to);
        void writeValue(GameObject* object, ObjectValue value, int to);
        void writeFlag(GameObject* object, ObjectFlag flag, bool on);
        // The object's color as the color popup names it, or null when it has none.
        GJSpriteColor* spriteColor(GameObject* object, ColorPart part) const;
        ObjectColor colorFacts(GameObject* object, ColorPart part) const;
        // Writes the channel and the HSV where `from` and `to` differ.
        void writeColor(GameObject* object, ColorPart part, ColorState const& from, ColorState const& to);
        GJEffectManager* levelColors() const;
        void editObjects(std::vector<GameObject*> const& objects, std::function<void(GameObject*)> const& change);
        void record(std::vector<PropertyUndo::Change> changes, EditEffects effects);
        void finishPropertyEdit(EditEffects effects);
        void notePopupOpened(int sound);

        EditorUI* m_ui;
        bool m_strokeActive = false;
        // The newest undo step when the stroke began (retained), or null if there was none.
        cocos2d::CCObject* m_strokeMarker = nullptr;
        geode::Ref<cocos2d::CCObject> m_lastStroke;  // the last stroke's undo step, if it placed anything
        // The objects a drag changes, with their states from before it.
        bool m_dragging = false;
        std::vector<std::pair<geode::Ref<GameObject>, ObjectState>> m_drag;
    };
}
