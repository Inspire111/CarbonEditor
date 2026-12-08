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

    // The top bar, along the top of the screen right of the rail.
    constexpr float topBarHeight = 20.f;
    constexpr float topBarButton = 16.f;    // its icon buttons
    constexpr float topBarPadding = 3.f;    // from its ends
    constexpr float topBarGap = 2.f;        // between its buttons
    constexpr float topBarGroupGap = 6.f;   // between the control buttons and the layers

    // The move control on the canvas: an arrow along X, one along Y, and a square for both.
    constexpr ccColor3B axisX{0xE0, 0x5A, 0x50};
    constexpr ccColor3B axisY{0x6C, 0xC0, 0x5A};
    constexpr float moveArrowLength = 32.f;      // from the center to the tip, in points
    constexpr float moveArrowStroke = 0.6f;      // half the shaft's width
    constexpr float moveArrowHeadLength = 6.f;
    constexpr float moveArrowHeadWidth = 3.f;    // half the head's width
    constexpr float moveCenterSize = 6.f;
    constexpr float moveHandleReach = 3.5f;      // how far from a shaft a press still takes it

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
    constexpr float menuTickWidth = 7.f;     // the column a menu with ticks keeps for them
    constexpr float menuTickSize = 4.5f;

    // Item drawer, along the bottom of the screen.
    constexpr float drawerHeight = 87.f;
    constexpr float drawerSlideDuration = 0.12f;  // seconds to slide in or out
    constexpr float drawerPadding = 4.f;          // inside the drawer's edges
    constexpr float drawerRowGap = 3.f;           // between the search row and the sections
    constexpr float searchWidth = 120.f;
    constexpr float searchHeight = 11.f;
    constexpr float searchPaddingX = 3.f;         // text inset inside the search field
    constexpr float searchIconSize = 5.f;
    constexpr float sectionHeaderHeight = 11.f;
    constexpr float sectionGap = 4.f;             // below a section's last row of cells
    constexpr float chevronSize = 5.f;
    constexpr float cellSize = 20.f;
    constexpr float cellGap = 3.f;
    constexpr float cellIconInset = 1.f;          // between the cell's edge and the object's button
    constexpr float cellHoverOutline = 0.5f;
    constexpr float cellArmedOutline = 0.75f;
    constexpr float cellHighlightOutline = 1.f;  // the arrow keys' highlight
    constexpr float cellPressedOpacity = 0.3f;    // black over a cell while it is pressed
    constexpr float favoriteMarkSize = 4.5f;      // the folded corner on a favorite cell
    constexpr float drawerScrollStep = 2 * (cellSize + cellGap);  // points per wheel notch
    constexpr float drawerScrollSmoothing = 18.f; // how fast smooth scrolling catches up, per second
    constexpr float scrollbarWidth = 1.5f;
    constexpr float scrollbarGap = 1.5f;          // between the sections and the scrollbar
    constexpr float scrollbarMinLength = 8.f;
    constexpr float scrollbarOpacity = 0.6f;

    // Right settings panel, full height at the right edge of the screen.
    constexpr float panelWidth = 100.f;
    constexpr float panelSlideDuration = 0.12f;  // seconds to slide in or out
    constexpr float panelPadding = 5.f;          // content inset from the panel's edges
    constexpr float panelSectionGap = 7.f;       // between sections, with a divider in the middle
    constexpr float panelRowHeight = 11.f;
    constexpr float panelRowGap = 2.f;           // between rows of controls
    constexpr float panelFieldWidth = 30.f;
    constexpr float panelFieldHeight = 9.f;
    constexpr float panelButtonHeight = 11.f;
    constexpr float panelButtonPaddingX = 4.f;   // text inset inside a button
    constexpr float panelButtonGap = 2.f;
    constexpr float chipHeight = 9.f;
    constexpr float chipPaddingX = 2.5f;
    constexpr float chipGap = 2.f;
    constexpr float chipCloseSize = 3.f;         // the cross at a group chip's right end
    constexpr float chipCloseGap = 2.f;          // between a chip's number and its cross
    constexpr float zLayerButtonHeight = 10.f;
    constexpr float panelScrollStep = 24.f;      // points per wheel notch
    constexpr float checkBoxSize = 6.f;
    constexpr float checkBoxGap = 3.f;           // between a tick box and its label
    constexpr float checkMarkStroke = 0.4f;      // half the width of the tick's lines
    constexpr float parentChipOutline = 0.5f;    // the accent outline of a group parent's chip

    // The Colors section with Unified Colors.
    constexpr float swatchWidth = 16.f;          // the red and black base boxes
    constexpr float swatchHeight = 9.f;
    constexpr float swatchGap = 2.f;
    constexpr float swatchOutline = 0.75f;       // the picked box's accent outline
    constexpr float colorPartGap = 3.f;          // above the Detail block, below Base
    constexpr float colorSliderHeight = 4.f;     // a slider's track
    constexpr float colorSliderKnobWidth = 1.5f;
    constexpr float colorSliderKnobOverhang = 1.5f;  // the knob reaches this far above and below the track
    constexpr int colorSliderSteps = 36;         // a track's gradient is drawn in this many bands
    constexpr float colorSliderGap = 3.f;        // between a slider row's label, track and value
    constexpr float hsvFieldWidth = 17.f;
    constexpr float disabledColorOpacity = 0.3f; // a greyed-out box or track
    constexpr ccColor3B colorSliderKnob{0xF2, 0xF2, 0xF2};
    // Common Colors, inside the Colors section: rows of swatches that fill the panel's width.
    constexpr std::size_t commonColorCount = 10;
    constexpr std::size_t commonColorsPerRow = 5;
    constexpr float commonColorsGap = 4.f;       // above the Common Colors row
    constexpr float blendingMarkSize = 3.5f;     // the corner a blending color's box has
    constexpr float blendingMarkOpacity = 0.85f;
    constexpr float disclosureIconSize = 5.f;    // the chevron of a row that opens and closes

    // The Transform section.
    constexpr float lockButtonSize = 8.f;        // the scale lock, between Scale X and Scale Y
    constexpr float lockIconSize = 5.5f;
    constexpr float lockBracketGap = 2.5f;       // between the lock's bracket and the fields

    // The Select window (PLAN.md, "Select tool and rail changes"), floating over the canvas.
    constexpr float selectWindowWidth = 210.f;
    constexpr float selectTitleHeight = 14.f;
    constexpr float selectPadding = 5.f;          // inside the window's edges, below its title bar
    constexpr float selectColumnGap = 8.f;        // between the Basic tab's two columns
    constexpr float selectLabelWidth = 38.f;      // a filter's label, before its fields
    constexpr float selectFieldWidth = 26.f;      // a From or To field
    constexpr float selectRangeGap = 6.f;         // between From and To, with a dash in it
    constexpr float selectSectionGap = 4.f;       // above the Z layer row and the status line
    constexpr float selectZLayerButtonWidth = 13.f;
    constexpr float selectStatusHeight = 9.f;
    constexpr float selectCloseSize = 10.f;       // the title bar's cross
    constexpr float selectCloseIconSize = 4.5f;
    constexpr float selectTopGap = 6.f;           // below the top bar, where it first opens
    constexpr float selectCameraButtonWidth = 22.f;
    constexpr float selectTabGap = 1.f;           // between the title bar's tabs

    // The Code tab's editor (part 3): its padding, how far a wheel notch scrolls it, and its colors.
    constexpr float codePadding = 1.5f;
    constexpr float codeCaretRoom = 1.f;          // inside the field, so the caret shows at a line's start
    constexpr int codeScrollLines = 3;
    constexpr float codeErrorStroke = 0.4f;       // half the width of the error's underline
    constexpr float codeErrorMinWidth = 3.f;      // an error at the end of a line still shows
    constexpr ccColor3B codeKeyword = accent;
    constexpr ccColor3B codeProperty{0x9C, 0xC4, 0xE4};
    constexpr ccColor3B codeOption{0xC3, 0xA6, 0xE0};
    constexpr ccColor3B codeName = textPrimary;
    constexpr ccColor3B codeNumber{0xB5, 0xD4, 0x9A};
    constexpr ccColor3B codeString{0xD9, 0xB4, 0x8A};
    constexpr ccColor3B codeComment{0x7A, 0x7A, 0x7A};
    constexpr ccColor3B codeSymbol{0xA8, 0xA8, 0xA8};

    // The suggestion list under the caret.
    constexpr float suggestionRowHeight = 8.5f;
    constexpr float suggestionWidth = 112.f;
    constexpr float suggestionPaddingX = 3.f;
    constexpr float suggestionGap = 1.f;          // between the caret's line and the list

    // Moving the camera to what a query found: it glides there, and shows it inside the canvas,
    // this far from the free area's edges. A side the Select window leaves narrower than
    // framingMinSide isn't used.
    constexpr float cameraGlideDuration = 0.3f;   // seconds
    constexpr float framingMargin = 14.f;
    constexpr float framingMinSide = 40.f;

    // Dragging a number in the panel changes it by one per this many points, ten with Shift.
    constexpr float scrubPointsPerStep = 3.f;
    constexpr float scrubThreshold = 2.f;        // points the mouse moves before a press is a drag

    // Tooltips.
    constexpr float tooltipPadding = 3.f;
    constexpr float tooltipOffset = 3.f;          // from what it describes
    constexpr float tooltipLineGap = 1.f;
    constexpr float tooltipDelay = 0.35f;         // seconds of hovering before the first tooltip shows
    constexpr float tooltipCooldown = 0.4f;       // after this long away, the delay applies again
}
