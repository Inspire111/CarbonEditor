#include "ui/panel/SelectionSummary.hpp"

#include "core/EditorBridge.hpp"

#include <algorithm>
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

    void addColor(carbon::SelectionSummary::Color& summary, Shared& channel, carbon::ObjectColor const& color) {
        if (!color.changeable) return;
        ++summary.changeable;
        channel.add(color.channel);
        if (color.isDefault) ++summary.defaults;
        if (color.hsv) ++summary.hsv;
    }
}

carbon::SelectionSummary carbon::summarize(EditorBridge& bridge) {
    SelectionSummary summary;
    summary.playtesting = bridge.isPlaytesting();

    auto objects = bridge.selection();
    summary.count = objects.size();
    if (objects.empty()) return summary;
    summary.groupIDOffset = bridge.groupIDOffset();

    Shared editorLayer, editorLayer2, zLayer, zOrder, baseChannel, detailChannel;
    Shared channel, enterChannel, material, controlID;
    std::unordered_map<int, std::size_t> groupIndex;
    std::size_t ownZLayers = 0;

    for (auto object : objects) {
        auto facts = bridge.facts(object);
        auto const& state = facts.state;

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

        addColor(summary.base, baseChannel, facts.base);
        addColor(summary.detail, detailChannel, facts.detail);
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
    summary.base.channel = baseChannel.value;
    summary.detail.channel = detailChannel.value;

    summary.canEditColors = bridge.canOpen(EditorBridge::Popup::Colors);
    return summary;
}
