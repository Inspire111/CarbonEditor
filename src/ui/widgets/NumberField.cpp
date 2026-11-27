#include "ui/widgets/NumberField.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>

using namespace geode::prelude;

namespace {
    constexpr float kTextPaddingX = 2.f;

    ccColor4B toColor4B(ccColor3B color, float opacity = 1.f) {
        return {color.r, color.g, color.b, static_cast<GLubyte>(opacity * 255.f + 0.5f)};
    }

    std::size_t digitCount(int value) {
        std::size_t digits = 1;
        for (int rest = std::abs(value) / 10; rest > 0; rest /= 10) ++digits;
        return digits;
    }
}

carbon::NumberField* carbon::NumberField::create(Options options, std::function<void(int)> onConfirm) {
    auto ret = new NumberField();
    if (ret->init(std::move(options), std::move(onConfirm))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::NumberField::init(Options options, std::function<void(int)> onConfirm) {
    if (!CCNode::init()) return false;

    m_options = std::move(options);
    m_onConfirm = std::move(onConfirm);
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize({m_options.width, theme::panelFieldHeight});

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    float textScale = theme::bodyText / theme::fontEm;
    m_input = TextInput::create(
        {std::max(1.f, m_options.width - 2 * kTextPaddingX), theme::panelFieldHeight},
        m_options.placeholder, theme::fontRegular
    );
    m_input->hideBG();
    m_input->setAnchorPoint({0.f, 0.f});
    m_input->setPosition({kTextPaddingX, 0.f});
    m_input->setAlignment(Label::Alignment::Center);
    m_input->setPadding({0.f, 0.f});
    m_input->setFontScale(textScale);
    m_input->setPlaceholderScale(textScale);
    m_input->setTextColor(toColor4B(theme::textPrimary));
    m_input->setPlaceholderColor(toColor4B(theme::textSecondary));
    m_input->setCaretColor(toColor4B(theme::accent));
    m_input->setSelectionColor(toColor4B(theme::accent, 2 * theme::accentSoftOpacity));
    bool negative = m_options.min < 0;
    m_input->setCommonFilter(negative ? CommonFilter::Int : CommonFilter::Uint);
    m_input->setMaxCharCount(std::max(digitCount(m_options.min), digitCount(m_options.max)) + (negative ? 1 : 0));
    m_input->setFocusCallback([this](TextInput::FocusState state) {
        this->onFocusChanged(state == TextInput::FocusState::Focused);
    });
    // Until typing starts the field takes no touches, so a press on it reaches InputRouter.
    m_input->setEnabled(false);
    this->addChild(m_input);

    this->drawBackground();
    return true;
}

void carbon::NumberField::drawBackground() {
    // The field being typed in gets the accent outline (PLAN.md, palette), and a hovered one a
    // lighter outline, since it can be dragged.
    m_background->clear();
    auto size = this->getContentSize();
    CCRect bounds{0.f, 0.f, size.width, size.height};
    auto outline = m_focused ? theme::accent : (m_hovered && m_enabled ? theme::textSecondary : theme::border);
    drawRoundedRect(m_background, bounds, theme::cornerRadius, theme::toColor4F(outline));
    drawRoundedRect(
        m_background,
        {theme::dividerWidth, theme::dividerWidth, size.width - 2 * theme::dividerWidth, size.height - 2 * theme::dividerWidth},
        theme::cornerRadius,
        theme::toColor4F(m_hovered && m_enabled && !m_focused ? theme::bgHover : theme::bgField)
    );
}

void carbon::NumberField::setValue(std::optional<int> value) {
    m_value = value;
    if (!m_focused) this->showValue();
}

void carbon::NumberField::showValue() {
    m_input->setString(m_value ? std::to_string(*m_value) : std::string());
}

void carbon::NumberField::showText(std::string const& text) {
    if (!m_focused) m_input->setString(text);
}

void carbon::NumberField::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) this->discard();
    m_input->setTextColor(toColor4B(enabled ? theme::textPrimary : theme::textDisabled));
    this->drawBackground();
}

void carbon::NumberField::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->drawBackground();
}

bool carbon::NumberField::isEditing() const {
    return m_focused;
}

void carbon::NumberField::startEditing() {
    if (!m_enabled || m_focused) return;
    this->showValue();
    m_input->setEnabled(true);
    m_input->focus();
}

std::optional<int> carbon::NumberField::typedValue() const {
    auto const& text = m_input->getString();
    int value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || error != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return std::clamp(value, m_options.min, m_options.max);
}

void carbon::NumberField::onFocusChanged(bool focused) {
    m_focused = focused;
    this->drawBackground();

    if (focused) {
        // Typing replaces the value; it is selected on the next frame, once the focus settled.
        this->scheduleOnce(schedule_selector(NumberField::selectAll), 0.f);
        return;
    }

    // Done typing: the field stops taking touches again.
    m_input->setEnabled(false);
    bool quiet = m_quiet;
    m_quiet = false;
    // A field taken off the screen (the panel rebuilding, the editor closing) confirms nothing.
    if (quiet || !this->isRunning()) return;
    if (!m_options.confirmOnBlur) return;

    auto value = this->typedValue();
    if (value && value != m_value) m_onConfirm(*value);
    else this->showValue();
}

void carbon::NumberField::selectAll(float) {
    if (!m_focused) return;
    m_input->setSelection(0, static_cast<int>(m_input->getString().size()));
}

void carbon::NumberField::confirm() {
    if (!m_focused) return;
    auto value = this->typedValue();
    m_quiet = true;
    m_input->unfocus();
    if (value) m_onConfirm(*value);
    else this->showValue();
}

void carbon::NumberField::cancel() {
    if (!m_focused) return;
    m_quiet = true;
    m_input->unfocus();
    this->showValue();
}

void carbon::NumberField::discard() {
    this->cancel();
}

void carbon::NumberField::step(int delta) {
    if (!m_focused) return;
    int value = this->typedValue().value_or(m_value.value_or(0));
    value = std::clamp(value + delta, m_options.min, m_options.max);
    auto text = std::to_string(value);
    m_input->setString(text);
    m_input->setCursorPos(static_cast<int>(text.size()));
}
