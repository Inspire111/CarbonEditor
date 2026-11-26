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
    constexpr float pulseOpacity = 0.45f;       // accent fill at the start of a click pulse
    constexpr float pulseDuration = 0.35f;      // seconds for a click pulse to fade out
    constexpr ccColor3B danger{0xD2, 0x55, 0x4C};
    constexpr ccColor3B success{0x5D, 0xB8, 0x72};

    constexpr ccColor4F toColor4F(ccColor3B color, float opacity = 1.f) {
        return {color.r / 255.f, color.g / 255.f, color.b / 255.f, opacity};
    }

    // Marquee outline width, in points.
    constexpr float lassoStrokeWidth = 0.5f;

    // Fonts. Geode converts each TTF so one em is this many points at every texture quality
    // (Phase 0 findings), so a label's scale is its size in points divided by fontEm.
    constexpr char const* fontRegular = GEODE_MOD_ID "/inter.fnt";
    constexpr char const* fontSemibold = GEODE_MOD_ID "/inter-semibold.fnt";
    constexpr float fontEm = 16.f;
    constexpr float bodyText = 4.5f;
    constexpr float smallText = 3.8f;
    constexpr float sectionTitle = 5.f;

    // Sizes, in points.
    constexpr float dividerWidth = 0.5f;   // lines between areas
    constexpr float cornerRadius = 1.5f;   // fields and buttons; panels are square
    constexpr float iconSize = 9.f;        // icon drawing box inside a button
    constexpr float iconStroke = 0.45f;    // half the width of an icon's lines

    constexpr float railWidth = 26.f;
    constexpr float railButton = 18.f;
    constexpr float railGap = 4.f;
    constexpr float railGroupGap = 9.f;    // between button groups, with a divider in the middle

    constexpr float layerBarMargin = 4.f;  // from the canvas's top and right edges
    constexpr float layerBarHeight = 16.f;
    constexpr float layerBarButton = 14.f;
    constexpr float layerBarLabelWidth = 22.f;
    constexpr float layerBarPadding = 1.f;

    constexpr float menuRowHeight = 11.f;
    constexpr float menuPaddingX = 4.f;      // text inset from the menu's left and right edges
    constexpr float menuPaddingY = 1.5f;     // above the first row and below the last
    constexpr float menuRowInset = 1.f;      // hover highlight inset from the menu's edges
    constexpr float menuShortcutGap = 10.f;  // least space between a label and its keybind
    constexpr float menuDividerSpace = 3.f;  // height of the gap that holds a divider
    constexpr float menuMinWidth = 60.f;
}
