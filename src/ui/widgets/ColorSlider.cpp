#include "ui/widgets/ColorSlider.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace {
    ccColor3B mix(ccColor3B a, ccColor3B b, float t) {
        auto channel = [t](GLubyte from, GLubyte to) {
            return static_cast<GLubyte>(std::clamp(static_cast<int>(from + (to - from) * t + 0.5f), 0, 255));
        };
        return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
    }
}

carbon::ColorSlider* carbon::ColorSlider::create(float width) {
    auto ret = new ColorSlider();
    if (ret->init(width)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::ColorSlider::init(float width) {
    if (!CCNode::init()) return false;

    // As tall as a field, so it is as easy to hit; the track is thinner, in the middle.
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize({width, theme::panelFieldHeight});

    m_drawing = CCDrawNode::create();
    m_drawing->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_drawing);

    m_colors = {theme::textSecondary, theme::textSecondary};
    this->redraw();
    return true;
}

float carbon::ColorSlider::inset() const {
    // The knob stays inside the track at both ends.
    return theme::colorSliderKnobWidth / 2.f + theme::dividerWidth;
}

void carbon::ColorSlider::redraw() {
    m_drawing->clear();
    auto size = this->getContentSize();
    float trackBottom = (size.height - theme::colorSliderHeight) / 2.f;
    CCRect track{0.f, trackBottom, size.width, theme::colorSliderHeight};

    auto outline = m_enabled && m_hovered ? theme::textSecondary : theme::border;
    drawRoundedRect(m_drawing, track, theme::cornerRadius, theme::toColor4F(outline));

    // The gradient, in bands. Greyed out, it fades into the panel.
    CCRect inner{
        track.origin.x + theme::dividerWidth, track.origin.y + theme::dividerWidth,
        track.size.width - 2 * theme::dividerWidth, track.size.height - 2 * theme::dividerWidth,
    };
    drawRoundedRect(m_drawing, inner, theme::cornerRadius, theme::toColor4F(theme::bgPanel));
    float opacity = m_enabled ? 1.f : theme::disabledColorOpacity;
    int bands = std::max(1, theme::colorSliderSteps);
    float bandWidth = inner.size.width / static_cast<float>(bands);
    std::size_t last = m_colors.size() - 1;
    for (int i = 0; i < bands; ++i) {
        // Each band takes the color at its middle.
        float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(bands) * static_cast<float>(last);
        auto index = std::min(static_cast<std::size_t>(t), last - 1);
        auto color = mix(m_colors[index], m_colors[index + 1], t - static_cast<float>(index));
        float left = inner.origin.x + bandWidth * static_cast<float>(i);
        // Bands overlap a little so no seam shows between them.
        float right = i + 1 == bands ? inner.getMaxX() : left + bandWidth + 0.05f;
        CCPoint corners[] = {
            {left, inner.getMinY()}, {right, inner.getMinY()}, {right, inner.getMaxY()}, {left, inner.getMaxY()},
        };
        m_drawing->drawPolygon(corners, 4, theme::toColor4F(color, opacity), 0.f, {0.f, 0.f, 0.f, 0.f});
    }

    if (!m_enabled || !m_fraction) return;
    float x = this->inset() + std::clamp(*m_fraction, 0.f, 1.f) * (size.width - 2 * this->inset());
    float half = theme::colorSliderKnobWidth / 2.f;
    CCRect knob{
        x - half, trackBottom - theme::colorSliderKnobOverhang,
        theme::colorSliderKnobWidth, theme::colorSliderHeight + 2 * theme::colorSliderKnobOverhang,
    };
    // A dark rim keeps the knob visible on light colors.
    CCRect rim{knob.origin.x - theme::dividerWidth, knob.origin.y - theme::dividerWidth, knob.size.width + 2 * theme::dividerWidth, knob.size.height + 2 * theme::dividerWidth};
    drawRoundedRect(m_drawing, rim, theme::cornerRadius, theme::toColor4F(theme::bgApp));
    drawRoundedRect(m_drawing, knob, theme::cornerRadius, theme::toColor4F(theme::colorSliderKnob));
}

void carbon::ColorSlider::setGradient(std::vector<ccColor3B> colors) {
    if (colors.size() < 2) return;
    m_colors = std::move(colors);
    this->redraw();
}

void carbon::ColorSlider::setFraction(std::optional<float> fraction) {
    if (m_fraction == fraction) return;
    m_fraction = fraction;
    this->redraw();
}

void carbon::ColorSlider::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    this->redraw();
}

void carbon::ColorSlider::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    this->redraw();
}

float carbon::ColorSlider::fractionAt(float screenX) {
    float local = this->convertToNodeSpace({screenX, 0.f}).x;
    float width = this->getContentSize().width - 2 * this->inset();
    if (width <= 0.f) return 0.f;
    return std::clamp((local - this->inset()) / width, 0.f, 1.f);
}
