#pragma once

#include "ui/Icons.hpp"

#include <Geode/Geode.hpp>

#include <functional>
#include <vector>

namespace carbon {
    class EditorBridge;
    class IconButton;

    // The icon rail on the left edge: settings and pause, then music playback, playtest, stop
    // playtest and Save and Play, then the link controls.
    class LeftRail : public cocos2d::CCNode {
    public:
        static LeftRail* create(EditorBridge& bridge);

        // Lays the rail out for a screen of this size, in points.
        void layout(cocos2d::CCSize screen);
        // Mirrors vanilla's state (playtest running, music playing, which buttons are usable).
        void refresh();

    private:
        explicit LeftRail(EditorBridge& bridge);
        bool init() override;
        IconButton* addButton(Icon icon, std::function<void()> onClick);

        EditorBridge& m_bridge;
        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_border = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        std::vector<cocos2d::CCLayerColor*> m_dividers;

        IconButton* m_settings = nullptr;
        IconButton* m_pause = nullptr;
        IconButton* m_music = nullptr;
        IconButton* m_playtest = nullptr;
        IconButton* m_stop = nullptr;
        IconButton* m_saveAndPlay = nullptr;
        IconButton* m_link = nullptr;
        IconButton* m_unlink = nullptr;
        IconButton* m_enableLink = nullptr;
    };
}
