#pragma once

#include "query/Syntax.hpp"

#include <Geode/Geode.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

namespace carbon {
    class CoverableInput;

    // The Select window's Code tab editor (PLAN.md, "Select tool and rail changes", part 3): Geode's
    // text field in multiline mode, with keywords, properties, options, names, numbers, strings and
    // comments in their colors (theme::code…), and the first error underlined. Like the drawer's
    // search field, it takes its own clicks and typing; InputRouter adds what it lacks: Tab, the
    // suggestion list's keys, and the wheel.
    class CodeEditor : public cocos2d::CCNode {
    public:
        static CodeEditor* create(cocos2d::CCSize size);

        std::string const& text() const;
        // Replaces the whole text, with the caret at its end.
        void setText(std::string const& text);
        // Runs after every change to the text, typed or not.
        void setOnChange(std::function<void()> onChange) { m_onChange = std::move(onChange); }
        // What floats above the editor (a menu, the suggestion list), so the field lets go of
        // presses there.
        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered);
        // Its own suggestion list, which takes presses without taking the keyboard.
        void setPassThrough(std::function<bool(cocos2d::CCPoint)> through);

        bool isFocused() const { return m_focused; }
        void focus();
        void unfocus();
        bool contains(cocos2d::CCPoint screenPoint);

        // The caret, as a byte offset into text().
        std::size_t caret() const;
        // Writes text in place of [start, end) (byte offsets), leaving the caret after it.
        void replace(std::size_t start, std::size_t end, std::string const& with);
        // Types text at the caret, over the selection.
        void insert(std::string const& text);
        // Where a byte offset shows on the screen: the bottom left of its place on its line.
        cocos2d::CCPoint screenPosition(std::size_t offset);
        float lineHeight();

        // Underlines a stretch of the text (bytes), or nothing.
        void setError(std::optional<query::Span> span);
        // Scrolls by wheel notches (positive goes up).
        void scroll(float notches);
        // Runs every frame: keeps the underline under its text as the field scrolls.
        void refresh();

    private:
        bool init(cocos2d::CCSize size);
        void onTextChanged();
        void recolor();
        void drawFrame();
        void drawError();
        std::size_t codepointOf(std::size_t byte) const;
        std::size_t byteOf(std::size_t codepoint) const;

        CoverableInput* m_input = nullptr;
        cocos2d::CCDrawNode* m_frame = nullptr;
        cocos2d::CCDrawNode* m_underline = nullptr;
        std::function<void()> m_onChange;
        std::optional<query::Span> m_error;
        bool m_focused = false;
        cocos2d::CCPoint m_drawnAt;  // where the text was when the underline was drawn
    };
}
