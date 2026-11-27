#pragma once

#include "core/EditorBridge.hpp"
#include "ui/panel/SelectionSummary.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace carbon {
    class GroupChip;
    class NumberField;
    class TextButton;
    class Tooltip;

    // The settings panel along the right edge (PLAN.md, Phase 6). It shows the selection: with
    // nothing selected, the level's name and object count; otherwise its sections in a fixed
    // order (Object, Groups, Colors, Layers, Advanced), each only when it applies. Groups and
    // layers are edited here, through EditorBridge; everything else opens vanilla's popups.
    // InputRouter feeds it hover, the wheel, and the keys its fields need.
    class Panel : public cocos2d::CCNode {
    public:
        static Panel* create(EditorBridge& bridge);

        // Lays it out along the right edge of a screen of this size, full height.
        void layout(cocos2d::CCSize screen);
        // Runs every frame: follows the selection and its values, scrolls smoothly and times the
        // tooltip.
        void refresh(float dt);
        // Shows the selection's values again on the next frame (after an undo, say).
        void markDirty() { m_dirty = true; }
        // Whether a screen point (in points) is on the panel.
        bool contains(cocos2d::CCPoint screenPoint);

        // Input from InputRouter, at screen points.
        void hover(cocos2d::CCPoint screenPoint);
        void clearHover();
        // Scrolls by wheel notches (positive goes up). False when the point isn't on the panel.
        bool scrollWheel(cocos2d::CCPoint screenPoint, float notches);
        // Whether one of its fields is being typed in, and the keys InputRouter passes on to it.
        bool isEditing() const;
        void confirmEdit();
        void cancelEdit();
        void stepEdit(int delta);

        // Called by its chips.
        void onChipClicked(GroupChip* chip);

    private:
        // The panel's fields, which keep their identity across rebuilds.
        enum class Field { AddGroup, EditorLayer, EditorLayer2, ZOrder };

        explicit Panel(EditorBridge& bridge);
        bool init() override;

        // Makes the panel's contents again from the selection's summary. Only refresh() calls it,
        // so no widget is taken away while it handles a click. keepFocus: the selection is the
        // same, so the field being typed in gets the keyboard back.
        void rebuild(bool keepFocus, SelectionSummary summary);
        void addLevelSection();
        void addObjectSection();
        void addGroupsSection();
        void addColorsSection();
        void addLayersSection();
        void addAdvancedSection();

        // Builders. Each places what it makes at the cursor and moves the cursor down.
        void addSection(std::string const& title, std::string const& note = "");
        void addTextRow(std::string const& label, std::string const& value, bool secondaryValue = false);
        void addHint(std::string const& text);
        void addButtonRow(std::vector<TextButton*> const& buttons);
        NumberField* addFieldRow(std::string const& label, Field field, std::optional<int> value, int min, int max);
        geode::Label* makeLabel(std::string const& text, float size, cocos2d::ccColor3B color, bool semibold = false);
        TextButton* makeButton(std::string const& text, std::function<void()> onClick, bool enabled = true);
        NumberField* makeField(Field field, std::optional<int> value, int min, int max, float width, std::string placeholder, bool confirmOnBlur);

        // Edits. Each first checks the selection is still the one shown.
        bool selectionUnchanged();
        void onFieldConfirmed(Field field, int value);
        void addGroup(int group);
        void addNextFreeGroup();
        void setZLayer(int zLayer);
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
        cocos2d::CCMenu* m_menu = nullptr;     // in m_content: the buttons and chips
        cocos2d::CCLayerColor* m_scrollbar = nullptr;
        Tooltip* m_tooltip = nullptr;

        SelectionSummary m_summary;
        EditorBridge::SelectionStamp m_stamp;
        bool m_built = false;
        bool m_frontmost = true;         // no popup was open over the editor last frame
        bool m_dirty = false;            // rebuild on the next frame
        std::optional<Field> m_refocus;  // the field to type in again after that rebuild
        float m_pollTimer = 0.f;

        std::vector<std::pair<Field, NumberField*>> m_fields;
        std::vector<TextButton*> m_buttons;
        std::vector<GroupChip*> m_chips;

        cocos2d::CCSize m_size;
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
