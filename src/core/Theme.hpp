#pragma once

#include <Geode/Geode.hpp>

// Carbon's palette and sizes (PLAN.md, "Visual design"). Near-black neutral grays with one warm
// accent that only marks what is active. Changing a value here changes it everywhere.
namespace carbon::theme {
    using cocos2d::ccColor3B;
    using cocos2d::ccColor4F;

    constexpr ccColor3B bgApp{0x12, 0x12, 0x12};
    constexpr ccColor3B bgPanel{0x1C, 0x1C, 0x1C};
    constexpr ccColor3B bgSection{0x23, 0x23, 0x23};
    constexpr ccColor3B bgField{0x16, 0x16, 0x16};
    constexpr ccColor3B bgHover{0x2C, 0x2C, 0x2C};
    constexpr ccColor3B bgPressed{0x34, 0x34, 0x34};
    constexpr ccColor3B border{0x2F, 0x2F, 0x2F};
    constexpr ccColor3B textPrimary{0xD4, 0xD4, 0xD4};
    constexpr ccColor3B textSecondary{0x8A, 0x8A, 0x8A};
    constexpr ccColor3B textDisabled{0x5A, 0x5A, 0x5A};
    constexpr ccColor3B accent{0xE8, 0x82, 0x3A};
    constexpr float accentSoftOpacity = 0.18f;  // accentSoft is accent at this opacity
    constexpr ccColor3B danger{0xD2, 0x55, 0x4C};
    constexpr ccColor3B success{0x5D, 0xB8, 0x72};

    constexpr ccColor4F toColor4F(ccColor3B color, float opacity = 1.f) {
        return {color.r / 255.f, color.g / 255.f, color.b / 255.f, opacity};
    }

    // Marquee outline width, in points.
    constexpr float lassoStrokeWidth = 0.5f;
}
