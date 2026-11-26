#include "core/EditorBridge.hpp"

#include <alphalaneous.editor-touch-api/API.hpp>

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    // Vanilla's m_selectedMode values (confirmed in Phase 0): 1 delete, 2 build, 3 edit, 4 view.
    constexpr int kEditMode = 3;

    // EditorSFXManager actions vanilla plays for the same selections.
    constexpr int kSelectSound = 121;
    constexpr int kSwipeSelectSound = 122;

    // Vanilla treats an MB1 drag as a camera drag once it has moved this many points.
    constexpr float kCameraDragThreshold = 20.f;

    // Margins vanilla passes when it constrains the camera after a drag.
    constexpr float kCameraMargin = -100.f;

    // True if a is drawn above b: higher z layer first, then higher z order, then the newer object.
    bool drawsAbove(GameObject* a, GameObject* b) {
        auto layerA = static_cast<int>(a->getObjectZLayer());
        auto layerB = static_cast<int>(b->getObjectZLayer());
        if (layerA != layerB) return layerA > layerB;
        auto orderA = a->getObjectZOrder();
        auto orderB = b->getObjectZOrder();
        if (orderA != orderB) return orderA > orderB;
        return a->m_uniqueID > b->m_uniqueID;
    }

    CCArray* toArray(std::vector<GameObject*> const& objects) {
        auto array = CCArray::createWithCapacity(objects.size());
        for (auto object : objects) {
            array->addObject(object);
        }
        return array;
    }

    void playSound(int action) {
        EditorSFXManager::sharedState()->playAction(action);
    }
}

carbon::EditorBridge::EditorBridge(EditorUI* ui) : m_ui(ui) {}

CCPoint carbon::EditorBridge::toWorld(CCPoint touchPoint) const {
    return m_ui->m_editorLayer->m_objectLayer->convertToNodeSpace(touchPoint);
}

CCPoint carbon::EditorBridge::toScreen(CCPoint worldPoint) const {
    // Editor Touch API rotates touch points by the camera angle before listeners see them, so
    // the object layer maps world points into that rotated space. Rotate back to draw on screen.
    auto point = m_ui->m_editorLayer->m_objectLayer->convertToWorldSpace(worldPoint);
    float angle = m_ui->m_editorLayer->m_gameState.m_cameraAngle;
    if (angle == 0.f) return point;

    auto size = CCDirector::get()->getWinSize();
    CCPoint pivot{size.width / 2.f, size.height / 2.f};
    float radians = CC_DEGREES_TO_RADIANS(-angle);
    float cosA = std::cos(radians);
    float sinA = std::sin(radians);
    auto offset = point - pivot;
    return {pivot.x + offset.x * cosA - offset.y * sinA, pivot.y + offset.x * sinA + offset.y * cosA};
}

bool carbon::EditorBridge::isSelectable(GameObject* object) const {
    return object
        && !m_ui->m_editorLayer->isLayerLocked(object->m_editorLayer)
        && m_ui->canSelectObject(object);
}

std::vector<GameObject*> carbon::EditorBridge::objectsAt(CCPoint worldPoint) const {
    std::vector<GameObject*> result;
    auto objects = m_ui->m_editorLayer->objectsAtPosition(worldPoint);
    if (!objects) return result;

    for (auto object : CCArrayExt<GameObject*>(objects)) {
        if (this->isSelectable(object)) result.push_back(object);
    }
    std::sort(result.begin(), result.end(), drawsAbove);
    return result;
}

std::vector<GameObject*> carbon::EditorBridge::objectsInRect(CCRect const& worldRect) const {
    std::vector<GameObject*> result;
    auto objects = m_ui->m_editorLayer->objectsInRect(worldRect, false);
    if (!objects) return result;

    for (auto object : CCArrayExt<GameObject*>(objects)) {
        if (this->isSelectable(object)) result.push_back(object);
    }
    return result;
}

bool carbon::EditorBridge::isSelected(GameObject* object) const {
    return object && object->m_isSelected;
}

