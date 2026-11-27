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
    if (objects.empty()) {
        summary.levelName = bridge.levelName();
        summary.levelObjects = bridge.levelObjectCount();
        return summary;
    }

    Shared objectID, editorLayer, editorLayer2, zLayer, zOrder, baseChannel, detailChannel;
    std::unordered_map<int, std::size_t> groupIndex;
    std::size_t ownZLayers = 0;

    for (auto object : objects) {
        auto facts = bridge.facts(object);
        objectID.add(facts.objectID);
        summary.anyTrigger = summary.anyTrigger || facts.trigger;

        for (int group : facts.state.groups) {
            auto [it, added] = groupIndex.try_emplace(group, summary.groups.size());
            if (added) summary.groups.push_back({group, 0, 0});
            ++summary.groups[it->second].holders;
        }
        for (int group : facts.state.parentGroups) {
            auto it = groupIndex.find(group);
            if (it != groupIndex.end()) ++summary.groups[it->second].parents;
        }

        editorLayer.add(facts.state.editorLayer);
        editorLayer2.add(facts.state.editorLayer2);
        zLayer.add(facts.zLayer);
        zOrder.add(facts.zOrder);
        if (facts.state.zLayer != 0) ++ownZLayers;
        if (facts.zLayerFixed) ++summary.zLayerFixed;

        addColor(summary.base, baseChannel, facts.base);
        addColor(summary.detail, detailChannel, facts.detail);

        for (std::size_t i = 0; i < kObjectOptionCount; ++i) {
            if (facts.options[i]) ++summary.options[i];
        }
    }

    summary.objectID = objectID.value;
    summary.editorLayer = editorLayer.value;
    summary.editorLayer2 = editorLayer2.value;
    summary.zLayer = zLayer.value;
    summary.zLayerDefault = ownZLayers == 0;
    summary.zOrder = zOrder.value;
    summary.base.channel = baseChannel.value;
    summary.detail.channel = detailChannel.value;

    summary.canEditObject = bridge.canOpen(EditorBridge::Popup::EditObject);
    summary.canEditSpecial = bridge.canOpen(EditorBridge::Popup::EditSpecial);
    summary.canEditColors = bridge.canOpen(EditorBridge::Popup::Colors);
    return summary;
}
