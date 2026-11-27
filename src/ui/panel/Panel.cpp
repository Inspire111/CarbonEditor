#include "ui/panel/Panel.hpp"

#include "core/Theme.hpp"
#include "data/ObjectNames.hpp"
#include "ui/panel/GroupChip.hpp"
#include "ui/widgets/NumberField.hpp"
#include "ui/widgets/TextButton.hpp"
#include "ui/widgets/Tooltip.hpp"

#include <algorithm>
#include <cmath>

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

    // Values changed elsewhere (vanilla's popups, its Paste State) show after at most this long. A
    // larger selection is only read again when Carbon sees it change, since reading it takes time.
    constexpr float kPollInterval = 0.25f;
    constexpr std::size_t kPollLimit = 2000;

    constexpr int kTooltipZOrder = 100;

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

    char const* optionName(carbon::ObjectOption option) {
        using carbon::ObjectOption;
        switch (option) {
            case ObjectOption::DontFade: return "Don't Fade";
            case ObjectOption::DontEnter: return "Don't Enter";
            case ObjectOption::NoEffects: return "No Effects";
            case ObjectOption::GroupParent: return "Group Parent";
            case ObjectOption::AreaParent: return "Area Parent";
            case ObjectOption::HighDetail: return "High Detail";
            case ObjectOption::NoGlow: return "No Glow";
            case ObjectOption::NoTouch: return "No Touch";
            case ObjectOption::Passable: return "Passable";
            case ObjectOption::Hide: return "Hide";
            case ObjectOption::NonStickX: return "Non-Stick X";
            case ObjectOption::NonStickY: return "Non-Stick Y";
            case ObjectOption::ExtraSticky: return "Extra Sticky";
            case ObjectOption::IceBlock: return "Ice Block";
            case ObjectOption::GripSlope: return "Grip Slope";
            case ObjectOption::ScaleStick: return "Scale Stick";
            case ObjectOption::DontBoostX: return "Don't Boost X";
            case ObjectOption::DontBoostY: return "Don't Boost Y";
            case ObjectOption::NoParticles: return "No Particles";
            case ObjectOption::NoAudioScale: return "No Audio Scale";
            case ObjectOption::ExtendedCollision: return "Extended Collision";
            case ObjectOption::Count: break;
        }
        return "";
    }

    std::string withThousands(int value) {
        auto digits = std::to_string(std::abs(value));
        std::string text;
        for (std::size_t i = 0; i < digits.size(); ++i) {
            if (i > 0 && (digits.size() - i) % 3 == 0) text += ',';
            text += digits[i];
        }
        return value < 0 ? "-" + text : text;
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
    return true;
}

void carbon::Panel::layout(CCSize screen) {
    m_size = CCSize{theme::panelWidth, screen.height};
    this->setContentSize(m_size);
    this->setPosition({screen.width - theme::panelWidth, 0.f});
    m_background->setContentSize(m_size);
    m_border->setContentSize({theme::dividerWidth, m_size.height});
    m_border->setPosition({0.f, 0.f});
    m_tooltip->hide();

    m_scroll = std::clamp(m_scroll, 0.f, this->maxScroll());
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
    this->applyScroll();
}

bool carbon::Panel::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}

void carbon::Panel::refresh(float dt) {
    // A popup closing may have changed what it edited.
    bool frontmost = m_bridge.isFrontmost();
    if (frontmost && !m_frontmost) m_dirty = true;
    m_frontmost = frontmost;

    if (m_bridge.isPlaytesting() != m_summary.playtesting) m_dirty = true;

    bool newSelection = !m_built || m_bridge.selectionStamp() != m_stamp;
    m_pollTimer += dt;
    bool poll = !this->isEditing() && m_pollTimer >= kPollInterval && m_summary.count <= kPollLimit;
    if (m_dirty || newSelection || poll) {
        m_pollTimer = 0.f;
        // A new selection starts over: nothing typed for the last one carries over.
        if (newSelection) m_refocus.reset();
        auto summary = summarize(m_bridge);
        // The panel shows only the summary, so a new selection that looks the same (painting
        // places and selects one object after another) changes nothing on screen.
        bool remake = !m_built || m_dirty || summary != m_summary || (newSelection && this->isEditing());
        if (remake) this->rebuild(!newSelection, std::move(summary));
        else m_stamp = m_bridge.selectionStamp();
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
    if (m_summary.count == 0) {
        this->addLevelSection();
    }
    else {
        // Always in this order (PLAN.md, Phase 6, step 2).
        this->addObjectSection();
        this->addGroupsSection();
        if (m_summary.base.changeable > 0 || m_summary.detail.changeable > 0) this->addColorsSection();
        this->addLayersSection();
        this->addAdvancedSection();
    }
    m_contentHeight = -m_cursor + 2 * theme::panelPadding;

    // The canvas belongs to the playtest: the panel only shows.
    m_menu->setEnabled(!m_summary.playtesting);

    m_scroll = std::clamp(m_scroll, 0.f, this->maxScroll());
    m_scrollTarget = std::clamp(m_scrollTarget, 0.f, this->maxScroll());
    this->applyScroll();

    if (refocus) {
        for (auto const& [field, widget] : m_fields) {
            if (field == *refocus) widget->focus();
        }
    }
}

void carbon::Panel::addLevelSection() {
    this->addSection("Level");
    this->addTextRow("Name", m_summary.levelName.empty() ? "Unnamed" : m_summary.levelName);
    this->addTextRow("Objects", withThousands(m_summary.levelObjects));
    this->addHint("Select objects to edit them here.");
}

void carbon::Panel::addObjectSection() {
    auto count = m_summary.count;
    this->addSection("Object", count > 1 ? fmt::format("{} selected", withThousands(static_cast<int>(count))) : "");

    if (m_summary.objectID) {
        int id = *m_summary.objectID;
        this->addTextRow(names::displayName(id), fmt::format("ID {}", id), true);
    }
    else {
        this->addTextRow("Different objects", kMixed, true);
    }

    // Vanilla's Edit Object button opens a trigger's settings, a special object's, or for other
    // objects the color popup. Edit Special opens the extra settings a few objects have.
    std::vector<TextButton*> buttons{
        this->makeButton("Open settings", [this] { this->openPopup(EditorPopup::EditObject); }, m_summary.canEditObject),
    };
    if (m_summary.canEditSpecial) {
        buttons.push_back(this->makeButton("Special settings", [this] { this->openPopup(EditorPopup::EditSpecial); }));
    }
    this->addButtonRow(buttons);
}

void carbon::Panel::addGroupsSection() {
    auto const& groups = m_summary.groups;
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

    // A group ID field with Add, then Next free, which adds the lowest unused group.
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
    m_cursor = top - theme::panelButtonHeight;

    // Vanilla's own popup, for what the panel doesn't show (group parents, order and channel).
    this->addButtonRow({this->makeButton("Edit group", [this] { this->openPopup(EditorPopup::EditGroup); })});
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
    this->addFieldRow("Editor layer", Field::EditorLayer, m_summary.editorLayer, EditorBridge::kMinEditorLayer, EditorBridge::kMaxEditorLayer);
    this->addFieldRow("Editor layer 2", Field::EditorLayer2, m_summary.editorLayer2, EditorBridge::kMinEditorLayer, EditorBridge::kMaxEditorLayer);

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
        button->setPosition({i * (width + kZLayerGap), top - theme::panelButtonHeight});
    }
    m_cursor = top - theme::panelButtonHeight - theme::panelRowGap;

    this->addFieldRow("Z order", Field::ZOrder, m_summary.zOrder, EditorBridge::kMinZOrder, EditorBridge::kMaxZOrder);
}

