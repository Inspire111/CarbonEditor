#pragma once

namespace carbon {
    // What the left mouse button is doing (PLAN.md, "Input pipeline"). The middle button only
    // pans, so InputRouter tracks it on its own.
    enum class Gesture {
        None,
        PendingClick,   // pressed, not yet moved past the drag threshold
        Lasso,          // dragging a selection rectangle from empty space
        ObjectDrag,     // dragging from an object: selects it, moves nothing
        Paint,          // an object is armed: places it in every grid cell the press crosses
        TouchControls,  // a vanilla rotate/scale/transform control owns the touch
        OverUI,         // pressed on Carbon's UI: does nothing until released
        FieldPress,     // pressed on a panel or Select window number, not yet dragged: a click there starts typing
        FieldDrag,      // dragging a panel or Select window number sideways to change it
        SliderDrag,     // pressing or dragging one of the panel's color sliders
        SwatchPress,    // pressing a Common Colors box: released on it, it sets that color
        MoveDrag,       // dragging a handle of the move control: the selection moves with it
        LayerFieldPress,  // pressing the top bar's layer number: released, typing starts in it
        ArmedDoubleClick,  // the second press of a double-click on an object while one is armed
        WindowMove,     // dragging the Select window by its title bar
    };
}
