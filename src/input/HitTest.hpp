#pragma once

namespace carbon {
    class Shell;

    // Answers whether the mouse is over Carbon's UI, so canvas gestures never start there.
    class HitTest {
    public:
        explicit HitTest(Shell* shell) : m_shell(shell) {}

        // Uses the real mouse position: Editor Touch API rotates touch points with the camera,
        // but Carbon's UI does not rotate.
        bool isMouseOverCarbonUI() const;

    private:
        Shell* m_shell;  // child of the EditorUI, which outlives this
    };
}
