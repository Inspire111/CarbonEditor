#include "ui/panel/SelectionSummary.hpp"

#include "core/EditorBridge.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace {
    // Folds one object's value into a shared one: kept while every object agrees, cleared for good
    // once one differs.
    struct Shared {
        std::optional<int> value;
        bool differs = false;

        void add(int next) {
            if (differs) return;
            if (!value) value = next;
            else if (*value != next) {
                value.reset();
                differs = true;
            }
        }
    };

    struct SharedColor {
        Shared channel;
        Shared hue;
        Shared saturation;
        Shared brightness;
    };

    // Adds one object's color. True when it is on a channel Unified Colors doesn't use.
    bool addColor(carbon::SelectionSummary::Color& summary, SharedColor& shared, carbon::ObjectColor const& color) {
        using carbon::unified::Kind;
        if (!color.changeable) return false;
        ++summary.changeable;
        shared.channel.add(color.channel);
        if (color.isDefault) ++summary.defaults;
        if (color.state.hasHSV()) ++summary.hsv;

        auto kind = carbon::unified::kindOf(color);
        switch (kind) {
            case Kind::Unset: ++summary.unset; break;
            case Kind::Red: ++summary.red; break;
            case Kind::Black: ++summary.black; break;
            case Kind::Player1: ++summary.player1; break;
            case Kind::Player2: ++summary.player2; break;
            case Kind::LightBG: ++summary.lightBG; break;
            case Kind::Other: ++summary.other; break;
        }
        if ((kind == Kind::Red || kind == Kind::Black) && carbon::unified::isBlending(color.channel)) ++summary.blending;
        // The sliders show what red with the object's HSV looks like, also before it is on red.
        if (kind == Kind::Red || kind == Kind::Unset) {
            auto sliders = carbon::unified::slidersOf(color.state);
            shared.hue.add(sliders.hue);
            shared.saturation.add(sliders.saturation);
            shared.brightness.add(sliders.brightness);
        }
        return kind == Kind::Other;
    }

    void finishColor(carbon::SelectionSummary::Color& summary, SharedColor const& shared) {
        summary.channel = shared.channel.value;
        summary.hue = shared.hue.value;
        summary.saturation = shared.saturation.value;
        summary.brightness = shared.brightness.value;
    }
}

std::optional<int> carbon::SelectionSummary::Color::slider(unified::Slider which) const {
    switch (which) {
        case unified::Slider::Hue: return hue;
        case unified::Slider::Saturation: return saturation;
        case unified::Slider::Brightness: return brightness;
    }
    return std::nullopt;
}

carbon::SelectionSummary carbon::summarize(EditorBridge& bridge) {
    SelectionSummary summary;
    summary.playtesting = bridge.isPlaytesting();

    auto objects = bridge.selection();
    summary.count = objects.size();
    if (objects.empty()) return summary;
    summary.groupIDOffset = bridge.groupIDOffset();

    Shared editorLayer, editorLayer2, zLayer, zOrder;
    SharedColor base, detail;
    Shared channel, enterChannel, material, controlID;
    Shared rotation, scaleX, scaleY;
    std::unordered_map<int, std::size_t> groupIndex;
    std::size_t ownZLayers = 0;

    for (auto object : objects) {
        auto facts = bridge.facts(object);
        auto const& state = facts.state;

        rotation.add(static_cast<int>(std::lround(facts.rotation * 100.f)));
        scaleX.add(static_cast<int>(std::lround(facts.scaleX * 1000.f)));
        scaleY.add(static_cast<int>(std::lround(facts.scaleY * 1000.f)));

        for (int group : state.groups) {
            auto [it, added] = groupIndex.try_emplace(group, summary.groups.size());
            if (added) summary.groups.push_back({group, 0, 0});
            ++summary.groups[it->second].holders;
        }
        for (int group : state.parentGroups) {
            auto it = groupIndex.find(group);
            if (it != groupIndex.end()) ++summary.groups[it->second].parents;
        }

        editorLayer.add(state.editorLayer);
        editorLayer2.add(state.editorLayer2);
        zLayer.add(facts.zLayer);
        zOrder.add(facts.zOrder);
        if (state.zLayer != 0) ++ownZLayers;
        if (facts.zLayerFixed) ++summary.zLayerFixed;

        if (facts.orderable) {
            ++summary.orderable;
            channel.add(state.channel);
        }
        enterChannel.add(state.enterChannel);
        material.add(state.material);
        if (facts.hasControlID) {
            ++summary.triggers;
            controlID.add(state.controlID);
        }
        for (std::size_t i = 0; i < kObjectFlagCount; ++i) {
            if (state.flags[i]) ++summary.flags[i];
        }

        bool otherBase = addColor(summary.base, base, facts.base);
        bool otherDetail = addColor(summary.detail, detail, facts.detail);
        if (otherBase || otherDetail) ++summary.otherColors;
    }

    if (!summary.playtesting) {
        auto center = bridge.selectionCenter();
        summary.transform.x = static_cast<int>(std::lround(center.x * 100.f));
        summary.transform.y = static_cast<int>(std::lround(center.y * 100.f));
        // -180 and 180 are the same turn; the panel shows 180.
        summary.transform.rotation = rotation.value;
        if (summary.transform.rotation == -18000) summary.transform.rotation = 18000;
        summary.transform.scaleX = scaleX.value;
        summary.transform.scaleY = scaleY.value;
    }

    summary.editorLayer = editorLayer.value;
    summary.editorLayer2 = editorLayer2.value;
    summary.zLayer = zLayer.value;
    summary.zLayerDefault = ownZLayers == 0;
    summary.zOrder = zOrder.value;
    summary.channel = channel.value;
    summary.enterChannel = enterChannel.value;
    summary.material = material.value;
    summary.controlID = controlID.value;
    finishColor(summary.base, base);
    finishColor(summary.detail, detail);

    summary.canEditColors = bridge.canOpen(EditorBridge::Popup::Colors);
    return summary;
}