bool carbon::EditorBridge::hasSelection() const {
    return m_ui->m_selectedObject || m_ui->m_selectedObjects->count() > 0;
}

void carbon::EditorBridge::refreshAfterSelectionChange() {
    // What vanilla runs when a selection touch ends.
    m_ui->updateButtons();
    if (!this->hasSelection()) {
        m_ui->deactivateRotationControl();
        m_ui->deactivateScaleControl();
        m_ui->deactivateTransformControl();
    }
    m_ui->updateObjectInfoLabel();
    m_ui->updateScaleControl();
    m_ui->updateTransformControl();
}

GameObject* carbon::EditorBridge::soleSelection() const {
    // Vanilla keeps a single selected object in m_selectedObject and several in m_selectedObjects.
    auto selected = m_ui->m_selectedObjects;
    if (m_ui->m_selectedObject) return selected->count() == 0 ? m_ui->m_selectedObject : nullptr;
    return selected->count() == 1 ? static_cast<GameObject*>(selected->objectAtIndex(0)) : nullptr;
}

void carbon::EditorBridge::selectOnly(GameObject* object) {
    if (this->soleSelection() == object) return;

    m_ui->createUndoSelectObject(false);
    m_ui->deselectAll();
    m_ui->selectObject(object, false);
    playSound(kSelectSound);
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::toggle(GameObject* object) {
    m_ui->createUndoSelectObject(false);
    if (object->m_isSelected) {
        m_ui->deselectObject(object);
    }
    else {
        // Adding to the selection goes through selectObjects, as vanilla's Shift-click does.
        m_ui->selectObjects(CCArray::createWithObject(object), false);
        playSound(kSelectSound);
    }
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::selectMany(std::vector<GameObject*> const& objects, bool additive) {
    if (additive) {
        std::vector<GameObject*> added;
        for (auto object : objects) {
            if (!object->m_isSelected) added.push_back(object);
        }
        if (added.empty()) return;

        m_ui->createUndoSelectObject(false);
        m_ui->selectObjects(toArray(added), false);
    }
    else {
        if (objects.empty() && !this->hasSelection()) return;

        m_ui->createUndoSelectObject(false);
        m_ui->deselectAll();
        if (!objects.empty()) m_ui->selectObjects(toArray(objects), false);
    }

    if (!objects.empty()) playSound(kSwipeSelectSound);
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::deselectAll() {
    if (!this->hasSelection()) return;

    m_ui->createUndoSelectObject(false);
    m_ui->deselectAll();
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::pan(CCPoint delta) {
    auto layer = m_ui->m_editorLayer->m_objectLayer;
    layer->setPosition(layer->getPosition() + delta);
    m_ui->constrainGameLayerPosition(kCameraMargin, kCameraMargin);
    m_ui->updateSlider();
}

void carbon::EditorBridge::suppressCameraDrag(CCTouch* touch) {
    // Carbon cancels vanilla's MB1 camera drag but keeps its bookkeeping: once the drag passes
    // vanilla's threshold it is marked as a camera drag, so the release isn't treated as a tap
    // (which in Build or Delete mode would place or delete an object at the drag's start).
    if (m_ui->m_isDraggingCamera) return;
    if (touch->getLocation().getDistance(m_ui->m_swipeStart) < kCameraDragThreshold) return;

    m_ui->m_isDraggingCamera = true;
    alpha::editor_touch::stopSwipeTrigger(touch);
}

bool carbon::EditorBridge::beginTouchControls(CCTouch* touch) {
    return alpha::editor_touch::handleTouchControlsBegin(touch);
}

bool carbon::EditorBridge::isEditMode() const {
    return m_ui->m_selectedMode == kEditMode;
}

void carbon::EditorBridge::enterEditMode() {
    if (this->isEditMode()) return;
    m_ui->toggleMode(m_ui->m_editModeBtn);
}

bool carbon::EditorBridge::isPlaytesting() const {
    return m_ui->m_editorLayer->m_playbackMode != PlaybackMode::Not;
}
