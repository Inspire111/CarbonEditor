#include "ui/select/SelectWindow.hpp"

#include "core/CarbonEditor.hpp"
#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "data/SavedQueries.hpp"
#include "query/Query.hpp"
#include "ui/Icons.hpp"
#include "ui/select/CodeEditor.hpp"
#include "ui/select/SuggestionList.hpp"
#include "ui/widgets/CoverableInput.hpp"
#include "ui/widgets/IconButton.hpp"
#include "ui/widgets/NumberField.hpp"
#include "ui/widgets/TextButton.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace geode::prelude;
using carbon::query::Filter;

namespace {
    // Where the window was last left, as its left edge and its top's distance below the screen's
    // top, so it stays put when the window's aspect ratio changes.
    constexpr char const* kLeftKey = "select-window-left";
    constexpr char const* kTopKey = "select-window-top";
    constexpr char const* kAddKey = "select-add";
    constexpr char const* kCameraKey = "select-camera";

    // The Code tab checks its query this long after the last change, so errors don't flash while
    // the player is still typing.
    constexpr float kCheckDelay = 0.35f;
    constexpr std::size_t kMaxNameLength = 32;
    constexpr float kNameLabelWidth = 18.f;  // "Name", before the name field

    // The Basic tab's two columns, top to bottom. The right one has a heading above Base's and
    // Detail's rows, and Blending last.
    constexpr Filter kLeftColumn[] = {
        Filter::Group, Filter::X, Filter::Y, Filter::Rotation, Filter::ScaleX, Filter::ScaleY,
        Filter::EditorLayer, Filter::EnterChannel, Filter::Material,
    };
    constexpr int kRows = 9;

    float columnWidth() {
        return carbon::theme::selectLabelWidth + 2 * carbon::theme::selectFieldWidth + carbon::theme::selectRangeGap;
    }

    float windowHeight() {
        using namespace carbon::theme;
        return selectTitleHeight + selectPadding
            + kRows * panelRowHeight + (kRows - 1) * panelRowGap
            + selectSectionGap + panelButtonHeight             // Z layer
            + panelRowGap + panelButtonHeight                  // Camera
            + selectSectionGap + selectStatusHeight
            + panelRowGap + panelButtonHeight + selectPadding;
    }

    std::string withSeparators(std::size_t count) {
        auto digits = std::to_string(count);
        std::string out;
        for (std::size_t i = 0; i < digits.size(); ++i) {
            if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
            out += digits[i];
        }
        return out;
    }

    std::string objects(std::size_t count) {
        return fmt::format("{} object{}", withSeparators(count), count == 1 ? "" : "s");
    }

    std::string trimmed(std::string const& text) {
        auto first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return {};
        auto last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1);
    }

    ccColor4B toColor4B(ccColor3B color, float opacity = 1.f) {
        return {color.r, color.g, color.b, static_cast<GLubyte>(opacity * 255.f + 0.5f)};
    }
}

namespace carbon {
    // The window's menu takes presses only on the window, and not where something covers it.
    class SelectWindowMenu : public CCMenu {
    public:
        static SelectWindowMenu* create(SelectWindow* window) {
            auto ret = new SelectWindowMenu();
            ret->m_window = window;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            auto point = touch->getLocation();
            if (!m_window->contains(point) || m_window->isCovered(point)) return false;
            return CCMenu::ccTouchBegan(touch, event);
        }

    private:
        SelectWindow* m_window = nullptr;  // owns this menu
    };
}

carbon::SelectWindow::SelectWindow(EditorBridge& bridge, CarbonEditor& editor) : m_bridge(bridge), m_editor(editor) {}

