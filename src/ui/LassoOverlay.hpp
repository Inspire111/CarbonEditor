#pragma once

#include <Geode/Geode.hpp>

#include <array>

namespace carbon {
    // The selection rectangle drawn while dragging from empty space: accentSoft fill with an
    // accent outline, in screen space.
    class LassoOverlay : public cocos2d::CCDrawNode {
    public:
        static LassoOverlay* create();

        // Corners in screen space, in drawing order.
        void show(std::array<cocos2d::CCPoint, 4> corners);
        void hide();

    protected:
        bool init() override;
    };
}
