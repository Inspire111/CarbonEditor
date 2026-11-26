#include "ui/LayerBar.hpp"

#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/Icons.hpp"
#include "ui/widgets/IconButton.hpp"

#include <Geode/ui/Label.hpp>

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

    m_label = Label::create("", theme::fontRegular);
    m_label->setScale(theme::bodyText / theme::fontEm);
    m_label->setColor(theme::textPrimary);
    m_label->setAnchorPoint({0.5f, 0.5f});
    this->addChild(m_label);

    // Left to right: previous, label, next, lock, all layers.
    float y = theme::layerBarHeight / 2.f;
    float x = theme::layerBarPadding + theme::layerBarButton / 2.f;
    m_prev->setPosition({x, y});
    x += theme::layerBarButton / 2.f + theme::layerBarLabelWidth / 2.f;
    m_label->setPosition({x, y});
    x += theme::layerBarLabelWidth / 2.f + theme::layerBarButton / 2.f;
    m_next->setPosition({x, y});
    x += theme::layerBarButton;
    m_lock->setPosition({x, y});
    x += theme::layerBarButton;
    m_all->setPosition({x, y});

    this->refresh();
    return true;
}

void carbon::LayerBar::layout(CCRect const& canvas) {
    this->setPosition({
        canvas.getMaxX() - theme::layerBarMargin - kWidth,
        canvas.getMaxY() - theme::layerBarMargin - theme::layerBarHeight,
    });
}

void carbon::LayerBar::refresh() {
    auto text = m_bridge.currentLayerLabel();
    if (text != m_labelText) {
        m_labelText = text;
        m_label->setString(text.c_str());
    }

    m_prev->setEnabled(m_bridge.isEnabled(VanillaButton::PrevLayer));
    m_next->setEnabled(m_bridge.isEnabled(VanillaButton::NextLayer));

    bool locked = m_bridge.isCurrentLayerLocked();
    m_lock->setIcon(locked ? Icon::Lock : Icon::Unlock);
    m_lock->setActive(locked);
    m_lock->setEnabled(m_bridge.isEnabled(VanillaButton::LockLayer));
    m_all->setEnabled(m_bridge.isEnabled(VanillaButton::AllLayers));
}
