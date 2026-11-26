#include "input/HitTest.hpp"

#include "ui/Shell.hpp"

#include <Geode/Geode.hpp>

bool carbon::HitTest::isMouseOverCarbonUI() const {
    return m_shell && m_shell->contains(geode::cocos::getMousePos());
}
