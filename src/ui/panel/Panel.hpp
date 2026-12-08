#pragma once

#include "core/CommonColors.hpp"
#include "core/EditorBridge.hpp"
#include "core/UnifiedColors.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/panel/SelectionSummary.hpp"
#include "ui/widgets/CheckBox.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace carbon {
    class ColorSlider;
    class ColorSwatch;
    class Disclosure;
    class GroupChip;
    class IconButton;
    class NumberField;
    class TextButton;
    class Tooltip;

    // The settings panel along the right edge (PLAN.md, Phase 6). It shows the selection, with
    // its sections in a fixed order (Transform, Groups, Colors, Layers, Flow Control, Visual
    // Options, Gameplay Options), each only when it applies, and slides away when nothing is
    // selected. Every section is edited here, through EditorBridge. Colors does it the Unified
    // Colors way when that is on for the level, and otherwise opens vanilla's color popups; both
    // end with Common Colors. InputRouter feeds it hover, the wheel, presses and drags on its
    // numbers, sliders and Common Colors, right clicks, and the keys its fields need.
    class Panel : public cocos2d::CCNode {
    public:
        // The panel's number fields, which keep their identity across rebuilds.
        enum class Field {
            // Transform: the selection's center, and every object's rotation and scale.
            PositionX,
            PositionY,
            Rotation,
            ScaleX,
            ScaleY,
            AddGroup,
            GroupIDOffset,
            EditorLayer,
            EditorLayer2,
            ZOrder,
            Channel,
            EnterChannel,
            Material,
            ControlID,
            // Unified Colors: hue, saturation and brightness of each color.
            BaseHue,
            BaseSaturation,
            BaseBrightness,
            DetailHue,
            DetailSaturation,
            DetailBrightness,
        };

        static Panel* create(EditorBridge& bridge, UnifiedColors& unified);

        // Lays it out along the right edge of a screen of this size, from the bottom up to `top`
        // points below the screen's top (the top bar).
        void layout(cocos2d::CCSize screen, float top);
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
        // What floats above the panel (the Select window), so its buttons don't take presses there.
        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered) { m_coveredBy = std::move(covered); }
        bool isCovered(cocos2d::CCPoint screenPoint) const { return m_coveredBy && m_coveredBy(screenPoint); }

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
        // Records the drag as one undo step: a number's, or a color slider's.
        void endDrag();
        // The color slider under a screen point, if any.
        std::optional<std::size_t> sliderAt(cocos2d::CCPoint screenPoint);
        // Pressing a color slider moves its value to where it was pressed, and dragging moves it on
        // (the whole press is one undo step, ended by endDrag). False when the slider is greyed out.
        bool beginSlider(std::size_t slider, float screenX);
        void dragSlider(float screenX);
        // The Common Colors box under a screen point, if any.
        std::optional<std::size_t> commonColorAt(cocos2d::CCPoint screenPoint);
        // Shows a box as pressed while the button is held on it (none: no box).
        void pressCommonColor(std::optional<std::size_t> index);
        // A click on a box: its color goes on every selected object's Base, or its Detail.
        void applyCommonColor(std::size_t index, bool detail);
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
        struct SliderDrag {
            ColorPart part;
            unified::Slider slider;
            ColorSlider* widget;
            std::optional<int> value;  // set on every selected object, once the press moved it
        };
        // A slider row of the Colors section.
        struct ColorRow {
            ColorPart part;
            unified::Slider slider;
            ColorSlider* widget;
        };
        // One color's controls, and the slider values it shows: what the selected objects share,
        // and red's own values where they differ.
        struct ColorView {
            ColorSwatch* red = nullptr;
            ColorSwatch* black = nullptr;
            unified::Sliders shown;
            std::array<bool, 3> shared{};
        };
        // A tick box of the Colors section.
        struct Toggle {
            std::string text;
            CheckBox::State state;
            bool enabled;
            std::function<void()> onClick;
        };
        // What the tooltip describes: a group chip, or a Common Colors box.
        struct TooltipTarget {
            GroupChip* chip = nullptr;
            std::optional<std::size_t> commonColor;
            bool operator==(TooltipTarget const&) const = default;
            bool empty() const { return !chip && !commonColor; }
        };

        Panel(EditorBridge& bridge, UnifiedColors& unified);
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
        void addTransformSection();
        // Scale X and Scale Y's lock: a padlock on a bracket joining the two fields.
        void addScaleLock(float topMiddle, float bottomMiddle);
        void addGroupsSection();
        void addColorsSection();
        // The collapsible row of the colors the level uses most, at the end of Colors.
        void addCommonColors();
        // Colors the default way: the channels, and vanilla's popups.
        void addDefaultColors();
        void addColorPopupButtons();
        // One color the Unified Colors way: the bases, the sliders and the tick boxes.
        void addColorPart(ColorPart part);
        void addColorSliderRow(ColorPart part, unified::Slider slider, float labelWidth, bool enabled);
        void addLayersSection();
        void addFlowControlSection();
        void addVisualOptionsSection();
        void addGameplayOptionsSection();

        // Builders. Each places what it makes at the cursor and moves the cursor down.
        void addSection(std::string const& title, std::string const& note = "");
        void addTextRow(std::string const& label, std::string const& value, bool secondaryValue = false);
        void addHint(std::string const& text);
        void addButtonRow(std::vector<TextButton*> const& buttons);
        NumberField* addFieldRow(std::string const& label, Field field, std::optional<int> value, int min, int max, int decimals = 0, bool trimZeros = false);
        void addCheckBoxes(std::vector<std::pair<ObjectFlag, char const*>> const& flags);
        // Two to a row, as space allows.
        void addToggles(std::vector<Toggle> const& toggles);
        // How many selected objects can have the option: the triggers, for the trigger-only ones.
        std::size_t flagHolders(ObjectFlag flag) const;
        geode::Label* makeLabel(std::string const& text, float size, cocos2d::ccColor3B color, bool semibold = false);
        TextButton* makeButton(std::string const& text, std::function<void()> onClick, bool enabled = true);
        NumberField* makeField(Field field, std::optional<int> value, int min, int max, float width, std::string placeholder, bool confirmOnBlur, int decimals = 0, bool trimZeros = false);
        ColorSwatch* makeSwatch(cocos2d::ccColor3B fill, std::function<void()> onClick, bool enabled);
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
        void editColor(ColorPart part, EditorBridge::ColorChange const& change);
        void pickBase(ColorPart part, bool black);
        void toggleBlending(ColorPart part);
        void toggleFixed(ColorPart part, int channel);
        // Asks before Unified Colors takes over channels 1 to 4 of a level that used them.
        void confirmColorSetup();
        void toggleCommonColors();
        // The Transform section's pivot and scale lock, which the panel remembers between sessions.
        EditorBridge::TransformOptions transformOptions() const;
        void setPivotEach(bool each);
        void toggleScaleLock();
        // During a Scale drag with the lock on, the other scale's field shows its new value too.
        void previewLockedScale(Field dragged, int value);
        // Shows a slider value set on every selected object (during a drag), or that they differ.
        void previewColor(ColorPart part, unified::Slider slider, std::optional<int> value);
        bool isDragging() const { return m_drag.has_value() || m_sliderDrag.has_value(); }

        float maxScroll() const;
        void applyScroll();
        void updateScrollbar();
        void updateHover();
        void setTooltipTarget(TooltipTarget target);
        void showTooltip();
        // Where the tooltip's target is on the screen.
        std::optional<cocos2d::CCRect> tooltipRect() const;

        EditorBridge& m_bridge;
        UnifiedColors& m_unified;
        std::function<bool(cocos2d::CCPoint)> m_coveredBy;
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
        std::optional<SliderDrag> m_sliderDrag;
        float m_pollTimer = 0.f;

        std::vector<std::pair<Field, NumberField*>> m_fields;
        std::vector<TextButton*> m_buttons;
        std::vector<GroupChip*> m_chips;
        std::vector<CheckBox*> m_checkBoxes;
        std::vector<ColorSwatch*> m_swatches;
        std::vector<ColorRow> m_colorRows;
        std::array<ColorView, 2> m_colorViews;  // Base, then Detail
        std::vector<Disclosure*> m_disclosures;
        // Common Colors. The list is read again when the row opens, the selection changes, or the
        // level's color mode does, never after a click on one, so the boxes stay where they are.
        bool m_commonColorsOpen = false;   // closed at the start of every editor session
        bool m_commonColorsStale = true;
        bool m_commonColorsUnified = false;  // the kind of list it holds
        std::vector<CommonColor> m_commonColors;
        std::vector<ColorSwatch*> m_commonSwatches;  // in m_content, outside the menu
        std::optional<std::size_t> m_pressedCommonColor;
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
        TooltipTarget m_tooltipTarget;
        float m_tooltipTimer = 0.f;
    };
}
