#pragma once

#include "query/Assist.hpp"
#include "query/BasicQuery.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace carbon {
    class CarbonEditor;
    class CodeEditor;
    class CoverableInput;
    class EditorBridge;
    class IconButton;
    class NumberField;
    class SuggestionList;
    class TextButton;

    // The Select tool (PLAN.md, "Select tool and rail changes"): a window floating over the canvas,
    // opened by the top bar's Select button. Its Basic tab sets filters that write a query; its
    // Code tab is an editor for queries in the language itself, with colors, the first error
    // underlined and suggestions as the player types. Execute runs the tab's query on the level,
    // replacing the selection or adding to it, as one undo step, and the Camera choice moves to what
    // it found. Save keeps the query under a name for the top bar. The window stays open while the
    // player works, is dragged by its title bar, and closes with its cross or Close or disarm (Esc).
    // InputRouter feeds it hover, presses on its fields and title bar, drags, the wheel and the keys
    // its fields and editor need (Architecture rule 2).
    class SelectWindow : public cocos2d::CCNode {
    public:
        static SelectWindow* create(EditorBridge& bridge, CarbonEditor& editor);

        // Keeps it on a screen of this size, below the top bar and right of the rail.
        void layout(cocos2d::CCSize screen);
        // Runs every frame: steps aside during a playtest, checks the Code tab's query a moment
        // after the last change, and keeps the suggestion list with the caret.
        void refresh(float dt);

        bool isOpen() const { return m_open; }
        void open();
        void close();
        void toggle();
        // With Carbon's UI hidden it steps aside, and comes back when the UI does.
        void setUIHidden(bool hidden);
        // Whether a screen point is on the window while it shows.
        bool contains(cocos2d::CCPoint screenPoint);
        // What covers the window where it is open over it (the context menu), so its buttons
        // and fields don't take presses there.
        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered) { m_coveredBy = std::move(covered); }
        bool isCovered(cocos2d::CCPoint screenPoint) const { return m_coveredBy && m_coveredBy(screenPoint); }
        // Where on the screen the camera shows what a query found (Shell::framingArea).
        void setFramingArea(std::function<cocos2d::CCRect(cocos2d::CCSize)> area) { m_framingArea = std::move(area); }

        // The top bar's saved queries. runSaved runs one, replacing the selection or adding to it,
        // and says what happened; failed is set when it couldn't run. editSaved opens the Code tab
        // with it, and saving then keeps its name.
        std::string runSaved(std::size_t index, bool add, bool* failed = nullptr);
        void editSaved(std::size_t index);

        // One of the Basic tab's number fields.
        struct Field {
            query::Filter filter = query::Filter::Group;
            bool to = false;  // the To field; otherwise From
            bool operator==(Field const&) const = default;
        };

        // Input from InputRouter, at screen points.
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        std::optional<Field> fieldAt(cocos2d::CCPoint screenPoint);
        // A press on a field that ended without a drag: typing starts in it.
        void editField(Field field);
        // Dragging a field's number sideways, as in the panel, from its value (or its usual one).
        bool beginDrag(Field field);
        // How far the mouse moved sideways since the drag began, in points. fast: ten per step.
        void dragTo(float distance, bool fast);
        void endDrag();
        // The title bar (not its buttons) moves the window.
        bool titleContains(cocos2d::CCPoint screenPoint);
        void beginMove(cocos2d::CCPoint screenPoint);
        void moveTo(cocos2d::CCPoint screenPoint);
        // Typing in a Basic tab field, or the name of a query being saved. InputRouter passes on
        // Enter, Esc, Up and Down.
        bool isEditing() const;
        void confirmEdit();
        void cancelEdit();
        void stepEdit(int delta);
        // The Code tab's editor takes its own typing; InputRouter passes it the keys it lacks:
        // Tab, Ctrl+Space, Ctrl+Enter, and Up, Down and Enter while the suggestion list shows.
        // True when the key was taken.
        bool isCodeFocused() const;
        bool codeContains(cocos2d::CCPoint screenPoint);
        bool codeKey(cocos2d::enumKeyCodes key, bool ctrl);
        // Esc in the Code tab: closes the suggestion list, or else stops typing. False when there
        // was neither.
        bool escapeCode();
        // The wheel over the window, which scrolls the Code tab's editor when it is over it.
        void scrollWheel(cocos2d::CCPoint screenPoint, float notches);

    private:
        struct FieldWidget {
            Field field;
            NumberField* widget;
        };
        enum class Tab { Basic, Code };
        // What the camera does after a run that found something: nothing, move to it, or move to
        // it and zoom to fit it.
        enum class Camera { Off = 0, Move = 1, Zoom = 2 };
        // What a run did, for the status line and the top bar.
        struct RunResult {
            std::string status;
            bool failed = false;
            std::optional<query::Error> error;  // where the query is wrong, when it doesn't compile
        };

        SelectWindow(EditorBridge& bridge, CarbonEditor& editor);
        bool init() override;

        void build();
        geode::Label* addLabel(cocos2d::CCNode* parent, std::string const& text, cocos2d::CCPoint position, float size, cocos2d::ccColor3B color, bool semibold = false);
        TextButton* addButton(std::string const& text, std::function<void()> onClick, cocos2d::CCPoint position, float width = 0.f);
        void addFilterRow(query::Filter filter, float x, float middle);
        void updateShown();
        void updateButtons();
        void showTab(Tab tab);
        NumberField* fieldWidget(Field field) const;
        // The filter end a field edits, and what it shows.
        std::optional<int>& value(Field field);
        void setValue(Field field, std::optional<int> value);
        void clear();
        // The query the tab shown makes.
        std::string currentCode() const;
        void execute();
        RunResult run(std::string const& code, bool add);
        // Moves the camera to the objects, as the Camera choice says.
        void frame(std::vector<GameObject*> const& objects);
        void setStatus(std::string const& text, bool error = false);
        // A query's error as the status line says it: where it is, then what is wrong.
        std::string describe(std::string const& code, query::Error const& error) const;

        // The Code tab.
        void onCodeChanged();
        void checkCode();
        void updateSuggestions(bool explicitly);
        void acceptSuggestion(std::size_t index);

        // Saving: the status line becomes a field for the name until Enter, Esc or Save.
        void beginSave();
        void finishSave();
        void cancelSave();
        bool isNaming() const { return m_naming; }

        // Keeps the window's top left corner on the screen, below the top bar and right of the rail.
        void placeAt(cocos2d::CCPoint topLeft);
        void savePosition();

        EditorBridge& m_bridge;
        CarbonEditor& m_editor;
        std::function<bool(cocos2d::CCPoint)> m_coveredBy;
        std::function<cocos2d::CCRect(cocos2d::CCSize)> m_framingArea;

        cocos2d::CCDrawNode* m_background = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        cocos2d::CCNode* m_basic = nullptr;   // the Basic tab's labels and fields
        geode::Label* m_status = nullptr;
        geode::Label* m_nameLabel = nullptr;
        CoverableInput* m_nameInput = nullptr;
        CodeEditor* m_code = nullptr;
        SuggestionList* m_suggestions = nullptr;
        IconButton* m_closeButton = nullptr;
        TextButton* m_basicTab = nullptr;
        TextButton* m_codeTab = nullptr;
        std::vector<TextButton*> m_basicButtons;     // the Basic tab's own: Blending and Z layer
        std::vector<TextButton*> m_blendingButtons;  // Any, Yes, No
        std::vector<TextButton*> m_zLayerButtons;    // in query::kZLayerChoices' order
        std::vector<TextButton*> m_cameraButtons;    // Off, Move, Zoom
        TextButton* m_replaceButton = nullptr;
        TextButton* m_addButton = nullptr;
        TextButton* m_saveButton = nullptr;
        TextButton* m_clearButton = nullptr;
        TextButton* m_executeButton = nullptr;
        std::vector<TextButton*> m_buttons;          // every text button, for hover
        std::vector<FieldWidget> m_fields;

        query::BasicFilters m_filters;
        Tab m_tab = Tab::Basic;
        bool m_add = false;  // Execute adds to the selection instead of replacing it
        Camera m_camera = Camera::Off;
        std::optional<Field> m_drag;
        int m_dragStart = 0;

        // The Code tab: when to check the query again, the saved query being changed, and the
        // text and caret the suggestions were made for.
        float m_checkIn = -1.f;  // seconds until the check; below 0, none is due
        std::optional<std::string> m_editing;
        std::string m_statusText;  // what the status line says when no error or name prompt shows
        bool m_statusError = false;
        std::optional<query::Error> m_codeError;
        std::string m_suggestedText;
        std::size_t m_suggestedCaret = 0;
        std::size_t m_suggestionStart = 0;
        std::string m_quietUntilChanged;  // the text right after a suggestion was taken: no list for it
        bool m_naming = false;

        cocos2d::CCSize m_size;
        cocos2d::CCSize m_screen;
        cocos2d::CCPoint m_moveOffset;  // from the mouse to the window's position, while it is dragged
        bool m_open = false;
        bool m_uiHidden = false;
        bool m_away = false;  // hidden for now: Carbon's UI is hidden or a playtest runs
    };
}
