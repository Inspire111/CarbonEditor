#include "core/UnifiedColors.hpp"

#include "core/EditorBridge.hpp"
#include "core/Settings.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    // Declared one by one: GD has a Slider class of its own.
    using carbon::unified::Range;
    using carbon::unified::Slider;
    using carbon::unified::range;

    // GD keeps saturation and brightness at least this high when it applies HSV
    // (GameToolbox::transformColor, read from the 2.2091 binary), so no adjustment turns them off.
    constexpr double kMinSaturationOrBrightness = 0.0001;

    int clampTo(Slider slider, int value) {
        auto [min, max] = range(slider);
        return std::clamp(value, min, max);
    }

    int hundredths(float value) {
        return static_cast<int>(std::lround(std::clamp(value, 0.f, 1.f) * 100.f));
    }

    // Red with no HSV at all: plain red.
    carbon::ColorState plain(int channel) {
        carbon::ColorState state;
        state.channel = channel;
        return state;
    }
}

carbon::unified::Kind carbon::unified::kindOf(ObjectColor const& color) {
    switch (color.channel) {
        case kRed:
        case kRedBlending:
            return Kind::Red;
        case kBlack:
        case kBlackBlending:
            return Kind::Black;
        case kPlayer1: return Kind::Player1;
        case kPlayer2: return Kind::Player2;
        case kLightBG: return Kind::LightBG;
        default:
            return color.isDefault ? Kind::Unset : Kind::Other;
    }
}

bool carbon::unified::isBlending(int channel) {
    return channel == kRedBlending || channel == kBlackBlending;
}

carbon::unified::Range carbon::unified::range(Slider slider) {
    // GD's own hue range; saturation and brightness above 1 change nothing on red.
    return slider == Slider::Hue ? Range{-180, 180} : Range{0, 100};
}

int carbon::unified::get(Sliders const& sliders, Slider slider) {
    switch (slider) {
        case Slider::Hue: return sliders.hue;
        case Slider::Saturation: return sliders.saturation;
        case Slider::Brightness: return sliders.brightness;
    }
    return 0;
}

void carbon::unified::set(Sliders& sliders, Slider slider, int value) {
    value = clampTo(slider, value);
    switch (slider) {
        case Slider::Hue: sliders.hue = value; break;
        case Slider::Saturation: sliders.saturation = value; break;
        case Slider::Brightness: sliders.brightness = value; break;
    }
}

carbon::unified::Sliders carbon::unified::slidersOf(ColorState const& state) {
    // Red has full saturation and brightness, so an absolute adjustment adds to 1.
    Sliders sliders;
    sliders.hue = clampTo(Slider::Hue, static_cast<int>(std::lround(state.hue)));
    sliders.saturation = hundredths(state.absoluteSaturation ? 1.f + state.saturation : state.saturation);
    sliders.brightness = hundredths(state.absoluteBrightness ? 1.f + state.brightness : state.brightness);
    return sliders;
}

carbon::unified::RGB carbon::unified::colorOf(Sliders const& sliders) {
    // GD's HSV on red, then cocos2d's RGBfromHSV (CCControlUtils), as transformColor runs them.
    double hue = static_cast<double>(sliders.hue);
    if (hue < 0.0) hue += 360.0;
    double s = std::clamp(sliders.saturation / 100.0, kMinSaturationOrBrightness, 1.0);
    double v = std::clamp(sliders.brightness / 100.0, kMinSaturationOrBrightness, 1.0);

    double hh = hue >= 360.0 ? 0.0 : hue / 60.0;
    auto sector = static_cast<long>(hh);
    double ff = hh - static_cast<double>(sector);
    double p = v * (1.0 - s);
    double q = v * (1.0 - s * ff);
    double t = v * (1.0 - s * (1.0 - ff));
    double r = v, g = p, b = q;
    switch (sector) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    auto channel = [](double value) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<int>(value * 255.0), 0, 255));
    };
    return {channel(r), channel(g), channel(b)};
}

carbon::ColorState carbon::unified::withSliders(ObjectColor const& color, Sliders const& sliders) {
    auto kind = kindOf(color);
    if (kind != Kind::Red && kind != Kind::Unset) return color.state;
    ColorState state;
    state.channel = kind == Kind::Red ? color.channel : kRed;
    state.hue = static_cast<float>(clampTo(Slider::Hue, sliders.hue));
    state.saturation = clampTo(Slider::Saturation, sliders.saturation) / 100.f;
    state.brightness = clampTo(Slider::Brightness, sliders.brightness) / 100.f;
    return state;
}

