#pragma once

#include <Geode/Geode.hpp>

namespace carbon {
    // Carbon's icons. Most are Lucide's (resources/icons, white, so one image serves every color
    // and state); the rest are drawn as flat line shapes. Each fits a square of the given size
    // around the center.
    enum class Icon {
        Leave,   // the top bar's pause menu
        Settings,
        Pause,
        Music,
        Stop,
        Play,
        SaveAndPlay,
        Link,
        Unlink,
        Toggle,
        ChevronLeft,
        ChevronRight,
        ChevronDown,
        Search,
        Lock,
        Unlock,
        Layers,
        Eye,     // Carbon's UI shown
        EyeOff,  // hidden
        Check,   // a menu row that is on
        Close,   // a window's cross
    };

    // The icon's image (a Carbon sprite name, without the mod ID), or null for one drawn in code.
    char const* iconSprite(Icon icon);
    // Its image as a white sprite scaled to the size, for its owner to tint; null for drawn icons.
    cocos2d::CCSprite* createIconSprite(Icon icon, float size);
    // Draws a drawn icon. Icons with an image draw nothing here.
    void drawIcon(cocos2d::CCDrawNode* node, Icon icon, cocos2d::CCPoint center, float size, cocos2d::ccColor4F color);

    // A filled rectangle with rounded corners.
    void drawRoundedRect(cocos2d::CCDrawNode* node, cocos2d::CCRect const& rect, float radius, cocos2d::ccColor4F color);
}
