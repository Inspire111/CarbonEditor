#pragma once

namespace carbon {
    // Holds the system cursor while a panel number is dragged (PLAN.md, "Select tool and rail
    // changes", part 1): the cursor hides and sits in the middle of the game window, each mouse move
    // is read and the cursor put back there, so a drag can go on however far the mouse moves. When
    // the lock ends the cursor shows again where it was when the lock began. Windows only, like
    // Carbon: it moves the cursor with SetCursorPos and hides it with ShowCursor.
    class CursorLock {
    public:
        CursorLock() = default;
        // Ends a lock still held, so the cursor never stays hidden.
        ~CursorLock();

        CursorLock(CursorLock const&) = delete;
        CursorLock& operator=(CursorLock const&) = delete;

        // Hides the cursor and moves it to the middle of the game window. False, with nothing
        // changed, when the game's window isn't the foreground one.
        bool lock();
        // How far the mouse moved sideways since the lock or the last call, in points, and puts the
        // cursor back in the middle.
        float takeDeltaX();
        // Moves the cursor back where the lock began and shows it again.
        void unlock();
        bool isLocked() const { return m_locked; }

    private:
        bool m_locked = false;
        long m_restoreX = 0;  // where the cursor was when the lock began, in screen pixels
        long m_restoreY = 0;
        long m_centerX = 0;   // the middle of the game window, in screen pixels
        long m_centerY = 0;
        float m_pointsPerPixel = 1.f;
        int m_hides = 0;      // ShowCursor(FALSE) calls the unlock undoes
    };
}