carbon::ColorState carbon::unified::pickRed(ObjectColor const& color) {
    switch (kindOf(color)) {
        case Kind::Red: return color.state;
        // Still on its default: its HSV, which the sliders show, now applies to red.
        case Kind::Unset: {
            auto state = color.state;
            state.channel = kRed;
            return state;
        }
        case Kind::Black: return plain(isBlending(color.channel) ? kRedBlending : kRed);
        case Kind::Player1:
        case Kind::Player2:
        case Kind::LightBG:
            return plain(kRed);
        case Kind::Other: break;
    }
    return color.state;
}

carbon::ColorState carbon::unified::pickBlack(ObjectColor const& color) {
    auto kind = kindOf(color);
    if (kind == Kind::Other) return color.state;
    if (kind == Kind::Black && !color.state.hasHSV()) return color.state;
    return plain(isBlending(color.channel) ? kBlackBlending : kBlack);
}

carbon::ColorState carbon::unified::withBlending(ObjectColor const& color, bool on) {
    auto state = color.state;
    switch (kindOf(color)) {
        case Kind::Red: state.channel = on ? kRedBlending : kRed; break;
        case Kind::Black: state.channel = on ? kBlackBlending : kBlack; break;
        case Kind::Unset:
            if (on) state.channel = kRedBlending;
            break;
        default: break;
    }
    return state;
}

carbon::ColorState carbon::unified::pickFixed(ObjectColor const& color, int channel) {
    if (kindOf(color) == Kind::Other) return color.state;
    return plain(channel);
}

carbon::ColorState carbon::unified::dropFixed(ObjectColor const& color) {
    switch (kindOf(color)) {
        case Kind::Player1:
        case Kind::Player2:
        case Kind::LightBG:
            return plain(kRed);
        default:
            return color.state;
    }
}

carbon::UnifiedColors::UnifiedColors(EditorBridge& bridge)
    : m_bridge(bridge), m_enabled(settings::unifiedColors()) {}

bool carbon::UnifiedColors::isSetUp(unified::Channel const& channel) const {
    return m_bridge.channelIs(channel.id, {channel.color.r, channel.color.g, channel.color.b, channel.blending});
}

void carbon::UnifiedColors::write(unified::Channel const& channel) {
    m_bridge.setChannel(channel.id, {channel.color.r, channel.color.g, channel.color.b, channel.blending});
}

void carbon::UnifiedColors::start() {
    if (!m_enabled) {
        m_state = State::Off;
        return;
    }

    // A channel is free when the level never set it and nothing in the level refers to it. A level
    // whose channels are each set up or free gets set up; any other keeps its channels.
    auto used = m_bridge.channelsInUse(unified::kRed, unified::kBlackBlending);
    bool allSetUp = true;
    bool canSetUp = true;
    for (auto const& channel : unified::kChannels) {
        if (this->isSetUp(channel)) continue;
        allSetUp = false;
        bool inUse = used & (1u << (channel.id - unified::kRed));
        if (inUse || !m_bridge.isChannelUnset(channel.id)) canSetUp = false;
    }

    if (allSetUp) {
        m_state = State::Active;
        log::info("Unified Colors: channels 1 to 4 are already set up in this level");
    }
    else if (canSetUp) {
        for (auto const& channel : unified::kChannels) {
            if (!this->isSetUp(channel)) this->write(channel);
        }
        m_state = State::Active;
        log::info("Unified Colors: set up channels 1 to 4, which this level didn't use");
    }
    else {
        m_state = State::NeedsSetup;
        log::info("Unified Colors: this level already uses channels 1 to 4, so they stay as they are");
    }
}

void carbon::UnifiedColors::setUp() {
    if (!m_enabled) return;
    for (auto const& channel : unified::kChannels) {
        if (!this->isSetUp(channel)) this->write(channel);
    }
    m_state = State::Active;
    log::info("Unified Colors: set up channels 1 to 4 when asked");
}

void carbon::UnifiedColors::enforce() {
    // A popup changing a channel shows its own color while it is open; the channel goes back once
    // it closes. During a playtest the level's triggers drive the colors.
    if (m_state != State::Active || !m_bridge.isFrontmost() || m_bridge.isPlaytesting()) return;
    for (auto const& channel : unified::kChannels) {
        if (this->isSetUp(channel)) continue;
        this->write(channel);
        log::debug("Unified Colors: put channel {} back", channel.id);
    }
}
