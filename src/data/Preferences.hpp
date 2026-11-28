#pragma once

// Small choices the settings panel remembers between game sessions, in the mod's saved values.
namespace carbon::preferences {
    // The Transform section's pivot for several objects: Each (true) or Center (false, the start).
    bool pivotEach();
    void setPivotEach(bool each);

    // Whether Scale X and Scale Y are locked together (they start locked).
    bool scaleLocked();
    void setScaleLocked(bool locked);
}
