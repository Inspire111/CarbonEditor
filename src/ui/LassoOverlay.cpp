#include "ui/LassoOverlay.hpp"

#include "core/Theme.hpp"

using namespace geode::prelude;

carbon::LassoOverlay* carbon::LassoOverlay::create() {
    auto ret = new LassoOverlay();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::LassoOverlay::init() {
    if (!CCDrawNode::init()) return false;

    // Straight alpha, so the fill blends at accentSoft's real opacity.
    this->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->setVisible(false);
    return true;
}

void carbon::LassoOverlay::show(std::array<CCPoint, 4> corners) {
    this->clear();
    this->drawPolygon(
        corners.data(), static_cast<unsigned int>(corners.size()),
        theme::toColor4F(theme::accent, theme::accentSoftOpacity),
        theme::lassoStrokeWidth, theme::toColor4F(theme::accent),
        BorderAlignment::Inside
    );
    this->setVisible(true);
}

void carbon::LassoOverlay::hide() {
    this->clear();
    this->setVisible(false);
}
