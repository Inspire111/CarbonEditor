#include "input/CursorLock.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace {
    // ShowCursor keeps a count per thread, and the cursor shows while it is 0 or more. Something
    // else may have raised it, so the lock lowers it as often as it takes, up to this many times.
    constexpr int kMaxHides = 32;
}

carbon::CursorLock::~CursorLock() {
    this->unlock();
}

bool carbon::CursorLock::lock() {
    if (m_locked) return true;

    // The game's window is the foreground one while its mouse button is held.
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId()) return false;
    RECT client;
    POINT cursor;
    if (!GetClientRect(window, &client) || !GetCursorPos(&cursor)) return false;
    LONG width = client.right - client.left;
    if (width <= 0 || client.bottom - client.top <= 0) return false;
    POINT center{(client.left + client.right) / 2, (client.top + client.bottom) / 2};
    if (!ClientToScreen(window, &center)) return false;

    m_locked = true;
    m_restoreX = cursor.x;
    m_restoreY = cursor.y;
    m_centerX = center.x;
    m_centerY = center.y;
    m_pointsPerPixel = CCDirector::get()->getWinSize().width / static_cast<float>(width);

    // The middle of the window leaves the most room for each move before the screen's edge stops
    // the cursor; it is read and put back on every move.
    m_hides = 0;
    int count = 0;
    do {
        count = ShowCursor(FALSE);
        ++m_hides;
    } while (count >= 0 && m_hides < kMaxHides);
    SetCursorPos(m_centerX, m_centerY);
    return true;
}

float carbon::CursorLock::takeDeltaX() {
    if (!m_locked) return 0.f;
    POINT cursor;
    if (!GetCursorPos(&cursor)) return 0.f;
    LONG dx = cursor.x - m_centerX;
    // Putting the cursor back makes the system report one more move, to the middle, which reads
    // as no change.
    if (cursor.x != m_centerX || cursor.y != m_centerY) SetCursorPos(m_centerX, m_centerY);
    return static_cast<float>(dx) * m_pointsPerPixel;
}

void carbon::CursorLock::unlock() {
    if (!m_locked) return;
    m_locked = false;
    SetCursorPos(m_restoreX, m_restoreY);
    for (; m_hides > 0; --m_hides) ShowCursor(TRUE);
}
