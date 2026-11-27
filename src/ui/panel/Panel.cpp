#include "ui/panel/Panel.hpp"

#include "core/Theme.hpp"
#include "ui/panel/GroupChip.hpp"
#include "ui/widgets/CheckBox.hpp"
#include "ui/widgets/NumberField.hpp"
#include "ui/widgets/TextButton.hpp"
#include "ui/widgets/Tooltip.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace geode::prelude;

using EditorPopup = carbon::EditorBridge::Popup;

namespace {
    constexpr char const* kMixed = "—";  // em dash: the selected objects differ
    constexpr char const* kEllipsis = "…";

    constexpr float kContentWidth = carbon::theme::panelWidth - 2 * carbon::theme::panelPadding;
    constexpr float kLabelGap = 4.f;        // least space between a row's label and its value
    constexpr float kAddFieldWidth = 24.f;  // the group ID field
    constexpr float kZLayerGap = 1.f;       // between the Z layer buttons
    constexpr float kScrollSnap = 0.25f;    // smooth scrolling stops this close to its target
    constexpr int kFastDragStep = 10;       // what one step of a drag changes with Shift held

    // Values changed elsewhere (vanilla's popups, its Paste State) show after at most this long. A
    // larger selection is only read again when Carbon sees it change, since reading it takes time.
    constexpr float kPollInterval = 0.25f;
    constexpr std::size_t kPollLimit = 2000;

    constexpr int kTooltipZOrder = 100;

    float easeOut(float t) {
        float inverse = 1.f - t;
        return 1.f - inverse * inverse * inverse;
    }

    // The groups Copy Groups copied, for Paste Groups. Kept while the game runs, so they can go to
    // another level too.
    std::vector<int>& copiedGroups() {
        static std::vector<int> groups;
        return groups;
    }

    // The Z layers vanilla's Edit Group popup offers, back to front.
    struct ZLayerName {
        int value;
        char const* name;
    };
    constexpr ZLayerName kZLayerNames[] = {
        {-5, "B5"}, {-3, "B4"}, {-1, "B3"}, {1, "B2"}, {3, "B1"}, {5, "T1"}, {7, "T2"}, {9, "T3"}, {11, "T4"},
    };

    std::string zLayerName(int value) {
        for (auto const& layer : kZLayerNames) {
            if (layer.value == value) return layer.name;
        }
        return value == 0 ? "Default" : std::to_string(value);
    }

    // GD's named color channels; the rest go by number.
    std::string channelName(int channel) {
        switch (channel) {
            case 1000: return "BG";
            case 1001: return "G1";
            case 1002: return "Line";
            case 1003: return "3DL";
            case 1004: return "Obj";
            case 1005: return "P1";
            case 1006: return "P2";
            case 1007: return "LBG";
            case 1009: return "G2";
            case 1010: return "Black";
            case 1011: return "White";
            case 1012: return "Lighter";
            case 1013: return "MG";
            case 1014: return "MG2";
            default: return std::to_string(channel);
        }
    }

    std::string colorText(carbon::SelectionSummary::Color const& color) {
        auto text = color.channel ? channelName(*color.channel) : std::string(kMixed);
        if (color.defaults == color.changeable) text += " (default)";
        if (color.hsv == color.changeable) text += " · HSV";
        else if (color.hsv > 0) text += fmt::format(" · HSV {}", kMixed);
        return text;
    }

    // The object value a field edits; the group fields edit none.
    std::optional<carbon::ObjectValue> objectValue(carbon::Panel::Field field) {
        using Field = carbon::Panel::Field;
        using carbon::ObjectValue;
        switch (field) {
            case Field::EditorLayer: return ObjectValue::EditorLayer;
            case Field::EditorLayer2: return ObjectValue::EditorLayer2;
            case Field::ZOrder: return ObjectValue::ZOrder;
            case Field::Channel: return ObjectValue::Channel;
            case Field::EnterChannel: return ObjectValue::EnterChannel;
            case Field::Material: return ObjectValue::Material;
            case Field::ControlID: return ObjectValue::ControlID;
            case Field::AddGroup:
            case Field::GroupIDOffset:
                return std::nullopt;
        }
        return std::nullopt;
    }

    carbon::EditorBridge::Range fieldRange(carbon::Panel::Field field) {
        using Field = carbon::Panel::Field;
        if (auto value = objectValue(field)) return carbon::EditorBridge::range(*value);
        if (field == Field::GroupIDOffset) return {0, carbon::EditorBridge::kMaxGroupIDOffset};
        return {carbon::EditorBridge::kMinGroup, carbon::EditorBridge::kMaxGroup};
    }

    ccColor4B toColor4B(ccColor3B color, float opacity = 1.f) {
        return {color.r, color.g, color.b, static_cast<GLubyte>(opacity * 255.f + 0.5f)};
    }