void carbon::Panel::addAdvancedSection() {
    this->addSection("Advanced");
    bool any = false;
    for (std::size_t i = 0; i < kObjectOptionCount; ++i) {
        auto holders = m_summary.options[i];
        if (holders == 0) continue;
        this->addTextRow(optionName(static_cast<ObjectOption>(i)), holders == m_summary.count ? "On" : kMixed);
        any = true;
    }
    if (!any) this->addHint("No options on");

    // The Extra and Extra 2 buttons of vanilla's Edit Group popup.
    this->addButtonRow({
        this->makeButton("Extra", [this] { this->openPopup(EditorPopup::Options); }),
        this->makeButton("Extra 2", [this] { this->openPopup(EditorPopup::Options2); }),
    });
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

    auto widget = this->makeField(field, value, min, max, theme::panelFieldWidth, kMixed, true);
    widget->setPosition({kContentWidth - theme::panelFieldWidth, middle - theme::panelFieldHeight / 2.f});
    m_cursor -= theme::panelRowHeight + theme::panelRowGap / 2.f;
    return widget;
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

bool carbon::Panel::selectionUnchanged() {
    // An edit applies to the selection the panel shows, and never during a playtest.
    if (m_bridge.selectionStamp() == m_stamp && !m_bridge.isPlaytesting()) return true;
    m_dirty = true;
    return false;
}

void carbon::Panel::onFieldConfirmed(Field field, int value) {
    if (!this->selectionUnchanged()) return;
    auto objects = m_bridge.selection();
    switch (field) {
        case Field::AddGroup:
            m_bridge.addGroup(objects, value);
            // Enter in the ID field adds the group and keeps typing there, for the next one.
            m_refocus = Field::AddGroup;
            break;
        case Field::EditorLayer: m_bridge.setEditorLayer(objects, value); break;
        case Field::EditorLayer2: m_bridge.setEditorLayer2(objects, value); break;
        case Field::ZOrder: m_bridge.setZOrder(objects, value); break;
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

void carbon::Panel::setZLayer(int zLayer) {
    if (!this->selectionUnchanged()) return;
    m_bridge.setZLayer(m_bridge.selection(), zLayer);
    m_dirty = true;
}

void carbon::Panel::openPopup(EditorPopup popup) {
    if (!this->selectionUnchanged()) return;
    m_bridge.open(popup);
}

void carbon::Panel::onChipClicked(GroupChip* chip) {
    // Only the cross removes the group.
    if (!m_hasHoverPoint) return;
    if (!chip->crossRect().containsPoint(chip->convertToNodeSpace(m_hoverPoint))) return;
    if (!this->selectionUnchanged()) return;
    m_bridge.removeGroup(m_bridge.selection(), chip->group());
    m_dirty = true;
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

    GroupChip* hovered = nullptr;
    for (auto chip : m_chips) {
        bool over = inside && chip->boundingBox().containsPoint(local);
        bool overCross = over && chip->crossRect().containsPoint(chip->convertToNodeSpace(m_hoverPoint));
        chip->setHover(over, overCross);
        if (over) hovered = chip;
    }
    if (hovered != m_tooltipChip) this->setTooltipChip(hovered);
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
    if (entry->parents > 0) {
        details.push_back(m_summary.count == 1 ? std::string("This object is its parent")
            : fmt::format("{} of them {} its parent", entry->parents, entry->parents == 1 ? "is" : "are"));
    }
    details.push_back("Click the cross to remove it");

    m_tooltip->setText(fmt::format("Group {}", group), details);
    m_tooltip->showAt(screenRect(m_tooltipChip));
}