carbon::SelectWindow* carbon::SelectWindow::create(EditorBridge& bridge, CarbonEditor& editor) {
    auto ret = new SelectWindow(bridge, editor);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::SelectWindow::init() {
    if (!CCNode::init()) return false;

    this->setAnchorPoint({0.f, 0.f});
    m_size = CCSize{theme::selectWindowWidth, windowHeight()};
    this->setContentSize(m_size);
    m_add = Mod::get()->getSavedValue<bool>(kAddKey, false);
    m_camera = static_cast<Camera>(std::clamp(Mod::get()->getSavedValue<int>(kCameraKey, 0), 0, 2));

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    m_menu = SelectWindowMenu::create(this);
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    m_menu->setContentSize(m_size);
    this->addChild(m_menu, 1);

    this->build();
    this->updateButtons();
    this->setVisible(false);
    return true;
}

geode::Label* carbon::SelectWindow::addLabel(CCNode* parent, std::string const& text, CCPoint position, float size, ccColor3B color, bool semibold) {
    auto label = Label::create(text, semibold ? theme::fontSemibold : theme::fontRegular);
    label->setScale(size / theme::fontEm);
    label->setColor(color);
    label->setAnchorPoint({0.f, 0.5f});
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

carbon::TextButton* carbon::SelectWindow::addButton(std::string const& text, std::function<void()> onClick, CCPoint position, float width) {
    auto button = TextButton::create(text, std::move(onClick), width);
    button->setPosition(position);
    m_menu->addChild(button);
    m_buttons.push_back(button);
    return button;
}

void carbon::SelectWindow::addFilterRow(Filter filter, float x, float middle) {
    auto const& spec = query::spec(filter);
    this->addLabel(m_basic, spec.label, {x, middle}, theme::bodyText, theme::textPrimary);

    float fieldX = x + theme::selectLabelWidth;
    for (bool to : {false, true}) {
        Field field{filter, to};
        NumberField::Options options;
        options.width = theme::selectFieldWidth;
        options.min = spec.min;
        options.max = spec.max;
        options.placeholder = to ? "to" : "from";
        options.decimals = spec.decimals;
        options.trimZeros = true;
        // Empty means any.
        options.onClear = [this, field] { this->setValue(field, std::nullopt); };
        auto widget = NumberField::create(std::move(options), [this, field](int value) { this->setValue(field, value); });
        widget->setPosition({fieldX, middle - theme::panelFieldHeight / 2.f});
        m_basic->addChild(widget);
        m_fields.push_back({field, widget});
        fieldX += theme::selectFieldWidth + theme::selectRangeGap;
    }
    // The dash between From and To.
    auto dash = Label::create("\xE2\x80\x93", theme::fontRegular);
    dash->setScale(theme::bodyText / theme::fontEm);
    dash->setColor(theme::textDisabled);
    dash->setPosition({x + theme::selectLabelWidth + theme::selectFieldWidth + theme::selectRangeGap / 2.f, middle});
    m_basic->addChild(dash);
}

void carbon::SelectWindow::build() {
    using namespace theme;
    float width = m_size.width;
    float height = m_size.height;

    // The frame: a border, the body, and the title bar with a divider under it.
    m_background->clear();
    drawRoundedRect(m_background, {0.f, 0.f, width, height}, cornerRadius, toColor4F(border));
    CCRect inner{dividerWidth, dividerWidth, width - 2 * dividerWidth, height - 2 * dividerWidth};
    drawRoundedRect(m_background, inner, cornerRadius, toColor4F(bgPanel));
    float titleBottom = height - selectTitleHeight;
    drawRoundedRect(m_background, {inner.getMinX(), titleBottom, inner.size.width, inner.getMaxY() - titleBottom}, cornerRadius, toColor4F(bgSection));
    drawRoundedRect(m_background, {inner.getMinX(), titleBottom, inner.size.width, selectTitleHeight / 2.f}, 0.f, toColor4F(bgSection));
    drawRoundedRect(m_background, {inner.getMinX(), titleBottom - dividerWidth, inner.size.width, dividerWidth}, 0.f, toColor4F(border));

    // Title bar: the name, the tabs, and the cross.
    float titleMiddle = height - selectTitleHeight / 2.f;
    auto title = this->addLabel(this, "Select", {selectPadding, titleMiddle}, sectionTitle, textPrimary, true);
    float tabX = selectPadding + title->getScaledContentSize().width + selectColumnGap;
    float tabY = titleMiddle - panelButtonHeight / 2.f;
    m_basicTab = this->addButton("Basic", [this] { this->showTab(Tab::Basic); }, {tabX, tabY});
    tabX += m_basicTab->getContentSize().width + selectTabGap;
    m_codeTab = this->addButton("Code", [this] { this->showTab(Tab::Code); }, {tabX, tabY});
    m_closeButton = IconButton::create(Icon::Close, selectCloseSize, [this] { this->close(); });
    m_closeButton->setIconSize(selectCloseIconSize);
    m_closeButton->setPosition({width - selectPadding - selectCloseSize / 2.f, titleMiddle});
    m_menu->addChild(m_closeButton);

    // The Basic tab: the filters, in two columns.
    m_basic = CCNode::create();
    this->addChild(m_basic);
    float rowsTop = titleBottom - selectPadding;
    auto rowMiddle = [&](int row) {
        return rowsTop - row * (panelRowHeight + panelRowGap) - panelRowHeight / 2.f;
    };
    float left = selectPadding;
    float right = selectPadding + columnWidth() + selectColumnGap;
    for (int row = 0; row < kRows; ++row) this->addFilterRow(kLeftColumn[row], left, rowMiddle(row));

    this->addLabel(m_basic, "Base", {right, rowMiddle(0)}, smallText, textSecondary, true);
    this->addFilterRow(Filter::BaseHue, right, rowMiddle(1));
    this->addFilterRow(Filter::BaseSaturation, right, rowMiddle(2));
    this->addFilterRow(Filter::BaseBrightness, right, rowMiddle(3));
    this->addLabel(m_basic, "Detail", {right, rowMiddle(4)}, smallText, textSecondary, true);
    this->addFilterRow(Filter::DetailHue, right, rowMiddle(5));
    this->addFilterRow(Filter::DetailSaturation, right, rowMiddle(6));
    this->addFilterRow(Filter::DetailBrightness, right, rowMiddle(7));

    // Blending: Any, Yes or No, across the two fields' width.
    float blendingMiddle = rowMiddle(8);
    this->addLabel(m_basic, "Blending", {right, blendingMiddle}, bodyText, textPrimary);
    float choicesWidth = 2 * selectFieldWidth + selectRangeGap;
    float choiceWidth = (choicesWidth - 2 * panelButtonGap) / 3.f;
    float choiceX = right + selectLabelWidth;
    std::optional<bool> const choices[] = {std::nullopt, true, false};
    char const* const choiceNames[] = {"Any", "Yes", "No"};
    for (std::size_t i = 0; i < 3; ++i) {
        auto choice = choices[i];
        auto button = this->addButton(choiceNames[i], [this, choice] {
            m_filters.blending = choice;
            this->updateButtons();
        }, {choiceX, blendingMiddle - panelButtonHeight / 2.f}, choiceWidth);
        m_blendingButtons.push_back(button);
        m_basicButtons.push_back(button);
        choiceX += choiceWidth + panelButtonGap;
    }

    // Z layer: any of B5 to T4, picked like tick boxes.
    float zTop = rowMiddle(kRows - 1) - panelRowHeight / 2.f - selectSectionGap;
    float zMiddle = zTop - panelButtonHeight / 2.f;
    this->addLabel(m_basic, "Z layer", {left, zMiddle}, bodyText, textPrimary);
    float zX = left + selectLabelWidth;
    for (auto const& choice : query::kZLayerChoices) {
        int value = choice.value;
        auto button = this->addButton(choice.label, [this, value] {
            auto& layers = m_filters.zLayers;
            auto it = std::find(layers.begin(), layers.end(), value);
            if (it == layers.end()) layers.push_back(value);
            else layers.erase(it);
            this->updateButtons();
        }, {zX, zMiddle - panelButtonHeight / 2.f}, selectZLayerButtonWidth);
        m_zLayerButtons.push_back(button);
        m_basicButtons.push_back(button);
        zX += selectZLayerButtonWidth + panelButtonGap;
    }

    // The Code tab: the editor where the Basic tab's filters are, and the list of suggestions over it.
    float codeBottom = zMiddle - panelButtonHeight / 2.f;
    m_code = CodeEditor::create({width - 2 * selectPadding, rowsTop - codeBottom});
    m_code->setPosition({selectPadding, codeBottom});
    m_code->setCoveredBy([this](CCPoint point) { return this->isCovered(point); });
    m_code->setPassThrough([this](CCPoint point) { return m_suggestions && m_suggestions->contains(point); });
    m_code->setOnChange([this] { this->onCodeChanged(); });
    m_code->setVisible(false);
    this->addChild(m_code);
    m_suggestions = SuggestionList::create([this](std::size_t index) { this->acceptSuggestion(index); });
    m_suggestions->setCoveredBy([this](CCPoint point) { return this->isCovered(point); });
    this->addChild(m_suggestions, 3);

    // Camera, for both tabs: after a run that finds something, nothing, move to it, or move and
    // zoom to fit it.
    float cameraMiddle = zMiddle - panelButtonHeight - panelRowGap;
    this->addLabel(this, "Camera", {left, cameraMiddle}, bodyText, textPrimary);
    float cameraX = left + selectLabelWidth;
    Camera const cameras[] = {Camera::Off, Camera::Move, Camera::Zoom};
    char const* const cameraNames[] = {"Off", "Move", "Zoom"};
    for (std::size_t i = 0; i < 3; ++i) {
        auto camera = cameras[i];
        auto button = this->addButton(cameraNames[i], [this, camera] {
            m_camera = camera;
            Mod::get()->setSavedValue(kCameraKey, static_cast<int>(camera));
            this->updateButtons();
        }, {cameraX, cameraMiddle - panelButtonHeight / 2.f}, selectCameraButtonWidth);
        m_cameraButtons.push_back(button);
        cameraX += selectCameraButtonWidth + panelButtonGap;
    }

    // The status line, which becomes a name field while a query is being saved.
    float statusMiddle = selectPadding + panelButtonHeight + panelRowGap + selectStatusHeight / 2.f;
    m_status = this->addLabel(this, "", {left, statusMiddle}, smallText, textSecondary);
    m_nameLabel = this->addLabel(this, "Name", {left, statusMiddle}, bodyText, textPrimary);
    m_nameLabel->setVisible(false);
    float textScale = bodyText / fontEm;
    m_nameInput = CoverableInput::create(
        {width - 2 * selectPadding - kNameLabelWidth, selectStatusHeight}, "Name the query, then press Enter", fontRegular
    );
    m_nameInput->hideBG();
    m_nameInput->setAnchorPoint({0.f, 0.f});
    m_nameInput->setPosition({left + kNameLabelWidth, statusMiddle - selectStatusHeight / 2.f});
    m_nameInput->setAlignment(Label::Alignment::Left);
    m_nameInput->setPadding({0.f, 0.f});
    m_nameInput->setFontScale(textScale);
    m_nameInput->setPlaceholderScale(textScale);
    m_nameInput->setTextColor(toColor4B(textPrimary));
    m_nameInput->setPlaceholderColor(toColor4B(textSecondary));
    m_nameInput->setCaretColor(toColor4B(accent));
    m_nameInput->setSelectionColor(toColor4B(accent, 2 * accentSoftOpacity));
    m_nameInput->setCommonFilter(CommonFilter::Any);
    m_nameInput->setMaxCharCount(kMaxNameLength);
    m_nameInput->setCoveredBy([this](CCPoint point) { return this->isCovered(point); });
    m_nameInput->setVisible(false);
    this->addChild(m_nameInput);

    // Replace or Add on the left; Save, Clear and Execute on the right.
    m_replaceButton = this->addButton("Replace", [this] {
        m_add = false;
        Mod::get()->setSavedValue(kAddKey, false);
        this->updateButtons();
    }, {left, selectPadding});
    m_addButton = this->addButton("Add", [this] {
        m_add = true;
        Mod::get()->setSavedValue(kAddKey, true);
        this->updateButtons();
    }, {left + m_replaceButton->getContentSize().width + panelButtonGap, selectPadding});

    m_executeButton = this->addButton("Execute", [this] { this->execute(); }, {0.f, selectPadding});
    m_executeButton->setPosition({width - selectPadding - m_executeButton->getContentSize().width, selectPadding});
    m_clearButton = this->addButton("Clear", [this] { this->clear(); }, {0.f, selectPadding});
    m_clearButton->setPosition({m_executeButton->getPositionX() - panelButtonGap - m_clearButton->getContentSize().width, selectPadding});
    m_saveButton = this->addButton("Save", [this] {
        if (m_naming) this->finishSave();
        else this->beginSave();
    }, {0.f, selectPadding});
    m_saveButton->setPosition({m_clearButton->getPositionX() - panelButtonGap - m_saveButton->getContentSize().width, selectPadding});

    this->showTab(Tab::Basic);
}

void carbon::SelectWindow::layout(CCSize screen) {
    m_screen = screen;
    // Where it was left, or centered under the top bar the first time.
    auto saved = Mod::get();
    float left = saved->getSavedValue<float>(kLeftKey, (screen.width - m_size.width) / 2.f);
    float topGap = saved->getSavedValue<float>(kTopKey, theme::topBarHeight + theme::selectTopGap);
    this->placeAt({left, screen.height - topGap});
}

void carbon::SelectWindow::placeAt(CCPoint topLeft) {
    float minX = theme::railWidth;
    float maxX = std::max(minX, m_screen.width - m_size.width);
    float maxTop = m_screen.height - theme::topBarHeight;
    float minTop = std::min(maxTop, m_size.height);
    float x = std::clamp(topLeft.x, minX, maxX);
    float top = std::clamp(topLeft.y, minTop, maxTop);
    this->setPosition({x, top - m_size.height});
}

void carbon::SelectWindow::savePosition() {
    auto position = this->getPosition();
    Mod::get()->setSavedValue(kLeftKey, position.x);
    Mod::get()->setSavedValue(kTopKey, m_screen.height - (position.y + m_size.height));
}

void carbon::SelectWindow::open() {
    if (m_open) return;
    m_open = true;
    this->updateShown();
}

void carbon::SelectWindow::close() {
    if (!m_open) return;
    // What was being typed in a field is kept, as clicking elsewhere would keep it.
    for (auto const& field : m_fields) {
        if (field.widget->isEditing()) field.widget->confirm();
    }
    m_drag.reset();
    m_open = false;
    this->updateShown();
}

void carbon::SelectWindow::toggle() {
    if (m_open) this->close();
    else this->open();
}

void carbon::SelectWindow::setUIHidden(bool hidden) {
    if (m_uiHidden == hidden) return;
    m_uiHidden = hidden;
    this->refresh(0.f);
}

void carbon::SelectWindow::updateShown() {
    bool shown = m_open && !m_away;
    if (shown == this->isVisible()) return;
    if (!shown) {
        for (auto const& field : m_fields) {
            if (field.widget->isEditing()) field.widget->cancel();
        }
        this->cancelSave();
        m_code->unfocus();
        m_suggestions->hide();
        m_drag.reset();
        this->clearHover();
    }
    this->setVisible(shown);
    m_menu->setEnabled(shown);
    if (shown && m_tab == Tab::Code) m_code->focus();
}

void carbon::SelectWindow::refresh(float dt) {
    // During a playtest the canvas is the playtest's, so the window steps aside like the drawer.
    bool away = m_uiHidden || m_bridge.isPlaytesting();
    if (away != m_away) {
        m_away = away;
        this->updateShown();
    }
    if (!this->isVisible()) return;
    this->updateButtons();
    if (m_tab != Tab::Code) return;

    m_code->refresh();
    if (m_checkIn >= 0.f) {
        m_checkIn -= dt;
        if (m_checkIn < 0.f) this->checkCode();
    }
    // The suggestions follow the caret and the text.
    if (!m_code->isFocused()) m_suggestions->hide();
    else if (m_code->text() != m_suggestedText || m_code->caret() != m_suggestedCaret) this->updateSuggestions(false);
}

void carbon::SelectWindow::showTab(Tab tab) {
    bool changed = m_tab != tab;
    m_tab = tab;
    if (changed) {
        this->cancelSave();
        for (auto const& field : m_fields) {
            if (field.widget->isEditing()) field.widget->confirm();
        }
    }
    if (tab == Tab::Code) {
        // The Basic tab's query, the first time the Code tab opens with nothing in it.
        if (changed && m_code->text().empty() && !m_filters.isEmpty()) m_code->setText(query::toCode(m_filters));
    }
    else {
        m_code->unfocus();
        m_suggestions->hide();
    }
    m_basic->setVisible(tab == Tab::Basic);
    for (auto button : m_basicButtons) button->setVisible(tab == Tab::Basic);
    m_code->setVisible(tab == Tab::Code);
    m_basicTab->setActive(tab == Tab::Basic);
    m_codeTab->setActive(tab == Tab::Code);
    if (tab == Tab::Code && this->isVisible()) m_code->focus();
    this->updateButtons();
}

void carbon::SelectWindow::updateButtons() {
    for (std::size_t i = 0; i < m_blendingButtons.size(); ++i) {
        std::optional<bool> choice = i == 0 ? std::nullopt : std::optional<bool>(i == 1);
        m_blendingButtons[i]->setActive(m_filters.blending == choice);
    }
    for (std::size_t i = 0; i < m_zLayerButtons.size(); ++i) {
        auto const& layers = m_filters.zLayers;
        bool picked = std::find(layers.begin(), layers.end(), query::kZLayerChoices[i].value) != layers.end();
        m_zLayerButtons[i]->setActive(picked);
    }
    for (std::size_t i = 0; i < m_cameraButtons.size(); ++i) {
        m_cameraButtons[i]->setActive(static_cast<int>(m_camera) == static_cast<int>(i));
    }
    m_replaceButton->setActive(!m_add);
    m_addButton->setActive(m_add);
    bool empty = m_tab == Tab::Basic ? m_filters.isEmpty() : trimmed(m_code->text()).empty();
    m_clearButton->setEnabled(!empty);
    // The Basic tab's query with no filters is SELECT *, which can be saved like any other.
    m_saveButton->setEnabled(m_tab == Tab::Basic || !empty);
    m_saveButton->setActive(m_naming);
    m_executeButton->setEnabled(!m_bridge.isPlaytesting() && (m_tab == Tab::Basic || !empty));
}

bool carbon::SelectWindow::contains(CCPoint screenPoint) {
    return this->isVisible() && this->boundingBox().containsPoint(screenPoint);
}

void carbon::SelectWindow::hover(CCPoint screenPoint) {
    bool inside = this->contains(screenPoint);
    auto local = this->convertToNodeSpace(screenPoint);
    for (auto button : m_buttons) {
        button->setHovered(inside && button->isVisible() && button->boundingBox().containsPoint(local));
    }
    bool basic = m_tab == Tab::Basic;
    for (auto const& field : m_fields) {
        field.widget->setHovered(inside && basic && field.widget->boundingBox().containsPoint(local));
    }
    if (inside) m_suggestions->hover(screenPoint);
}

void carbon::SelectWindow::clearHover() {
    for (auto button : m_buttons) button->setHovered(false);
    for (auto const& field : m_fields) field.widget->setHovered(false);
}

std::optional<carbon::SelectWindow::Field> carbon::SelectWindow::fieldAt(CCPoint screenPoint) {
    if (m_tab != Tab::Basic || !this->contains(screenPoint)) return std::nullopt;
    auto local = this->convertToNodeSpace(screenPoint);
    for (auto const& field : m_fields) {
        if (field.widget->boundingBox().containsPoint(local)) return field.field;
    }
    return std::nullopt;
}

carbon::NumberField* carbon::SelectWindow::fieldWidget(Field field) const {
    for (auto const& entry : m_fields) {
        if (entry.field == field) return entry.widget;
    }
    return nullptr;
}

std::optional<int>& carbon::SelectWindow::value(Field field) {
    auto& range = m_filters[field.filter];
    return field.to ? range.to : range.from;
}

void carbon::SelectWindow::setValue(Field field, std::optional<int> value) {
    this->value(field) = value;
    if (auto widget = this->fieldWidget(field)) widget->setValue(value);
    this->updateButtons();
}

void carbon::SelectWindow::editField(Field field) {
    if (auto widget = this->fieldWidget(field)) widget->startEditing();
}

bool carbon::SelectWindow::beginDrag(Field field) {
    auto widget = this->fieldWidget(field);
    if (!widget || m_bridge.isPlaytesting()) return false;
    auto const& spec = query::spec(field.filter);
    m_drag = field;
    m_dragStart = std::clamp(this->value(field).value_or(spec.origin), spec.min, spec.max);
    return true;
}

void carbon::SelectWindow::dragTo(float distance, bool fast) {
    if (!m_drag) return;
    auto const& spec = query::spec(m_drag->filter);
    // As in the panel: one step per few points, ten with Shift.
    auto steps = static_cast<long long>(distance / theme::scrubPointsPerStep);
    long long value = m_dragStart + steps * spec.step * (fast ? 10 : 1);
    this->setValue(*m_drag, static_cast<int>(std::clamp<long long>(value, spec.min, spec.max)));
}

void carbon::SelectWindow::endDrag() {
    m_drag.reset();
}

bool carbon::SelectWindow::titleContains(CCPoint screenPoint) {
    if (!this->contains(screenPoint)) return false;
    auto local = this->convertToNodeSpace(screenPoint);
    if (local.y < m_size.height - theme::selectTitleHeight) return false;
    // Its buttons take their own presses.
    auto overButton = [&](CCNode* button) { return button->boundingBox().containsPoint(local); };
    return !overButton(m_basicTab) && !overButton(m_codeTab) && !overButton(m_closeButton);
}

void carbon::SelectWindow::beginMove(CCPoint screenPoint) {
    m_moveOffset = this->getPosition() - screenPoint;
}

void carbon::SelectWindow::moveTo(CCPoint screenPoint) {
    auto position = screenPoint + m_moveOffset;
    this->placeAt({position.x, position.y + m_size.height});
    this->savePosition();
    // The suggestion list moves with the window; its place follows the caret on the next check.
    m_suggestedCaret = static_cast<std::size_t>(-1);
}

bool carbon::SelectWindow::isEditing() const {
    if (m_naming && m_nameInput->isFocused()) return true;
    return std::any_of(m_fields.begin(), m_fields.end(), [](FieldWidget const& field) {
        return field.widget->isEditing();
    });
}

void carbon::SelectWindow::confirmEdit() {
    if (m_naming && m_nameInput->isFocused()) return this->finishSave();
    for (auto const& field : m_fields) {
        if (field.widget->isEditing()) field.widget->confirm();
    }
}

void carbon::SelectWindow::cancelEdit() {
    if (m_naming && m_nameInput->isFocused()) return this->cancelSave();
    for (auto const& field : m_fields) {
        if (field.widget->isEditing()) field.widget->cancel();
    }
}

void carbon::SelectWindow::stepEdit(int delta) {
    for (auto const& field : m_fields) {
        if (field.widget->isEditing()) field.widget->step(delta * query::spec(field.field.filter).step);
    }
}

bool carbon::SelectWindow::isCodeFocused() const {
    return m_tab == Tab::Code && m_code->isFocused();
}

bool carbon::SelectWindow::codeContains(CCPoint screenPoint) {
    return m_tab == Tab::Code && this->isVisible() && m_code->contains(screenPoint);
}

bool carbon::SelectWindow::codeKey(enumKeyCodes key, bool ctrl) {
    if (!this->isCodeFocused() || !this->isVisible()) return false;
    bool listed = m_suggestions->isOpen();
    switch (key) {
        case KEY_Tab:
            if (listed) this->acceptSuggestion(m_suggestions->highlighted());
            else m_code->insert("\t");
            return true;
        case KEY_Enter:
            if (ctrl) {
                this->execute();
                return true;
            }
            if (!listed) return false;
            this->acceptSuggestion(m_suggestions->highlighted());
            return true;
        case KEY_Up:
            if (!listed) return false;
            m_suggestions->move(-1);
            return true;
        case KEY_Down:
            if (!listed) return false;
            m_suggestions->move(1);
            return true;
        case KEY_Space:
            if (!ctrl) return false;
            this->updateSuggestions(true);
            return true;
        default:
            return false;
    }
}

bool carbon::SelectWindow::escapeCode() {
    if (!this->isVisible()) return false;
    if (m_naming) {
        this->cancelSave();
        return true;
    }
    if (m_tab != Tab::Code) return false;
    if (m_suggestions->isOpen()) {
        m_suggestions->hide();
        m_quietUntilChanged = m_code->text();
        return true;
    }
    if (m_code->isFocused()) {
        m_code->unfocus();
        return true;
    }
    return false;
}

void carbon::SelectWindow::scrollWheel(CCPoint screenPoint, float notches) {
    if (this->codeContains(screenPoint)) m_code->scroll(notches);
}

void carbon::SelectWindow::clear() {
    this->cancelSave();
    if (m_tab == Tab::Basic) {
        for (auto const& field : m_fields) {
            if (field.widget->isEditing()) field.widget->cancel();
        }
        m_filters = {};
        for (auto const& field : m_fields) field.widget->setValue(std::nullopt);
    }
    else {
        m_editing.reset();
        m_suggestions->hide();
        m_code->setText("");
        m_code->focus();
    }
    this->setStatus("");
    this->updateButtons();
}

std::string carbon::SelectWindow::currentCode() const {
    return m_tab == Tab::Basic ? query::toCode(m_filters) : m_code->text();
}

void carbon::SelectWindow::setStatus(std::string const& text, bool error) {
    m_statusText = text;
    m_statusError = error;
    m_status->setString(text.c_str());
    m_status->setColor(error ? theme::danger : theme::textSecondary);
    float scale = theme::smallText / theme::fontEm;
    m_status->setLimitLabelWidth(m_size.width - 2 * theme::selectPadding, scale, scale * 0.6f);
}

std::string carbon::SelectWindow::describe(std::string const& code, query::Error const& error) const {
    if (trimmed(code).empty()) return error.message;
    auto at = query::positionOf(code, error.span.start);
    return fmt::format("Line {}, column {}: {}", at.line, at.column, error.message);
}

void carbon::SelectWindow::frame(std::vector<GameObject*> const& objects) {
    if (m_camera == Camera::Off || !m_framingArea) return;
    auto bounds = m_bridge.boundsOf(objects);
    if (!bounds) return;
    // What the query found, the window kept out of the way.
    auto area = m_framingArea(bounds->size);
    float zoom = m_bridge.zoom();
    if (m_camera == Camera::Zoom) {
        // All of it in view, zooming out as far as that takes, and in no closer than 100% (or the
        // zoom already in use, when that is closer).
        float fit = std::min(
            area.size.width / std::max(bounds->size.width, 1.f),
            area.size.height / std::max(bounds->size.height, 1.f)
        );
        zoom = std::min(fit, std::max(zoom, 1.f));
    }
    m_bridge.glideCamera({bounds->getMidX(), bounds->getMidY()}, zoom, {area.getMidX(), area.getMidY()}, theme::cameraGlideDuration);
}

carbon::SelectWindow::RunResult carbon::SelectWindow::run(std::string const& code, bool add) {
    RunResult result;
    auto start = std::chrono::steady_clock::now();
    auto compiled = query::compile(code, m_editor.queryCatalog());
    if (!compiled.query) {
        result.failed = true;
        result.error = compiled.error.value_or(query::Error{"This query can't run.", {}});
        result.status = this->describe(code, *result.error);
        return result;
    }
    auto found = m_bridge.runQuery(*compiled.query);
    auto fresh = static_cast<std::size_t>(std::count_if(found.matches.begin(), found.matches.end(), [this](GameObject* object) {
        return !m_bridge.isSelected(object);
    }));
    // Nothing matching leaves the selection, and the camera, as they were.
    if (!found.matches.empty()) {
        m_bridge.selectMany(found.matches, add);
        this->frame(found.matches);
    }
    double milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    if (found.matches.empty()) result.status = "Nothing matches.";
    else if (!add) result.status = fmt::format("Selected {}.", objects(found.matches.size()));
    else if (fresh > 0) result.status = fmt::format("Added {}.", objects(fresh));
    else result.status = found.matches.size() == 1 ? "The match was already selected." : fmt::format("All {} matches were already selected.", withSeparators(found.matches.size()));
    if (found.elsewhere > 0) result.status += fmt::format(" {} more on hidden or locked layers.", withSeparators(found.elsewhere));

    std::string oneLine = code;
    std::replace(oneLine.begin(), oneLine.end(), '\n', ' ');
    log::info(
        "Select: {} matches ({} more on hidden or locked layers), {} in {:.1f} ms: {}",
        found.matches.size(), found.elsewhere, add ? "added" : "replaced the selection", milliseconds, oneLine
    );
    return result;
}

void carbon::SelectWindow::execute() {
    if (m_bridge.isPlaytesting()) return;
    // A value still being typed counts.
    for (auto const& field : m_fields) {
        if (field.widget->isEditing()) field.widget->confirm();
    }
    auto code = this->currentCode();
    auto result = this->run(code, m_add);
    if (result.error && m_tab == Tab::Code) {
        m_checkIn = -1.f;
        m_codeError = result.error;
        m_code->setError(result.error->span);
    }
    if (result.error && m_tab == Tab::Basic) {
        log::warn("Select: the Basic tab's query doesn't compile ({}): {}", result.error->message, code);
    }
    this->setStatus(result.status, result.failed);
}

std::string carbon::SelectWindow::runSaved(std::size_t index, bool add, bool* failed) {
    auto const& queries = savedQueries::all();
    if (index >= queries.size()) return {};
    auto name = queries[index].name;
    auto code = queries[index].code;
    if (failed) *failed = false;
    if (m_bridge.isPlaytesting()) return {};
    auto result = this->run(code, add);
    if (result.failed) {
        log::warn("Select: the saved query '{}' doesn't run: {}", name, result.status);
        if (failed) *failed = true;
    }
    auto status = fmt::format("{}: {}", name, result.status);
    this->setStatus(status, result.failed);
    return status;
}

void carbon::SelectWindow::editSaved(std::size_t index) {
    auto const& queries = savedQueries::all();
    if (index >= queries.size()) return;
    auto name = queries[index].name;
    auto code = queries[index].code;
    this->cancelSave();
    this->open();
    this->showTab(Tab::Code);
    m_code->setText(code);
    m_editing = name;
    this->setStatus(fmt::format("Editing '{}'. Save keeps its name.", name));
    if (this->isVisible()) m_code->focus();
}

void carbon::SelectWindow::onCodeChanged() {
    // What the status line and the underline said was about the text before.
    m_codeError.reset();
    m_code->setError(std::nullopt);
    m_checkIn = kCheckDelay;
    if (m_editing) this->setStatus(fmt::format("Editing '{}'. Save keeps its name.", *m_editing));
    else this->setStatus("");
    this->updateButtons();
}

void carbon::SelectWindow::checkCode() {
    m_checkIn = -1.f;
    auto const& code = m_code->text();
    if (trimmed(code).empty()) {
        m_code->setError(std::nullopt);
        return;
    }
    auto compiled = query::compile(code, m_editor.queryCatalog());
    if (compiled.error) {
        m_codeError = compiled.error;
        m_code->setError(compiled.error->span);
        this->setStatus(this->describe(code, *compiled.error), true);
        return;
    }
    m_codeError.reset();
    m_code->setError(std::nullopt);
    if (m_statusError) this->setStatus(m_editing ? fmt::format("Editing '{}'. Save keeps its name.", *m_editing) : std::string());
}

void carbon::SelectWindow::updateSuggestions(bool explicitly) {
    auto const& text = m_code->text();
    auto caret = m_code->caret();
    m_suggestedText = text;
    m_suggestedCaret = caret;
    // Right after a suggestion was taken (or Esc), the list waits for the next change.
    if (!explicitly && text == m_quietUntilChanged) {
        m_suggestions->hide();
        return;
    }
    m_quietUntilChanged.clear();
    auto found = query::suggest(text, caret, m_editor.queryCatalog(), explicitly);
    if (found.items.empty()) {
        m_suggestions->hide();
        return;
    }
    m_suggestionStart = found.start;

    // Under the start of the word being typed, or above its line where the window ends.
    auto size = m_suggestions->sizeFor(found.items);
    auto anchor = this->convertToNodeSpace(m_code->screenPosition(found.start));
    float maxX = std::max(theme::selectPadding, m_size.width - theme::selectPadding - size.width);
    float x = std::clamp(anchor.x, theme::selectPadding, maxX);
    float top = anchor.y - theme::suggestionGap;
    if (top - size.height < theme::selectPadding) top = anchor.y + m_code->lineHeight() + theme::suggestionGap + size.height;
    m_suggestions->show(found.items, {x, top});
}

void carbon::SelectWindow::acceptSuggestion(std::size_t index) {
    auto const& items = m_suggestions->items();
    if (index >= items.size()) return;
    auto text = items[index].text;
    auto start = m_suggestionStart;
    auto caret = m_code->caret();
    m_suggestions->hide();
    m_code->focus();
    m_code->replace(std::min(start, caret), caret, text);
    m_quietUntilChanged = m_code->text();
}

void carbon::SelectWindow::beginSave() {
    // A query that doesn't run isn't kept.
    auto code = this->currentCode();
    auto compiled = query::compile(code, m_editor.queryCatalog());
    if (compiled.error) {
        if (m_tab == Tab::Code) m_code->setError(compiled.error->span);
        this->setStatus(this->describe(code, *compiled.error), true);
        return;
    }
    m_naming = true;
    m_suggestions->hide();
    m_status->setVisible(false);
    m_nameLabel->setVisible(true);
    m_nameInput->setVisible(true);
    auto name = m_tab == Tab::Code ? m_editing.value_or("") : std::string();
    m_nameInput->setString(name, false);
    m_nameInput->focus();
    m_nameInput->setCursorPos(static_cast<int>(name.size()));
    this->updateButtons();
}

void carbon::SelectWindow::finishSave() {
    if (!m_naming) return;
    auto name = trimmed(m_nameInput->getString());
    if (name.empty()) {
        m_nameInput->focus();
        return;
    }
    // The tab's query as it is now: the player may have changed it while naming it.
    auto code = this->currentCode();
    auto compiled = query::compile(code, m_editor.queryCatalog());
    this->cancelSave();
    if (compiled.error) {
        if (m_tab == Tab::Code) m_code->setError(compiled.error->span);
        this->setStatus(this->describe(code, *compiled.error), true);
        return;
    }
    bool replaced = savedQueries::save(name, code);
    if (m_tab == Tab::Code) m_editing = name;
    this->setStatus(replaced ? fmt::format("Replaced '{}'.", name) : fmt::format("Saved '{}' on the top bar.", name));
    log::info("Select: {} the query '{}': {}", replaced ? "replaced" : "saved", name, code);
}

void carbon::SelectWindow::cancelSave() {
    if (!m_naming) return;
    m_naming = false;
    m_nameInput->unfocus();
    m_nameInput->setVisible(false);
    m_nameLabel->setVisible(false);
    m_status->setVisible(true);
    this->updateButtons();
    if (m_tab == Tab::Code && this->isVisible()) m_code->focus();
}