    CCRect screenRect(CCNode* node) {
        auto size = node->getContentSize();
        auto bottomLeft = node->convertToWorldSpace({0.f, 0.f});
        auto topRight = node->convertToWorldSpace({size.width, size.height});
        return {bottomLeft.x, bottomLeft.y, topRight.x - bottomLeft.x, topRight.y - bottomLeft.y};
    }

    void popCodePoint(std::string& text) {
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
        if (!text.empty()) text.pop_back();
    }

    // Sets a label's text, shortened with an ellipsis until it fits the width.
    void fitText(Label* label, std::string const& text, float maxWidth) {
        label->setString(text.c_str());
        if (label->getScaledContentSize().width <= maxWidth) return;
        auto cut = text;
        while (!cut.empty()) {
            popCodePoint(cut);
            auto shortened = cut + kEllipsis;
            label->setString(shortened.c_str());
            if (label->getScaledContentSize().width <= maxWidth) return;
        }
    }
}

carbon::Panel::Panel(EditorBridge& bridge) : m_bridge(bridge) {}

carbon::Panel* carbon::Panel::create(EditorBridge& bridge) {
    auto ret = new Panel(bridge);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::Panel::init() {
    if (!CCNode::init()) return false;

    this->setAnchorPoint({0.f, 0.f});

    m_background = CCLayerColor::create(toColor4B(theme::bgPanel));
    this->addChild(m_background);
    m_border = CCLayerColor::create(toColor4B(theme::border));
    this->addChild(m_border, 1);

    m_scrollbar = CCLayerColor::create(toColor4B(theme::textSecondary, theme::scrollbarOpacity));
    m_scrollbar->setVisible(false);
    this->addChild(m_scrollbar, 2);

    m_tooltip = Tooltip::create();
    this->addChild(m_tooltip, kTooltipZOrder);

    // Nothing is selected when the editor opens, so the panel starts away.
    this->setVisible(false);
    return true;
}

void carbon::Panel::layout(CCSize screen) {
    m_size = CCSize{theme::panelWidth, screen.height};
    m_screenWidth = screen.width;
    this->setContentSize(m_size);
    this->applySlide();
    m_background->setContentSize(m_size);
    m_border->setContentSize({theme::dividerWidth, m_size.height});
    m_border->setPosition({0.f, 0.f});
    m_tooltip->hide();

    m_scroll = std::clamp(m_scroll, 0.f, this->maxScroll());
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
    this->applyScroll();
}

bool carbon::Panel::contains(CCPoint screenPoint) {
    // Sliding away, it no longer takes the mouse.
    return this->isVisible() && this->isShown() && this->boundingBox().containsPoint(screenPoint);
}

float carbon::Panel::coveredWidth() {
    return this->isVisible() ? theme::panelWidth * easeOut(m_slide) : 0.f;
}

void carbon::Panel::applySlide() {
    this->setPosition({m_screenWidth - theme::panelWidth * easeOut(m_slide), 0.f});
}

void carbon::Panel::updateMenuEnabled() {
    // The canvas belongs to the playtest: the panel only shows. Sliding away, it is only a picture.
    if (m_menu) m_menu->setEnabled(this->isShown() && !m_summary.playtesting);
}

void carbon::Panel::setOpen(bool open) {
    if (m_open == open) return;
    m_open = open;
    if (!open) {
        // What was being typed for the old selection goes, confirming nothing.
        for (auto const& [field, widget] : m_fields) widget->discard();
        m_tooltipChip = nullptr;
        m_tooltip->hide();
    }
    if (this->isShown()) this->setVisible(true);
    this->updateMenuEnabled();
    this->updateHover();
}

void carbon::Panel::setAway(bool away) {
    if (m_away == away) return;
    m_away = away;
    if (away) {
        this->cancelEdit();
        m_tooltipChip = nullptr;
        m_tooltip->hide();
    }
    if (this->isShown()) this->setVisible(true);
    this->updateMenuEnabled();
    this->updateHover();
}

void carbon::Panel::refresh(float dt) {
    // A popup closing may have changed what it edited.
    bool frontmost = m_bridge.isFrontmost();
    if (frontmost && !m_frontmost) m_dirty = true;
    m_frontmost = frontmost;

    if (m_open && m_bridge.isPlaytesting() != m_summary.playtesting) m_dirty = true;

    bool newSelection = m_bridge.selectionStamp() != m_stamp;
    // A drag ends if what it changes went away; while it lasts, only its field shows the value.
    if (m_drag && (newSelection || m_bridge.isPlaytesting())) this->endDrag();

    m_pollTimer += dt;
    bool poll = !this->isEditing() && m_pollTimer >= kPollInterval && m_summary.count <= kPollLimit;
    if (!m_drag && (m_dirty || newSelection || poll)) {
        m_pollTimer = 0.f;
        // A new selection starts over: nothing typed for the last one carries over.
        if (newSelection) m_refocus.reset();
        auto summary = summarize(m_bridge);
        if (summary.count == 0) {
            // Nothing selected: the panel slides away, showing the last selection until it's gone.
            m_dirty = false;
            m_stamp = m_bridge.selectionStamp();
            this->setOpen(false);
        }
        else {
            // The panel shows only the summary, so a new selection that looks the same (painting
            // places and selects one object after another) changes nothing on screen.
            bool remake = !m_built || m_dirty || summary != m_summary || (newSelection && this->isEditing());
            if (remake) this->rebuild(!newSelection, std::move(summary));
            else m_stamp = m_bridge.selectionStamp();
            this->setOpen(true);
        }
    }

    float target = this->isShown() ? 1.f : 0.f;
    if (m_slide != target) {
        float step = dt / theme::panelSlideDuration;
        m_slide = target > m_slide ? std::min(1.f, m_slide + step) : std::max(0.f, m_slide - step);
        this->applySlide();
        if (m_slide == 0.f) this->setVisible(false);
    }

    if (m_scroll != m_scrollTarget) {
        m_scroll += (m_scrollTarget - m_scroll) * std::min(1.f, dt * theme::drawerScrollSmoothing);
        if (std::abs(m_scrollTarget - m_scroll) < kScrollSnap) m_scroll = m_scrollTarget;
        this->applyScroll();
    }

    if (m_tooltipChip && !m_tooltip->isVisible()) {
        m_tooltipTimer += dt;
        if (m_tooltipTimer >= theme::tooltipDelay) this->showTooltip();
    }
}

void carbon::Panel::rebuild(bool keepFocus, SelectionSummary summary) {
    auto refocus = m_refocus;
    m_refocus.reset();
    m_dirty = false;
    m_pollTimer = 0.f;

    // With the same selection, the field that has the keyboard keeps it: clicking into one field
    // confirms the last one, and that edit rebuilds the panel on the next frame.
    if (keepFocus && !refocus) {
        for (auto const& [field, widget] : m_fields) {
            if (widget->isEditing()) refocus = field;
        }
    }

    // Fields being typed in stop first, confirming nothing.
    for (auto const& [field, widget] : m_fields) widget->discard();
    if (m_content) m_content->removeFromParent();
    m_fields.clear();
    m_buttons.clear();
    m_chips.clear();
    m_checkBoxes.clear();
    m_tooltipChip = nullptr;
    m_tooltip->hide();

    m_summary = std::move(summary);
    m_stamp = m_bridge.selectionStamp();
    m_built = true;

    m_content = CCNode::create();
    this->addChild(m_content);
    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    m_menu->setContentSize({0.f, 0.f});
    m_content->addChild(m_menu);

    m_cursor = 0.f;
    m_firstSection = true;
    m_groupsTop = m_groupsBottom = 0.f;
    // Always in this order, for a selection: with none the panel is away. Double-clicking an object
    // opens what it has of its own.
    this->addGroupsSection();
    if (m_summary.base.changeable > 0 || m_summary.detail.changeable > 0) this->addColorsSection();
    this->addLayersSection();
    this->addFlowControlSection();
    this->addVisualOptionsSection();
    this->addGameplayOptionsSection();
    m_contentHeight = -m_cursor + 2 * theme::panelPadding;
    this->updateMenuEnabled();

    m_scroll = std::clamp(m_scroll, 0.f, this->maxScroll());
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
    this->applyScroll();

    if (refocus) {
        if (auto widget = this->findField(*refocus)) widget->startEditing();
    }
}

void carbon::Panel::addGroupsSection() {
    auto const& groups = m_summary.groups;
    m_groupsTop = m_cursor;
    this->addSection("Groups", groups.empty() ? "" : std::to_string(groups.size()));

    if (groups.empty()) {
        this->addHint(m_summary.count == 1 ? "Not in any group" : "None of them is in a group");
    }
    else {
        // Chips flow left to right and wrap.
        float top = m_cursor - theme::panelRowGap;
        float x = 0.f;
        for (auto const& group : groups) {
            bool partial = group.holders < m_summary.count;
            auto chip = GroupChip::create(this, group.id, partial, group.parents > 0);
            chip->setEnabled(!m_summary.playtesting);
            float width = chip->getContentSize().width;
            if (x > 0.f && x + width > kContentWidth) {
                x = 0.f;
                top -= theme::chipHeight + theme::chipGap;
            }
            chip->setPosition({x, top - theme::chipHeight});
            m_menu->addChild(chip);
            m_chips.push_back(chip);
            x += width + theme::chipGap;
        }
        m_cursor = top - theme::chipHeight;
    }

    // A group ID field with Add, then Next free, which adds the lowest unused group from the
    // GroupID Offset up.
    float top = m_cursor - theme::panelRowGap - theme::panelButtonGap;
    auto field = this->makeField(Field::AddGroup, std::nullopt, EditorBridge::kMinGroup, EditorBridge::kMaxGroup, kAddFieldWidth, "ID", false);
    field->setPosition({0.f, top - (theme::panelButtonHeight + theme::panelFieldHeight) / 2.f});
    auto add = this->makeButton("Add", [this, field] {
        if (auto group = field->typedValue()) this->addGroup(*group);
    });
    auto next = this->makeButton("Next free", [this] { this->addNextFreeGroup(); });
    float x = kAddFieldWidth + theme::panelButtonGap;
    add->setPosition({x, top - theme::panelButtonHeight});
    x += add->getContentSize().width + theme::panelButtonGap;
    next->setPosition({x, top - theme::panelButtonHeight});
    m_cursor = top - theme::panelButtonHeight - theme::panelRowGap;

    this->addFieldRow("GroupID offset", Field::GroupIDOffset, m_summary.groupIDOffset, 0, EditorBridge::kMaxGroupIDOffset);
    m_groupsBottom = m_cursor;
}

void carbon::Panel::addColorsSection() {
    this->addSection("Colors");
    if (m_summary.base.changeable > 0) this->addTextRow("Base", colorText(m_summary.base));
    if (m_summary.detail.changeable > 0) this->addTextRow("Detail", colorText(m_summary.detail));
    this->addButtonRow({
        this->makeButton("Edit colors", [this] { this->openPopup(EditorPopup::Colors); }, m_summary.canEditColors),
        this->makeButton("Live edit", [this] { this->openPopup(EditorPopup::LiveColors); }),
    });
}

void carbon::Panel::addLayersSection() {
    this->addSection("Layers");
    auto layerRange = EditorBridge::range(ObjectValue::EditorLayer);
    this->addFieldRow("Editor layer", Field::EditorLayer, m_summary.editorLayer, layerRange.min, layerRange.max);
    this->addFieldRow("Editor layer 2", Field::EditorLayer2, m_summary.editorLayer2, layerRange.min, layerRange.max);

    // Z layer: what the objects draw on, then one button per layer.
    auto zLayer = m_summary.zLayer;
    auto zText = zLayer ? zLayerName(*zLayer) : std::string(kMixed);
    if (zLayer && m_summary.zLayerDefault) zText += " (default)";
    this->addTextRow("Z layer", zText);

    constexpr auto layers = std::size(kZLayerNames);
    float width = (kContentWidth - (layers - 1) * kZLayerGap) / layers;
    float top = m_cursor;
    bool changeable = m_summary.zLayerFixed < m_summary.count;
    for (std::size_t i = 0; i < layers; ++i) {
        int value = kZLayerNames[i].value;
        auto button = this->makeButton(kZLayerNames[i].name, [this, value] { this->setZLayer(value); }, changeable);
        button->setWidth(width);
        button->setActive(zLayer == value);
        button->setPosition({static_cast<float>(i) * (width + kZLayerGap), top - theme::panelButtonHeight});
    }
    m_cursor = top - theme::panelButtonHeight - theme::panelRowGap;

    auto zRange = EditorBridge::range(ObjectValue::ZOrder);
    this->addFieldRow("Z order", Field::ZOrder, m_summary.zOrder, zRange.min, zRange.max);
}

void carbon::Panel::addFlowControlSection() {
    this->addSection("Flow Control");
    auto add = [this](char const* label, Field field, std::optional<int> value) {
        auto range = fieldRange(field);
        this->addFieldRow(label, field, value, range.min, range.max);
    };
    // Only triggers have a channel (the ones vanilla can order) and a Control ID.
    if (m_summary.orderable > 0) add("Channel", Field::Channel, m_summary.channel);
    add("Enter channel", Field::EnterChannel, m_summary.enterChannel);
    add("Material", Field::Material, m_summary.material);
    if (m_summary.triggers > 0) add("Control ID", Field::ControlID, m_summary.controlID);

    // The Extra popup's options used most, as tick boxes.
    this->addCheckBoxes({
        {ObjectFlag::DontFade, "Don't Fade"},
        {ObjectFlag::DontEnter, "Don't Enter"},
        {ObjectFlag::NoTouch, "No Touch"},
        {ObjectFlag::Hide, "Hide"},
    });
}

void carbon::Panel::addVisualOptionsSection() {
    this->addSection("Visual Options");
    this->addCheckBoxes({
        {ObjectFlag::NoEffects, "No Effects"},
        {ObjectFlag::HighDetail, "High Detail"},
        {ObjectFlag::NoGlow, "No Glow"},
        {ObjectFlag::NoParticles, "No Particles"},
        {ObjectFlag::NoAudioScale, "No Audio Scale"},
        {ObjectFlag::ScaleStick, "Scale Stick"},
    });
}

void carbon::Panel::addGameplayOptionsSection() {
    this->addSection("Gameplay Options");
    std::vector<std::pair<ObjectFlag, char const*>> flags{
        {ObjectFlag::GroupParent, "Group Parent"},
        {ObjectFlag::AreaParent, "Area Parent"},
        {ObjectFlag::DontBoostX, "Don't Boost X"},
        {ObjectFlag::DontBoostY, "Don't Boost Y"},
        {ObjectFlag::Passable, "Passable"},
        {ObjectFlag::NonStickX, "Non-Stick X"},
        {ObjectFlag::NonStickY, "Non-Stick Y"},
        {ObjectFlag::ExtraSticky, "Extra Sticky"},
        {ObjectFlag::IceBlock, "Ice Block"},
        {ObjectFlag::GripSlope, "Grip Slope"},
        {ObjectFlag::ExtendedCollision, "Extended Collision"},
    };
    // Only triggers have these two.
    if (m_summary.triggers > 0) {
        flags.push_back({ObjectFlag::SinglePTouch, "Single PTouch"});
        flags.push_back({ObjectFlag::CenterEffect, "Center Effect"});
    }
    this->addCheckBoxes(flags);
}

void carbon::Panel::addSection(std::string const& title, std::string const& note) {
    if (!m_firstSection) {
        m_cursor -= theme::panelSectionGap / 2.f;
        auto divider = CCLayerColor::create(toColor4B(theme::border), kContentWidth, theme::dividerWidth);
        divider->setPosition({0.f, m_cursor - theme::dividerWidth / 2.f});
        m_content->addChild(divider);
        m_cursor -= theme::panelSectionGap / 2.f;
    }
    m_firstSection = false;

    float middle = m_cursor - theme::panelRowHeight / 2.f;
    auto label = this->makeLabel(title, theme::sectionTitle, theme::textPrimary, true);
    label->setAnchorPoint({0.f, 0.5f});
    label->setPosition({0.f, middle});
    if (!note.empty()) {
        auto noteLabel = this->makeLabel(note, theme::smallText, theme::textSecondary);
        noteLabel->setAnchorPoint({1.f, 0.5f});
        noteLabel->setPosition({kContentWidth, middle});
    }
    m_cursor -= theme::panelRowHeight;
}

void carbon::Panel::addTextRow(std::string const& label, std::string const& value, bool secondaryValue) {
    float middle = m_cursor - theme::panelRowHeight / 2.f;
    auto left = this->makeLabel(label, theme::bodyText, theme::textPrimary);
    left->setAnchorPoint({0.f, 0.5f});
    left->setPosition({0.f, middle});
    auto right = this->makeLabel(value, theme::bodyText, secondaryValue ? theme::textSecondary : theme::textPrimary);
    right->setAnchorPoint({1.f, 0.5f});
    right->setPosition({kContentWidth, middle});

    // When both don't fit, the longer one gives way.
    float leftWidth = left->getScaledContentSize().width;
    float rightWidth = right->getScaledContentSize().width;
    float room = kContentWidth - (value.empty() ? 0.f : kLabelGap);
    if (leftWidth + rightWidth > room) {
        if (leftWidth >= rightWidth) fitText(left, label, std::max(0.f, room - rightWidth));
        else fitText(right, value, std::max(0.f, room - leftWidth));
    }
    m_cursor -= theme::panelRowHeight;
}

void carbon::Panel::addHint(std::string const& text) {
    auto label = this->makeLabel(text, theme::smallText, theme::textSecondary);
    label->setAnchorPoint({0.f, 1.f});
    label->setMaxWidth(kContentWidth / label->getScale());
    float top = m_cursor - theme::panelRowGap;
    label->setPosition({0.f, top});
    m_cursor = top - label->getScaledContentSize().height;
}

void carbon::Panel::addButtonRow(std::vector<TextButton*> const& buttons) {
    // Left to right, wrapping when the row is full.
    float top = m_cursor - theme::panelRowGap - theme::panelButtonGap;
    float x = 0.f;
    for (auto button : buttons) {
        float width = std::min(button->getContentSize().width, kContentWidth);
        button->setWidth(width);
        if (x > 0.f && x + width > kContentWidth) {
            x = 0.f;
            top -= theme::panelButtonHeight + theme::panelButtonGap;
        }
        button->setPosition({x, top - theme::panelButtonHeight});
        x += width + theme::panelButtonGap;
    }
    m_cursor = top - theme::panelButtonHeight;
}

carbon::NumberField* carbon::Panel::addFieldRow(std::string const& label, Field field, std::optional<int> value, int min, int max) {
    m_cursor -= theme::panelRowGap / 2.f;
    float middle = m_cursor - theme::panelRowHeight / 2.f;
    auto text = this->makeLabel(label, theme::bodyText, theme::textPrimary);
    text->setAnchorPoint({0.f, 0.5f});
    text->setPosition({0.f, middle});
    fitText(text, label, kContentWidth - theme::panelFieldWidth - kLabelGap);

    auto widget = this->makeField(field, value, min, max, theme::panelFieldWidth, kMixed, true);
    widget->setPosition({kContentWidth - theme::panelFieldWidth, middle - theme::panelFieldHeight / 2.f});
    m_cursor -= theme::panelRowHeight + theme::panelRowGap / 2.f;
    return widget;
}

void carbon::Panel::addCheckBoxes(std::vector<std::pair<ObjectFlag, char const*>> const& flags) {
    // Two to a row; one whose label doesn't fit half the row takes a row of its own.
    float column = kContentWidth / 2.f;
    bool rowOpen = false;  // a box sits in the left half of the current row
    for (auto const& [flag, text] : flags) {
        auto box = CheckBox::create(text, [this, flag] { this->toggleFlag(flag); });
        auto holders = m_summary.flags[static_cast<std::size_t>(flag)];
        auto applicable = this->flagHolders(flag);
        box->setState(
            holders == 0 ? CheckBox::State::Off
                : holders == applicable ? CheckBox::State::On
                : CheckBox::State::Mixed
        );
        box->setEnabled(!m_summary.playtesting);
        bool wide = box->getContentSize().width > column - theme::checkBoxGap;
        if (rowOpen && !wide) {
            box->setPosition({column, m_cursor - theme::panelRowHeight});
            m_cursor -= theme::panelRowHeight;
            rowOpen = false;
        }
        else {
            if (rowOpen) m_cursor -= theme::panelRowHeight;
            box->setPosition({0.f, m_cursor - theme::panelRowHeight});
            if (wide) m_cursor -= theme::panelRowHeight;
            rowOpen = !wide;
        }
        m_menu->addChild(box);
        m_checkBoxes.push_back(box);
    }
    if (rowOpen) m_cursor -= theme::panelRowHeight;
}

std::size_t carbon::Panel::flagHolders(ObjectFlag flag) const {
    // How many selected objects can have the option.
    bool triggerOnly = flag == ObjectFlag::SinglePTouch || flag == ObjectFlag::CenterEffect;
    return triggerOnly ? m_summary.triggers : m_summary.count;
}

Label* carbon::Panel::makeLabel(std::string const& text, float size, ccColor3B color, bool semibold) {
    auto label = Label::create(text, semibold ? theme::fontSemibold : theme::fontRegular);
    label->setScale(size / theme::fontEm);
    label->setColor(color);
    m_content->addChild(label);
    return label;
}

carbon::TextButton* carbon::Panel::makeButton(std::string const& text, std::function<void()> onClick, bool enabled) {
    auto button = TextButton::create(text, std::move(onClick));
    button->setEnabled(enabled && !m_summary.playtesting);
    m_menu->addChild(button);
    m_buttons.push_back(button);
    return button;
}

carbon::NumberField* carbon::Panel::makeField(Field field, std::optional<int> value, int min, int max, float width, std::string placeholder, bool confirmOnBlur) {
    NumberField::Options options;
    options.width = width;
    options.min = min;
    options.max = max;
    options.placeholder = std::move(placeholder);
    options.confirmOnBlur = confirmOnBlur;
    auto widget = NumberField::create(std::move(options), [this, field](int typed) {
        this->onFieldConfirmed(field, typed);
    });
    widget->setValue(value);
    widget->setEnabled(!m_summary.playtesting);
    m_content->addChild(widget);
    m_fields.emplace_back(field, widget);
    return widget;
}

carbon::NumberField* carbon::Panel::findField(Field field) const {
    for (auto const& [kind, widget] : m_fields) {
        if (kind == field) return widget;
    }
    return nullptr;
}

bool carbon::Panel::selectionUnchanged() {
    // An edit applies to the selection the panel shows, and never during a playtest.
    if (m_bridge.selectionStamp() == m_stamp && !m_bridge.isPlaytesting()) return true;
    m_dirty = true;
    return false;
}

void carbon::Panel::onFieldConfirmed(Field field, int value) {
    if (!this->selectionUnchanged()) return;
    if (auto objectField = objectValue(field)) {
        m_bridge.setValue(m_bridge.selection(), *objectField, value);
    }
    else if (field == Field::GroupIDOffset) {
        m_bridge.setGroupIDOffset(value);
    }
    else {
        m_bridge.addGroup(m_bridge.selection(), value);
        // Enter in the ID field adds the group and keeps typing there, for the next one.
        m_refocus = Field::AddGroup;
    }
    m_dirty = true;
}

void carbon::Panel::addGroup(int group) {
    if (!this->selectionUnchanged()) return;
    m_bridge.addGroup(m_bridge.selection(), group);
    m_dirty = true;
}

void carbon::Panel::addNextFreeGroup() {
    if (!this->selectionUnchanged()) return;
    this->addGroup(m_bridge.nextFreeGroup());
}

void carbon::Panel::copyGroups() {
    auto& copied = copiedGroups();
    copied.clear();
    for (auto const& group : m_summary.groups) copied.push_back(group.id);
}

void carbon::Panel::pasteGroups() {
    if (!this->selectionUnchanged()) return;
    // The copied groups join the ones the objects have (up to vanilla's ten), as one undo step.
    m_bridge.addGroups(m_bridge.selection(), copiedGroups());
    m_dirty = true;
}

void carbon::Panel::setZLayer(int zLayer) {
    if (!this->selectionUnchanged()) return;
    m_bridge.setZLayer(m_bridge.selection(), zLayer);
    m_dirty = true;
}

void carbon::Panel::toggleFlag(ObjectFlag flag) {
    if (!this->selectionUnchanged()) return;
    // Every selected object gets it on, unless they all have it on already.
    bool on = m_summary.flags[static_cast<std::size_t>(flag)] < this->flagHolders(flag);
    m_bridge.setFlag(m_bridge.selection(), flag, on);
    m_dirty = true;
}

void carbon::Panel::openPopup(EditorPopup popup) {
    if (!this->selectionUnchanged()) return;
    m_bridge.open(popup);
}

void carbon::Panel::onChipClicked(GroupChip* chip) {
    if (!m_hasHoverPoint || !this->selectionUnchanged()) return;
    bool onCross = chip->crossRect().containsPoint(chip->convertToNodeSpace(m_hoverPoint));
    if (onCross) {
        m_bridge.removeGroup(m_bridge.selection(), chip->group());
    }
    else if (m_summary.count == 1) {
        // Vanilla's Add Group Parent works on one object only.
        m_bridge.toggleGroupParent(m_bridge.selection().front(), chip->group());
    }
    else {
        return;
    }
    m_dirty = true;
}

std::optional<carbon::Panel::Field> carbon::Panel::fieldAt(CCPoint screenPoint) {
    if (!this->contains(screenPoint)) return std::nullopt;
    for (auto const& [field, widget] : m_fields) {
        if (screenRect(widget).containsPoint(screenPoint)) return field;
    }
    return std::nullopt;
}

void carbon::Panel::editField(Field field) {
    auto widget = this->findField(field);
    if (!widget || !this->selectionUnchanged()) return;
    widget->startEditing();
}

bool carbon::Panel::beginDrag(Field field) {
    auto widget = this->findField(field);
    if (field == Field::AddGroup || !widget || !widget->isEnabled() || !this->selectionUnchanged()) return false;
    // A field being typed in stops first, keeping what was typed.
    this->confirmEdit();
    if (auto value = objectValue(field)) m_bridge.beginDrag(m_bridge.selection());
    m_drag = Drag{field, widget->value(), 0};
    this->setTooltipChip(nullptr);
    return true;
}

void carbon::Panel::dragTo(float distance, bool fast) {
    if (!m_drag) return;
    int steps = static_cast<int>(std::trunc(distance / theme::scrubPointsPerStep));
    int offset = steps * (fast ? kFastDragStep : 1);
    if (offset == m_drag->offset) return;
    m_drag->offset = offset;

    auto widget = this->findField(m_drag->field);
    auto range = fieldRange(m_drag->field);
    if (m_drag->field == Field::GroupIDOffset) {
        int value = std::clamp(m_drag->start.value_or(0) + offset, range.min, range.max);
        m_bridge.setGroupIDOffset(value);
        if (widget) widget->showText(std::to_string(value));
        return;
    }

    m_bridge.dragValue(*objectValue(m_drag->field), offset);
    if (!widget) return;
    // Objects that shared a value show the new one; objects that differed show how far each moved.
    if (m_drag->start) widget->showText(std::to_string(std::clamp(*m_drag->start + offset, range.min, range.max)));
    else widget->showText(offset > 0 ? fmt::format("+{}", offset) : std::to_string(offset));
}

void carbon::Panel::endDrag() {
    if (!m_drag) return;
    if (objectValue(m_drag->field)) m_bridge.endDrag();
    m_drag.reset();
    m_dirty = true;
}

std::vector<carbon::ContextMenu::Item> carbon::Panel::menuItemsAt(CCPoint screenPoint) {
    if (!m_content || m_summary.count == 0 || m_summary.playtesting || !this->contains(screenPoint)) return {};
    // The Groups section's menu.
    auto local = m_content->convertToNodeSpace(screenPoint);
    if (local.y > m_groupsTop || local.y < m_groupsBottom) return {};

    std::vector<ContextMenu::Item> items;
    items.push_back({
        "Copy Groups", "",
        [this] { return !m_summary.groups.empty(); },
        [this] { this->copyGroups(); },
    });
    items.push_back({
        "Paste Groups", "",
        [] { return !copiedGroups().empty(); },
        [this] { this->pasteGroups(); },
    });
    return items;
}

bool carbon::Panel::isEditing() const {
    return std::any_of(m_fields.begin(), m_fields.end(), [](auto const& entry) {
        return entry.second->isEditing();
    });
}

void carbon::Panel::confirmEdit() {
    for (auto const& [field, widget] : m_fields) {
        if (widget->isEditing()) return widget->confirm();
    }
}

void carbon::Panel::cancelEdit() {
    for (auto const& [field, widget] : m_fields) {
        if (widget->isEditing()) return widget->cancel();
    }
}

void carbon::Panel::stepEdit(int delta) {
    for (auto const& [field, widget] : m_fields) {
        if (widget->isEditing()) return widget->step(delta);
    }
}

bool carbon::Panel::scrollWheel(CCPoint screenPoint, float notches) {
    if (!this->contains(screenPoint)) return false;
    m_scrollTarget = std::clamp(m_scrollTarget - notches * theme::panelScrollStep, 0.f, this->maxScroll());
    return true;
}

float carbon::Panel::maxScroll() const {
    return std::max(0.f, m_contentHeight - m_size.height);
}

void carbon::Panel::applyScroll() {
    if (m_content) m_content->setPosition({theme::panelPadding, m_size.height - theme::panelPadding + m_scroll});
    this->updateScrollbar();
    // The contents moved under a mouse that stayed still.
    if (m_hasHoverPoint) this->updateHover();
    if (m_tooltip->isVisible() && m_tooltipChip) m_tooltip->showAt(screenRect(m_tooltipChip));
}

void carbon::Panel::updateScrollbar() {
    float max = this->maxScroll();
    float track = m_size.height - 2 * theme::panelPadding;
    if (max <= 0.f || track <= 0.f || m_contentHeight <= 0.f) {
        m_scrollbar->setVisible(false);
        return;
    }
    float length = std::clamp(track * m_size.height / m_contentHeight, theme::scrollbarMinLength, track);
    float top = theme::panelPadding + track - (m_scroll / max) * (track - length);
    m_scrollbar->setContentSize({theme::scrollbarWidth, length});
    m_scrollbar->setPosition({m_size.width - theme::scrollbarGap - theme::scrollbarWidth, top - length});
    m_scrollbar->setVisible(true);
}

void carbon::Panel::hover(CCPoint screenPoint) {
    m_hoverPoint = screenPoint;
    m_hasHoverPoint = true;
    this->updateHover();
}

void carbon::Panel::clearHover() {
    m_hasHoverPoint = false;
    this->updateHover();
}

void carbon::Panel::updateHover() {
    if (!m_menu) return;
    bool inside = m_hasHoverPoint && this->contains(m_hoverPoint);
    auto local = inside ? m_menu->convertToNodeSpace(m_hoverPoint) : CCPoint{};

    for (auto button : m_buttons) {
        button->setHovered(inside && button->boundingBox().containsPoint(local));
    }
    for (auto box : m_checkBoxes) {
        box->setHovered(inside && box->boundingBox().containsPoint(local));
    }
    for (auto const& [field, widget] : m_fields) {
        widget->setHovered(inside && screenRect(widget).containsPoint(m_hoverPoint));
    }

    GroupChip* hovered = nullptr;
    for (auto chip : m_chips) {
        bool over = inside && chip->boundingBox().containsPoint(local);
        bool overCross = over && chip->crossRect().containsPoint(chip->convertToNodeSpace(m_hoverPoint));
        chip->setHover(over, overCross);
        if (over) hovered = chip;
    }
    if (hovered != m_tooltipChip && !m_drag) this->setTooltipChip(hovered);
}

void carbon::Panel::setTooltipChip(GroupChip* chip) {
    m_tooltipChip = chip;
    m_tooltipTimer = 0.f;
    if (!chip) {
        m_tooltip->hide();
        return;
    }
    // Moving from one chip to the next shows the next tooltip at once.
    if (m_tooltip->isVisible()) this->showTooltip();
}

void carbon::Panel::showTooltip() {
    if (!m_tooltipChip) return;
    int group = m_tooltipChip->group();
    auto entry = std::find_if(m_summary.groups.begin(), m_summary.groups.end(), [group](auto const& candidate) {
        return candidate.id == group;
    });
    if (entry == m_summary.groups.end()) return;

    std::vector<std::string> details;
    if (entry->holders < m_summary.count) {
        details.push_back(fmt::format("{} of the {} selected objects are in it", entry->holders, m_summary.count));
    }
    if (m_summary.count == 1 && entry->parents > 0) {
        details.push_back("This object is its parent");
        details.push_back("Click to take that away");
    }
    else if (m_summary.count == 1) {
        details.push_back("Click to make this object its parent");
    }
    else {
        if (entry->parents > 0) {
            details.push_back(fmt::format("{} of them {} its parent", entry->parents, entry->parents == 1 ? "is" : "are"));
        }
        details.push_back("Select one object to make it the parent");
    }
    details.push_back("Click the cross to remove the group");

    m_tooltip->setText(fmt::format("Group {}", group), details);
    m_tooltip->showAt(screenRect(m_tooltipChip));
}
