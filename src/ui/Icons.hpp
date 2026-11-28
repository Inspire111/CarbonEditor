#pragma once

#include <Geode/Geode.hpp>

namespace carbon {
    // Carbon's icons, drawn as flat line shapes so one icon serves every color and state, and no
    // image files are needed. Each fits a square of the given size around the center.
    enum class Icon {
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
    };

    void drawIcon(cocos2d::CCDrawNode* node, Icon icon, cocos2d::CCPoint center, float size, cocos2d::ccColor4F color);

    // A filled rectangle with rounded corners.
    void drawRoundedRect(cocos2d::CCDrawNode* node, cocos2d::CCRect const& rect, float radius, cocos2d::ccColor4F color);
}
