#pragma once

#include "ui/Icons.hpp"

#include <Geode/Geode.hpp>

#include <functional>
#include <vector>

namespace carbon {
    class EditorBridge;
    class IconButton;

    // The icon rail on the left edge: settings and pause, then music playback, playtest, stop
    // playtest and Save and Play, then the link controls. At the bottom, a button hides or shows
    // Carbon's UI; while it is hidden that button is all the rail shows.
    class LeftRail : public cocos2d::CCNode {
    public:
        static LeftRail* create(EditorBridge& bridge, std::function<void()> onToggleUI);

        // Lays the rail out for a screen of this size, in points.
        void layout(cocos2d::CCSize screen);
        // Mirrors vanilla's state (playtest running, music playing, which buttons are usable).
        void refresh();
        void setUIHidden(bool hidden);
        // Whether a screen point (in points) is on the rail: only its toggle button while the UI
        // is hidden.
        bool contains(cocos2d::CCPoint screenPoint);

    private:
        LeftRail(EditorBridge& bridge, std::function<void()> onToggleUI);
        bool init() override;
        IconButton* addButton(Icon icon, std::function<void()> onClick);

        EditorBridge& m_bridge;
        cocos2d::CCLayerColor* m_background = nullptr;
        cocos2d::CCLayerColor* m_border = nullptr;
        cocos2d::CCMenu* m_menu = nullptr;
        cocos2d::CCMenu* m_toggleMenu = nullptr;  // the toggle button's, which stays while the rest hides
        std::function<void()> m_onToggleUI;
        bool m_uiHidden = false;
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
        IconButton* m_toggleUI = nullptr;
    };
}
