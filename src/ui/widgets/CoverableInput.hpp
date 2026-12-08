#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>

#include <functional>
#include <string>
#include <string_view>

namespace carbon {
    // A Geode text field that lets go of presses where something of Carbon's floats above it (the
    // Select window, or a menu or list over the field). Geode's fields take touches ahead of every
    // menu, so without this a press on what covers the field would reach the field instead.
    class CoverableInput : public geode::TextInput {
    public:
        static CoverableInput* create(cocos2d::CCSize const& size, std::string placeholder, geode::ZStringView font, bool multiline = false);

        void setCoveredBy(std::function<bool(cocos2d::CCPoint)> covered) { m_coveredBy = std::move(covered); }
        // What belongs to the field and floats above it (its suggestion list): presses there go to
        // it, and the field keeps the keyboard.
        void setPassThrough(std::function<bool(cocos2d::CCPoint)> through) { m_passThrough = std::move(through); }
        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
        // Types text at the caret, over the selection, as the keyboard would.
        void insert(std::string_view text);

    private:
        std::function<bool(cocos2d::CCPoint)> m_coveredBy;
        std::function<bool(cocos2d::CCPoint)> m_passThrough;
    };
}
