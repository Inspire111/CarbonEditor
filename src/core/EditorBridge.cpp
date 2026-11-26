#include "core/EditorBridge.hpp"

#include <alphalaneous.editor-touch-api/API.hpp>

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    // Vanilla's m_selectedMode values (confirmed in Phase 0): 1 delete, 2 build, 3 edit, 4 view.
    constexpr int kEditMode = 3;

    // EditorSFXManager actions vanilla plays for the same selections, and for its Paste.
    constexpr int kSelectSound = 121;
    constexpr int kSwipeSelectSound = 122;
    constexpr int kPasteSound = 111;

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

carbon::EditorBridge::SelectionStamp carbon::EditorBridge::selectionStamp() const {
    auto selected = m_ui->m_selectedObjects;
    unsigned count = selected->count();
    return {
        m_ui->m_selectedObject,
        count,
        count > 0 ? static_cast<GameObject*>(selected->objectAtIndex(0)) : nullptr,
        count > 0 ? static_cast<GameObject*>(selected->lastObject()) : nullptr,
    };
}

bool carbon::EditorBridge::canRun(EditAction action) const {
    switch (action) {
        case EditAction::Paste:
            return !GameManager::sharedState()->m_editorClipboard.empty();
        // Vanilla copies the values of one object only.
        case EditAction::CopyValues:
            return this->soleSelection() != nullptr;
        case EditAction::PasteState:
        case EditAction::PasteColor:
            return this->hasSelection() && m_ui->m_editorLayer->m_copyStateObject;
        case EditAction::Deselect:
        case EditAction::GoToLayer:
        case EditAction::Copy:
        case EditAction::Duplicate:
            return this->hasSelection();
    }
    return false;
}

