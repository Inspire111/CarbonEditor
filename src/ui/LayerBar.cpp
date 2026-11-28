#include "ui/LayerBar.hpp"

#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/Icons.hpp"
#include "ui/widgets/IconButton.hpp"
#include "ui/widgets/NumberField.hpp"

using namespace geode::prelude;

using VanillaButton = carbon::EditorBridge::VanillaButton;

namespace {
    // Width of the bar's contents: four buttons and the label, with padding at both ends.
    constexpr float kWidth = 4 * carbon::theme::layerBarButton + carbon::theme::layerBarLabelWidth
        + 2 * carbon::theme::layerBarPadding;
}

carbon::LayerBar::LayerBar(EditorBridge& bridge) : m_bridge(bridge) {}

carbon::LayerBar* carbon::LayerBar::create(EditorBridge& bridge) {
    auto ret = new LayerBar(bridge);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::LayerBar::init() {
    if (!CCNode::init()) return false;

    this->setContentSize({kWidth, theme::layerBarHeight});

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    CCRect bounds{0.f, 0.f, kWidth, theme::layerBarHeight};
    drawRoundedRect(m_background, bounds, theme::cornerRadius, theme::toColor4F(theme::border));
    drawRoundedRect(
        m_background,
        {theme::dividerWidth, theme::dividerWidth, kWidth - 2 * theme::dividerWidth, theme::layerBarHeight - 2 * theme::dividerWidth},
        theme::cornerRadius,
        theme::toColor4F(theme::bgPanel)
    );
    this->addChild(m_background);

    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    m_menu->setPosition({0.f, 0.f});
    m_menu->setContentSize({kWidth, theme::layerBarHeight});
    this->addChild(m_menu);

    auto& bridge = m_bridge;
    auto make = [this](Icon icon, std::function<void()> onClick) {
        auto button = IconButton::create(icon, theme::layerBarButton, std::move(onClick));
        m_menu->addChild(button);
        return button;
    };
    m_prev = make(Icon::ChevronLeft, [&bridge] { bridge.press(VanillaButton::PrevLayer); });
    m_next = make(Icon::ChevronRight, [&bridge] { bridge.press(VanillaButton::NextLayer); });
    m_lock = make(Icon::Unlock, [&bridge] { bridge.press(VanillaButton::LockLayer); });
    m_all = make(Icon::Layers, [&bridge] { bridge.press(VanillaButton::AllLayers); });

    // The layer typed goes on Enter, or on a click elsewhere.
    NumberField::Options options;
    options.width = theme::layerBarLabelWidth - 2 * theme::layerBarPadding;
    options.min = 0;
    options.max = 9999;
    options.placeholder = "All";
    m_field = NumberField::create(std::move(options), [&bridge](int layer) { bridge.goToLayer(layer); });
    this->addChild(m_field);

    // Left to right: previous, label, next, lock, all layers.
    float y = theme::layerBarHeight / 2.f;
    float x = theme::layerBarPadding + theme::layerBarButton / 2.f;
    m_prev->setPosition({x, y});
    x += theme::layerBarButton / 2.f + theme::layerBarLabelWidth / 2.f;
    m_field->setPosition({x - m_field->getContentSize().width / 2.f, y - theme::panelFieldHeight / 2.f});
    x += theme::layerBarLabelWidth / 2.f + theme::layerBarButton / 2.f;
    m_next->setPosition({x, y});
    x += theme::layerBarButton;
    m_lock->setPosition({x, y});
    x += theme::layerBarButton;
    m_all->setPosition({x, y});

    this->refresh();
    return true;
}

float carbon::LayerBar::width() {
    return kWidth;
}

bool carbon::LayerBar::fieldContains(CCPoint screenPoint) {
    auto size = m_field->getContentSize();
    auto origin = m_field->convertToWorldSpace({0.f, 0.f});
    return this->isVisible() && CCRect{origin.x, origin.y, size.width, size.height}.containsPoint(screenPoint);
}

void carbon::LayerBar::setFieldHovered(bool hovered) {
    m_field->setHovered(hovered);
}

void carbon::LayerBar::editLayer() {
    if (!m_bridge.isPlaytesting()) m_field->startEditing();
}

bool carbon::LayerBar::isEditing() const {
    return m_field->isEditing();
}

void carbon::LayerBar::confirmEdit() {
    m_field->confirm();
}

void carbon::LayerBar::cancelEdit() {
    m_field->cancel();
}

void carbon::LayerBar::stepEdit(int delta) {
    m_field->step(delta);
}

void carbon::LayerBar::refresh() {
    // All layers show the placeholder. While typing the field keeps what is typed.
    int layer = m_bridge.currentLayer();
    auto shown = layer >= 0 ? std::optional<int>(layer) : std::nullopt;
    if (m_field->value() != shown) m_field->setValue(shown);
    m_field->setEnabled(!m_bridge.isPlaytesting());

    m_prev->setEnabled(m_bridge.isEnabled(VanillaButton::PrevLayer));
    m_next->setEnabled(m_bridge.isEnabled(VanillaButton::NextLayer));

    bool locked = m_bridge.isCurrentLayerLocked();
    m_lock->setIcon(locked ? Icon::Lock : Icon::Unlock);
    m_lock->setActive(locked);
    m_lock->setEnabled(m_bridge.isEnabled(VanillaButton::LockLayer));
    m_all->setEnabled(m_bridge.isEnabled(VanillaButton::AllLayers));
}
