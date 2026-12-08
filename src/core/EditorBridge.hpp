#pragma once

#include "core/ObjectState.hpp"
#include "core/PropertyUndo.hpp"

#include <Geode/Geode.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace carbon::query {
    class Query;
    struct Object;
}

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
            // Carbon's own, with no vanilla handler (see snapToGrid).
            SnapToGrid,
            SnapToHalfGrid,
        };
        // Whether the action would do anything now, by the rules vanilla's handlers check.
        bool canRun(EditAction action) const;
        // worldPoint is only used by Paste, which centers the pasted objects there.
        void run(EditAction action, cocos2d::CCPoint worldPoint);
        // The action's first keyboard keybind in GD's keybind settings, or "" if it has none.
        std::string shortcutFor(EditAction action) const;

        // Camera
        void pan(cocos2d::CCPoint delta);
        // The editor's zoom (the object layer's scale), and the range vanilla's zoom buttons keep it
        // in (EditorUI::zoomIn and zoomOut, read from the 2.2091 binary).
        float zoom() const;
        static constexpr float kMinZoom = 0.1f;
        static constexpr float kMaxZoom = 10.f;
        // The box around the objects as they show, in the level.
        std::optional<cocos2d::CCRect> boundsOf(std::vector<GameObject*> const& objects) const;
        // Moves the camera so the level point sits at the screen point, at this zoom, gliding there
        // over `duration` seconds (none: at once). Vanilla's updateZoom sets the zoom, and the camera
        // stays inside the level as vanilla keeps it. Moving the camera any other way stops the glide.
        void glideCamera(cocos2d::CCPoint levelPoint, float zoom, cocos2d::CCPoint screenPoint, float duration);
        // Runs every frame: moves a glide on.
        void updateCamera(float dt);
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

        // Whether keyboard input goes to the editor itself, so no popup is open over it. The
        // editor's own windows don't count (see EditorWindow): vanilla passes keys on through them.
        bool isFrontmost() const;

        // 2.209's editor windows, by the ID vanilla's buttons pass to EditorUI::toggleWindow (read
        // from the 2.2091 binary: onEditorCommands, onFindObject, onGridSizeIndicator, onDpadStep).
        // They are EditorWindowPopups that stay open while the player edits. Vanilla adds them to
        // the running scene at z 90, above the editor layer and so above Carbon's UI, and they take
        // the presses inside their frame ahead of Carbon's menus.
        enum class EditorWindow { Commands = 1, FindObject = 3, GridSettings = 4, MoveStep = 5 };
        bool isWindowOpen(EditorWindow window) const;
        // Opens the window, or closes it when it is open, as vanilla's buttons do.
        void toggleWindow(EditorWindow window);
        // Whether one of the editor's open windows covers this screen point (in points). Carbon
        // leaves the mouse there to the window: no hover, wheel or right click of its own.
        bool isOverEditorWindow(cocos2d::CCPoint screenPoint) const;

        // Whether the level's object layer holds a node with this ID, such as another mod's
        // overlay (core/ModTabs looks for other mods' canvas tools this way).
        bool objectLayerHasChild(std::string_view id) const;

        // Editor state
        bool isEditMode() const;
        void enterEditMode();
        bool isPlaytesting() const;      // playing or paused
        bool isPlaytestRunning() const;  // playing, not paused
        bool isMusicPlaying() const;
        bool areLinkControlsOn() const;  // vanilla's link quick toggle
        std::string currentLayerLabel() const;
        // The editor layer shown, or -1 for all of them.
        int currentLayer() const;
        // Shows one editor layer (0 to 9999), as vanilla's next and previous layer buttons do.
        void goToLayer(int layer);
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

        // Every color of every object in the level, Base and Detail, for Common Colors.
        void forEachLevelColor(std::function<void(ObjectColor const&)> const& visit) const;
        // The color a channel shows in the editor now (the level's color, a player color, a copied
        // one), with this HSV adjustment applied as GD applies it.
        cocos2d::ccColor3B shownColor(ColorState const& state) const;
        // Whether the level's channel draws with blending.
        bool channelBlends(int channel) const;
        // Sets one color on every given object that has it, as one undo step. detail: the Detail;
        // otherwise the Base, or the only color of objects whose one color is their Detail.
        void setColor(std::vector<GameObject*> const& objects, bool detail, ColorState const& state);

        // The Transform section (PLAN.md, Phase 6 changes). Moves go through vanilla's own
        // EditorUI::moveObject, which keeps objects inside the level and in the right sections.
        // Turns and scales write what vanilla's rotateObjects and scaleObjects write. Each edit
        // records vanilla's own Transform undo step (EditorUI::createUndoObject), which holds every
        // selected object's position, rotation, flip and scale.
        enum class TransformValue { X, Y, Rotation, ScaleX, ScaleY };
        // How Rotation and Scale change several objects. Center: as one, around the selection's
        // center, as vanilla's rotate and scale controls do, so a structure keeps its shape. A drag
        // always does; a typed value needs the objects to share the value, and otherwise sets each
        // in place. Each: every object around its own center.
        enum class Pivot { Center, Each };
        struct TransformOptions {
            Pivot pivot = Pivot::Center;
            bool lockScale = true;  // a change to one scale changes the other in proportion
        };
        // Scales the fields accept. Vanilla's scale control stops at 0.5 and 2, but its transform
        // control and the level format take any.
        static constexpr double kMinScale = 0.01;
        static constexpr double kMaxScale = 100.0;
        // The selection's center, as vanilla's rotate control finds it when no group parent is
        // involved (EditorUI::getGroupCenter): the middle of the box around the objects, or the one
        // object's position. X and Y show it.
        cocos2d::CCPoint selectionCenter() const;
        // A typed value for the selection. X and Y move it all so its center lands there;
        // Rotation (degrees, clockwise, as GD turns) and Scale set every object to the value.
        void setTransform(TransformValue value, double to, TransformOptions options);
        // A drag of one: each move sets every object to where it was when the drag began, changed by
        // `offset` (units, degrees or scale), and the end records one undo step for it all.
        void beginTransformDrag();
        void dragTransform(TransformValue value, double offset, TransformOptions options);
        void endTransformDrag();

        // A move control drag (Carbon's own, see MoveControl), inside beginTransformDrag and
        // endTransformDrag: every object goes where it was when the drag began, plus `offset`.
        void dragMove(cocos2d::CCPoint offset);

        // The commands of vanilla's Editor Commands window (its toolbox), which the top bar's Tools
        // menu lists. Each runs what EditorCommandsPopup::onCommand runs for it (read from the
        // 2.2091 binary).
        enum class EditorTool {
            Regroup, BuildHelper, CreateLoop, CreateGradient, CreateExtras,
            AlignX, AlignY, DistributeX, DistributeY,
            SelectAll, SelectAllLeft, SelectAllRight,
            NewGroupX, NewGroupY,
            CopyWithColor, PasteWithColor,
            UnlockLayers, ResetUnusedColors, UncheckPortals,
        };
        // Whether it has something to work on: a selection, or something copied.
        bool canRun(EditorTool tool) const;
        void run(EditorTool tool);

        // The options of vanilla's View tab, by the tag its buttons pass to EditorUI::toggleViewOption
        // (setupViewMenu, read from the 2.2091 binary). Toggling shows vanilla's "On" or "Off" note.
        bool isViewOptionOn(int tag) const;
        void toggleViewOption(int tag);

        // Vanilla's controls on the canvas: its warp control (vanilla's transform control) and its
        // rotate and scale controls. Each shows for the selection and follows it, and goes away
        // when nothing is selected.
        enum class Control { Warp, Rotate, Scale };
        bool isShown(Control control) const;
        // Shows one, closing the other two. Nothing happens with nothing selected.
        void showControl(Control control);
        void hideControl(Control control);
        void hideControls();

        // Snap to Grid: every selected object moves to where vanilla would place it in the nearest
        // grid cell, its own offset in the cell included (the free-move snap, EditorUI::ccTouchEnded).
        // half: to the nearest half-cell step instead, which is a cell's center or the middle of
        // one of its sides. One undo step.
        void snapToGrid(bool half);

        // The Select tool (PLAN.md, "Select tool and rail changes"): every object of the level the
        // query matches. Those a marquee could select now are in `matches`: on the editor layer
        // shown (an editor layer 2 of 0 counts as none, as LevelEditorLayer::validGroup reads it),
        // on no locked layer, and let through by vanilla's select filter (canSelectObject). The
        // rest only count.
        struct QueryRun {
            std::vector<GameObject*> matches;
            std::size_t elsewhere = 0;
        };
        QueryRun runQuery(query::Query const& query) const;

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
        // A screen point (not rotated with the camera) in the touch space Editor Touch API and the
        // object layer use.
        cocos2d::CCPoint screenToTouch(cocos2d::CCPoint screenPoint) const;
        // Sets the zoom, then puts the level point at the touch point.
        void applyCamera(cocos2d::CCPoint levelPoint, float zoom, cocos2d::CCPoint touchPoint);
        struct CameraGlide {
            cocos2d::CCPoint from;  // the level point at `at` when the glide began
            cocos2d::CCPoint to;    // the level point there when it ends
            float fromZoom = 1.f;
            float toZoom = 1.f;
            cocos2d::CCPoint at;    // in touch space
            float elapsed = 0.f;
            float duration = 0.f;
            // What the glide set last, to notice the camera moving some other way.
            cocos2d::CCPoint position;
            float scale = 1.f;
        };
        std::optional<CameraGlide> m_glide;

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
        // What a query reads about an object, only the parts it needs (query::Need bits).
        void readQueryFacts(GameObject* object, unsigned needs, query::Object& facts) const;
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

        // An object's transform, in the values the Transform section edits.
        struct Placement {
            cocos2d::CCPoint position;
            float rotationX = 0.f;  // the two differ only for skewed objects
            float rotationY = 0.f;
            float scaleX = 1.f;     // the editor's scale: GD's own over the object's pixel scale
            float scaleY = 1.f;
        };
        Placement readPlacement(GameObject* object) const;
        // The same to the panel: within a thousandth of a unit, the same scale to thousandths.
        static bool samePlacement(Placement const& a, Placement const& b);
        // Changes what differs between the object's placement now and `to`.
        void applyPlacement(GameObject* object, Placement const& to);
        // Where a transform edit puts each object, from `from`. typed: `amount` is the value typed;
        // otherwise how far a drag moved it. center: the selection's, for X and Y; pivot: what
        // Center turns and scales around.
        static std::vector<Placement> transformed(
            std::vector<Placement> const& from, TransformValue value, bool typed, double amount,
            TransformOptions options, cocos2d::CCPoint center, cocos2d::CCPoint pivot
        );
        // vanilla's center of the selection: absolute ignores a group parent among them.
        cocos2d::CCPoint groupCenter(std::vector<GameObject*> const& objects, bool absolute) const;
        // What the vanilla UI shows about the selection, after a transform.
        void finishTransform();
        struct TransformDrag {
            std::vector<std::pair<geode::Ref<GameObject>, Placement>> objects;
            geode::Ref<UndoObject> step;  // vanilla's, made when the drag began, listed when it ends
            cocos2d::CCPoint center;
            cocos2d::CCPoint pivot;
        };
        std::optional<TransformDrag> m_transformDrag;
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