void carbon::EditorBridge::run(EditAction action, CCPoint worldPoint) {
    if (!this->canRun(action)) return;

    switch (action) {
        case EditAction::Deselect: m_ui->onDeselectAll(nullptr); break;
        case EditAction::GoToLayer: m_ui->onGoToLayer(nullptr); break;
        case EditAction::Copy: m_ui->onCopy(nullptr); break;
        case EditAction::Paste: this->pasteAt(worldPoint); break;
        case EditAction::Duplicate: m_ui->onDuplicate(nullptr); break;
        case EditAction::CopyValues:
            this->storeSoleSelectionAsSingle();
            m_ui->onCopyState(nullptr);
            break;
        case EditAction::PasteState: m_ui->onPasteState(nullptr); break;
        case EditAction::PasteColor: m_ui->onPasteColor(nullptr); break;
    }
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::pasteAt(CCPoint worldPoint) {
    // Vanilla's Paste (onPaste, doPasteObjects) centers the pasted objects on the grid-snapped
    // screen center; this centers them on the given point instead. pasteObjects records the
    // paste as one undo step and selects the pasted objects, so there is nothing else to do.
    std::string clipboard = GameManager::sharedState()->m_editorClipboard;
    if (clipboard.empty()) return;

    playSound(kPasteSound);
    auto objects = m_ui->pasteObjects(clipboard, false, false);
    m_ui->m_editorLayer->m_buildStats.noteAction();
    if (objects && objects->count() > 0) {
        m_ui->repositionObjectsToCenter(objects, m_ui->getGridSnappedPos(worldPoint), false);
    }
}

void carbon::EditorBridge::storeSoleSelectionAsSingle() {
    // Vanilla's single-object handlers (Copy Values) read m_selectedObject, which is empty when
    // the only selected object sits in m_selectedObjects. Store it the way they expect. The
    // selection itself doesn't change, so this records no undo step.
    if (m_ui->m_selectedObject) return;
    auto object = this->soleSelection();
    if (!object) return;
    m_ui->deselectAll();
    m_ui->selectObject(object, false);
}

std::string carbon::EditorBridge::shortcutFor(EditAction action) const {
    GJActionID id = GJActionID::Paste;
    switch (action) {
        case EditAction::Deselect: id = GJActionID::DeselectAll; break;
        case EditAction::GoToLayer: id = GJActionID::GoToLayer; break;
        case EditAction::Copy: id = GJActionID::Copy; break;
        case EditAction::Paste: id = GJActionID::Paste; break;
        case EditAction::Duplicate: id = GJActionID::Duplicate; break;
        case EditAction::CopyValues: id = GJActionID::CopyValues; break;
        case EditAction::PasteState: id = GJActionID::PasteState; break;
        case EditAction::PasteColor: id = GJActionID::PasteColor; break;
    }

    auto keybinds = GJKeybindManager::sharedState();
    if (!keybinds) return "";
    for (int chord : keybinds->chordsForAction(static_cast<int>(id))) {
        if (GJKeybindManager::isControllerChord(chord)) continue;
        return Keybind::fromVanillaChord(chord).toString();
    }
    return "";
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

bool carbon::EditorBridge::isPlaytestRunning() const {
    return m_ui->m_editorLayer->m_playbackMode == PlaybackMode::Playing;
}

bool carbon::EditorBridge::isMusicPlaying() const {
    return m_ui->m_playbackActive;
}

bool carbon::EditorBridge::areLinkControlsOn() const {
    return !m_ui->m_linkControlsDisabled;
}

std::string carbon::EditorBridge::currentLayerLabel() const {
    auto label = m_ui->m_currentLayerLabel;
    return label ? label->getString() : "";
}

bool carbon::EditorBridge::isCurrentLayerLocked() const {
    int layer = m_ui->m_editorLayer->m_currentLayer;
    return layer >= 0 && m_ui->m_editorLayer->isLayerLocked(layer);
}

CCMenuItem* carbon::EditorBridge::buttonByID(char const* id, CCMenuItem* fallback) const {
    auto item = typeinfo_cast<CCMenuItem*>(m_ui->getChildByIDRecursive(id));
    return item ? item : fallback;
}

CCMenuItem* carbon::EditorBridge::vanillaButton(VanillaButton button) const {
    switch (button) {
        case VanillaButton::MusicPlayback: return m_ui->m_playbackBtn;
        // Found by Node ID first. The bindings' m_playtestPauseBtn turned out to be the editor's
        // pause button, so the playtest members are only a fallback.
        case VanillaButton::Playtest:
            return this->buttonByID("playtest-button", m_ui->m_playtestBtn);
        case VanillaButton::StopPlaytest:
            return this->buttonByID("stop-playtest-button", m_ui->m_playtestStopBtn);
        case VanillaButton::Link: return m_ui->m_linkBtn;
        case VanillaButton::Unlink: return m_ui->m_unlinkBtn;
        case VanillaButton::EnableLink: return m_ui->m_enableLinkBtn;
        case VanillaButton::PrevLayer: return m_ui->m_layerPrevBtn;
        case VanillaButton::NextLayer: return m_ui->m_layerNextBtn;
        // These two have no member; Node IDs names them.
        case VanillaButton::LockLayer:
            return typeinfo_cast<CCMenuItem*>(m_ui->getChildByIDRecursive("lock-layer-button"));
        case VanillaButton::AllLayers:
            return typeinfo_cast<CCMenuItem*>(m_ui->getChildByIDRecursive("all-layers-button"));
    }
    return nullptr;
}

bool carbon::EditorBridge::isShown(VanillaButton button) const {
    // The button's own visibility, which vanilla keeps up to date even though Carbon hides the
    // container it sits in.
    auto item = this->vanillaButton(button);
    return item && item->isVisible();
}

bool carbon::EditorBridge::isEnabled(VanillaButton button) const {
    auto item = this->vanillaButton(button);
    return item && item->isVisible() && item->isEnabled();
}

void carbon::EditorBridge::press(VanillaButton button) {
    if (!this->isEnabled(button)) return;
    this->vanillaButton(button)->activate();
}

void carbon::EditorBridge::openSettings() {
    m_ui->onSettings(nullptr);
}

void carbon::EditorBridge::openPauseMenu() {
    m_ui->onPause(nullptr);
}

void carbon::EditorBridge::saveAndPlay() {
    // Proven in Phase 0: a pause layer the player never sees does the saving and the scene switch.
    if (this->isPlaytesting()) return;
    auto pause = EditorPauseLayer::create(m_ui->m_editorLayer);
    if (!pause) {
        log::error("Save and Play: could not create the pause layer");
        return;
    }
    pause->setVisible(false);
    CCDirector::get()->getRunningScene()->addChild(pause);
    // If the scene never changes, take the invisible layer away again so it can't block input.
    pause->runAction(CCSequence::create(
        CCDelayTime::create(5.f),
        CallFuncExt::create([] { log::error("Save and Play: the level did not open"); }),
        CCRemoveSelf::create(),
        nullptr
    ));
    pause->onSaveAndPlay(nullptr);
}

std::vector<carbon::EditorBridge::BuildTab> carbon::EditorBridge::buildTabs() const {
    // m_createButtonBars holds one bar per build tab, custom tab included, and each bar's
    // m_buttonArray holds the tab's buttons across all its pages. Editor Tab API fills both the
    // same way, with EditButtonBar subclasses.
    std::vector<BuildTab> tabs;
    if (!m_ui->m_createButtonBars) return tabs;

    // The custom tab's own buttons (new, delete, move up, move down) are CreateMenuItems too, and
    // vanilla never sets their m_objectID, so it holds garbage. They are skipped by identity.
    auto controls = m_ui->m_customTabControls;

    for (auto bar : CCArrayExt<EditButtonBar*>(m_ui->m_createButtonBars)) {
        if (!bar || !bar->m_buttonArray) continue;

        BuildTab tab;
        tab.index = bar->m_tabIndex;
        tab.saved = bar == m_ui->m_customTabBar;
        for (auto item : CCArrayExt<CCObject*>(bar->m_buttonArray)) {
            if (controls && controls->containsObject(item)) continue;
            auto button = typeinfo_cast<CreateMenuItem*>(item);
            if (!button) continue;
            // Objects have positive IDs. Saved objects have negative ones: their keys in
            // GameManager's m_customObjectDict.
            int id = button->m_objectID;
            if (tab.saved ? id < 0 : id > 0) tab.objectIDs.push_back(id);
        }
        tabs.push_back(std::move(tab));
    }
    return tabs;
}

void carbon::EditorBridge::removeToolbarStrip() {
    m_ui->m_toolbarHeight = 0.f;
}
