#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>

#include <functional>
#include <optional>
#include <string>

namespace carbon {
    // A field that shows a whole number. It takes no clicks of its own: its owner, fed by
    // InputRouter, either drags the value (PLAN.md, Phase 6 changes) or starts typing in it. While
    // typing, Enter confirms the edit and Esc cancels it; InputRouter passes those keys on, since
    // GD gives Enter to the editor even while a field is typing. Clicking elsewhere confirms too,
    // unless the field is set to confirm only on Enter.
    class NumberField : public cocos2d::CCNode {
    public:
        struct Options {
            float width = 0.f;
            int min = 0;
            int max = 0;
            std::string placeholder;
            bool confirmOnBlur = true;  // clicking elsewhere confirms the edit
        };

        // onConfirm gets the typed value, clamped to the range.
        static NumberField* create(Options options, std::function<void(int)> onConfirm);

        // The value shown when not typing. Nothing shows the placeholder (an em dash, for objects
        // that differ).
        void setValue(std::optional<int> value);
        std::optional<int> value() const { return m_value; }
        // Shows this instead of the value while it is dragged, until the next setValue.
        void showText(std::string const& text);
        void setEnabled(bool enabled);
        bool isEnabled() const { return m_enabled; }
        void setHovered(bool hovered);

        bool isEditing() const;
        // Starts typing in the field, with its value selected.
        void startEditing();
        // Enter: confirms what was typed and stops typing.
        void confirm();
        // Esc: puts the shown value back and stops typing.
        void cancel();
        // Stops typing without confirming, for when what the field edits went away.
        void discard();
        // Up and Down while typing: changes the typed value by delta.
        void step(int delta);
        // What is typed in it now, clamped to the range, or nothing when that isn't a number.
        std::optional<int> typedValue() const;

    private:
        bool init(Options options, std::function<void(int)> onConfirm);
        void onFocusChanged(bool focused);
        void selectAll(float);
        void drawBackground();
        void showValue();

        Options m_options;
        std::function<void(int)> m_onConfirm;
        cocos2d::CCDrawNode* m_background = nullptr;
        geode::TextInput* m_input = nullptr;  // takes touches and the keyboard only while typing
        std::optional<int> m_value;
        bool m_enabled = true;
        bool m_focused = false;
        bool m_hovered = false;
        bool m_quiet = false;  // the next focus loss confirms nothing
    };
}
