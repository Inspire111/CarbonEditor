#pragma once

#include "core/EditorBridge.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/panel/SelectionSummary.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace carbon {
    class CheckBox;
    class GroupChip;
    class NumberField;
    class TextButton;
    class Tooltip;

    // The settings panel along the right edge (PLAN.md, Phase 6). It shows the selection: with
    // nothing selected, the level's name and object count; otherwise its sections in a fixed
    // order (Groups, Colors, Layers, Flow Control, Visual Options, Gameplay Options), each only when it applies. Every
    // section is edited here, through EditorBridge, except Colors, which opens vanilla's popups. InputRouter feeds it hover, the wheel, presses and drags on its numbers,
    // right clicks, and the keys its fields need.
    class Panel : public cocos2d::CCNode {
    public:
        // The panel's number fields, which keep their identity across rebuilds.
        enum class Field {
            AddGroup,
            GroupIDOffset,
            EditorLayer,
            EditorLayer2,
            ZOrder,
            Channel,
            EnterChannel,
            Material,
            ControlID,
        };

        static Panel* create(EditorBridge& bridge);

        // Lays it out along the right edge of a screen of this size, full height.
        void layout(cocos2d::CCSize screen);
        // Runs every frame: follows the selection and its values, slides in while something is
        // selected and away while nothing is, scrolls smoothly and times the tooltip.
        void refresh(float dt);
        // With Carbon's UI hidden the panel slides away whatever is selected.
        void setAway(bool away);
        // How much of the screen's right edge the panel covers now, in points.
        float coveredWidth();
        // Shows the selection's values again on the next frame (after an undo, say).
        void markDirty() { m_dirty = true; }
        // Whether a screen point (in points) is on the panel.
        bool contains(cocos2d::CCPoint screenPoint);

        // Input from InputRouter, at screen points.
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        // Scrolls by wheel notches (positive goes up). False when the point isn't on the panel.
        bool scrollWheel(cocos2d::CCPoint screenPoint, float notches);
        // The number field under a screen point, if any.
        std::optional<Field> fieldAt(cocos2d::CCPoint screenPoint);
        // A press on a field that ended without a drag: typing starts in it.
        void editField(Field field);
        // Dragging a field's number left and right changes it, as in DaVinci Resolve. False when
        // the field can't be dragged; then the press does nothing.
        bool beginDrag(Field field);
        // How far the mouse moved sideways since the drag began, in points. fast: ten per step.
        void dragTo(float distance, bool fast);
        // Records the drag as one undo step.
        void endDrag();
        // The rows of the right-click menu at a screen point, or none.
        std::vector<ContextMenu::Item> menuItemsAt(cocos2d::CCPoint screenPoint);
        // Whether one of its fields is being typed in, and the keys InputRouter passes on to it.
        bool isEditing() const;
        void confirmEdit();
        void cancelEdit();
        void stepEdit(int delta);

        // Called by its chips.
        void onChipClicked(GroupChip* chip);

    private:
        struct Drag {
            Field field;
            std::optional<int> start;  // the value every selected object shared, if they did
            int offset = 0;
        };

        explicit Panel(EditorBridge& bridge);
        bool init() override;

        // Whether the panel is out for a selection; it slides to match.
        void setOpen(bool open);
        bool isShown() const { return m_open && !m_away; }
        void applySlide();
        void updateMenuEnabled();

        // Makes the panel's contents again from the selection's summary. Only refresh() calls it,
        // so no widget is taken away while it handles a click. keepFocus: the selection is the
        // same, so the field being typed in gets the keyboard back.
        void rebuild(bool keepFocus, SelectionSummary summary);
        void addGroupsSection();
        void addColorsSection();
        void addLayersSection();
        void addFlowControlSection();
        void addVisualOptionsSection();
        void addGameplayOptionsSection();

        // Builders. Each places what it makes at the cursor and moves the cursor down.
        void addSection(std::string const& title, std::string const& note = "");
        void addTextRow(std::string const& label, std::string const& value, bool secondaryValue = false);
        void addHint(std::string const& text);
        void addButtonRow(std::vector<TextButton*> const& buttons);
        NumberField* addFieldRow(std::string const& label, Field field, std::optional<int> value, int min, int max);
        void addCheckBoxes(std::vector<std::pair<ObjectFlag, char const*>> const& flags);
        // How many selected objects can have the option: the triggers, for the trigger-only ones.
        std::size_t flagHolders(ObjectFlag flag) const;
        geode::Label* makeLabel(std::string const& text, float size, cocos2d::ccColor3B color, bool semibold = false);
        TextButton* makeButton(std::string const& text, std::function<void()> onClick, bool enabled = true);
        NumberField* makeField(Field field, std::optional<int> value, int min, int max, float width, std::string placeholder, bool confirmOnBlur);
        NumberField* findField(Field field) const;

        // Edits. Each first checks the selection is still the one shown.
        bool selectionUnchanged();
        void onFieldConfirmed(Field field, int value);
        void addGroup(int group);
        void addNextFreeGroup();
        void copyGroups();
        void pasteGroups();
        void setZLayer(int zLayer);
        void toggleFlag(ObjectFlag flag);
        void openPopup(EditorBridge::Popup popup);

        float maxScroll() const;
        void applyScroll();
        void updateScrollbar();
        void updateHover();
        void setTooltipChip(GroupChip* chip);
        void showTooltip();

        EditorBridge& m_bridge;
        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_border = nullptr;
        cocos2d::CCNode* m_content = nullptr;  // made again by each rebuild; scrolls
        cocos2d::CCMenu* m_menu = nullptr;     // in m_content: the buttons, chips and tick boxes
        cocos2d::CCLayerColor* m_scrollbar = nullptr;
        Tooltip* m_tooltip = nullptr;

        SelectionSummary m_summary;
        EditorBridge::SelectionStamp m_stamp;
        bool m_built = false;
        bool m_frontmost = true;         // no popup was open over the editor last frame
        bool m_dirty = false;            // rebuild on the next frame
        std::optional<Field> m_refocus;  // the field to type in again after that rebuild
        std::optional<Drag> m_drag;
        float m_pollTimer = 0.f;

        std::vector<std::pair<Field, NumberField*>> m_fields;
        std::vector<TextButton*> m_buttons;
        std::vector<GroupChip*> m_chips;
        std::vector<CheckBox*> m_checkBoxes;
        float m_groupsTop = 0.f;     // the Groups section, in content space, for its right-click menu
        float m_groupsBottom = 0.f;

        cocos2d::CCSize m_size;
        float m_screenWidth = 0.f;
        bool m_open = false;   // something is selected, and the contents show it
        bool m_away = false;   // Carbon's UI is hidden
        float m_slide = 0.f;   // 0 away, 1 out
        float m_cursor = 0.f;  // builders: the top of the next row, 0 or below
        bool m_firstSection = true;
        float m_contentHeight = 0.f;
        float m_scroll = 0.f;        // how far the contents are scrolled down, in points
        float m_scrollTarget = 0.f;  // where smooth scrolling is heading

        cocos2d::CCPoint m_hoverPoint;
        bool m_hasHoverPoint = false;
        GroupChip* m_tooltipChip = nullptr;
        float m_tooltipTimer = 0.f;
    };
}
