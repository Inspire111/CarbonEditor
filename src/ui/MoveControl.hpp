#pragma once

#include <Geode/Geode.hpp>

#include <optional>

namespace carbon {
    class EditorBridge;

    // Carbon's own canvas control for moving the selection, beside vanilla's warp, rotate and
    // scale controls (PLAN.md, Phase 6 changes): an arrow along the level's X axis, one along its
    // Y axis, and a square where they meet, at the selection's center. It turns with the camera.
    // It takes no clicks itself: InputRouter asks which handle is under a press and drags the
    // selection through EditorBridge. It shows while it is on, something is selected and no
    // playtest runs, and turns itself off when nothing is selected, as vanilla's controls do.
    class MoveControl : public cocos2d::CCDrawNode {
    public:
        enum class Handle { X, Y, Both };

        static MoveControl* create(EditorBridge& bridge);

        void setActive(bool active);
        bool isActive() const { return m_active; }
        // Drawn on the canvas now.
        bool isShown() const { return m_shown; }

        // The handle under a screen point (in points), if it shows.
        std::optional<Handle> handleAt(cocos2d::CCPoint screenPoint) const;
        void setHovered(std::optional<Handle> handle);
        void setDragged(std::optional<Handle> handle);

    private:
        explicit MoveControl(EditorBridge& bridge);
        bool init() override;
        void update(float dt) override;
        void redraw();

        EditorBridge& m_bridge;
        bool m_active = false;
        bool m_shown = false;
        cocos2d::CCPoint m_center;              // on the screen
        cocos2d::CCPoint m_axisX{1.f, 0.f};     // the level's axes on the screen, unit length
        cocos2d::CCPoint m_axisY{0.f, 1.f};
        std::optional<Handle> m_hovered;
        std::optional<Handle> m_dragged;
    };
}
