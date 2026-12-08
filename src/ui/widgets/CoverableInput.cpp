#include "ui/widgets/CoverableInput.hpp"

using namespace geode::prelude;

carbon::CoverableInput* carbon::CoverableInput::create(CCSize const& size, std::string placeholder, ZStringView font, bool multiline) {
    auto ret = new CoverableInput();
    if (ret->initWithSize(size, std::move(placeholder), font, multiline)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::CoverableInput::ccTouchBegan(CCTouch* touch, CCEvent* event) {
    if (m_passThrough && m_passThrough(touch->getLocation())) return false;
    // A press on what covers the field is a press elsewhere: the field stops typing, as it does for
    // any press outside it.
    if (m_coveredBy && m_coveredBy(touch->getLocation())) {
        this->detachWithIME();
        return false;
    }
    return TextInput::ccTouchBegan(touch, event);
}

void carbon::CoverableInput::insert(std::string_view text) {
    if (text.empty()) return;
    this->insertText(text.data(), static_cast<int>(text.size()), KEY_None);
}
