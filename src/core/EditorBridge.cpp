#include "core/EditorBridge.hpp"

#include <alphalaneous.editor-touch-api/API.hpp>

#include <algorithm>
#include <array>
#include <cmath>

using namespace geode::prelude;

namespace {
    // Vanilla's m_selectedMode values (confirmed in Phase 0): 1 delete, 2 build, 3 edit, 4 view.
    constexpr int kBuildMode = 2;
    constexpr int kEditMode = 3;

    // How many undo steps vanilla keeps (LevelEditorLayer::addToUndoList), by its larger-undo option.
    constexpr unsigned kUndoLimit = 200;
    constexpr unsigned kLargeUndoLimit = 1000;

    // getCreateBtn draws an object's button over GJ_button_0<bg>.png, for bg 1 to 6. Most use 4.
    constexpr int kButtonBackgrounds = 6;
    constexpr int kDefaultButtonBackground = 4;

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

    // The textures of the six button backgrounds, by bg - 1. Vanilla loaded them building its tabs.
    std::array<CCTexture2D*, kButtonBackgrounds> buttonBackgroundTextures() {
        std::array<CCTexture2D*, kButtonBackgrounds> textures{};
        auto cache = CCTextureCache::sharedTextureCache();
        for (int bg = 1; bg <= kButtonBackgrounds; ++bg) {
            textures[bg - 1] = cache->addImage(fmt::format("GJ_button_0{}.png", bg).c_str(), false);
        }
        return textures;
    }

    // The bg a build-tab button was made with, read back from its background's texture, since it
    // varies inside a tab. 0 if it isn't one of the six.
    int buttonBackground(CreateMenuItem* button, std::array<CCTexture2D*, kButtonBackgrounds> const& textures) {
        auto sprite = typeinfo_cast<ButtonSprite*>(button->getNormalImage());
        if (!sprite || !sprite->m_BGSprite || !sprite->m_BGSprite->_scale9Image) return 0;
        auto texture = sprite->m_BGSprite->_scale9Image->getTexture();
        for (int bg = 1; bg <= kButtonBackgrounds; ++bg) {
            if (texture && texture == textures[bg - 1]) return bg;
        }
        return 0;
    }

    // Takes a button vanilla just made back out of the list its maker filed it in, so vanilla
    // never walks Carbon's copies. It was added last.
    void unlist(CCArray* list, CCObject* button) {
        if (!list || !button) return;
        if (list->lastObject() == button) list->removeLastObject();
        else list->removeObject(button);
    }
}

carbon::EditorBridge::EditorBridge(EditorUI* ui) : m_ui(ui) {}

carbon::EditorBridge::~EditorBridge() {
    CC_SAFE_RELEASE(m_strokeMarker);
}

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

CCPoint carbon::EditorBridge::screenToWorld(CCPoint screenPoint) const {
    // The reverse of toScreen: rotate into Editor Touch API's touch space, then into the level.
    float angle = m_ui->m_editorLayer->m_gameState.m_cameraAngle;
    if (angle != 0.f) {
        auto size = CCDirector::get()->getWinSize();
        CCPoint pivot{size.width / 2.f, size.height / 2.f};
        float radians = CC_DEGREES_TO_RADIANS(angle);
        float cosA = std::cos(radians);
        float sinA = std::sin(radians);
        auto offset = screenPoint - pivot;
        screenPoint = CCPoint{pivot.x + offset.x * cosA - offset.y * sinA, pivot.y + offset.x * sinA + offset.y * cosA};
    }
    return this->toWorld(screenPoint);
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

int carbon::EditorBridge::armedObjectID() const {
    return m_ui->m_selectedMode == kBuildMode ? m_ui->m_selectedObjectIndex : 0;
}

void carbon::EditorBridge::arm(int objectID) {
    if (objectID == 0) return this->disarm();
    // Proven in Phase 0. toggleMode leaves the build object alone, so it is set afterwards.
    if (m_ui->m_selectedMode != kBuildMode) m_ui->toggleMode(m_ui->m_buildModeBtn);
    m_ui->m_selectedObjectIndex = objectID;
}

void carbon::EditorBridge::disarm() {
    this->enterEditMode();
}

void carbon::EditorBridge::beginStroke() {
    // A stroke whose touch never ended (cancelled) is finished first.
    this->endStroke();
    auto undo = m_ui->m_editorLayer->m_undoObjects;
    m_strokeMarker = undo->count() > 0 ? undo->lastObject() : nullptr;
    CC_SAFE_RETAIN(m_strokeMarker);
    m_strokeActive = true;
}

bool carbon::EditorBridge::placeAt(CCPoint touchPoint) {
    // Vanilla's tap in Build mode: onCreate places the build object at the grid cell, unless the
    // same object is already there, and shows an alert when it can't (a locked layer, the object
    // limit). Alerts add themselves to the running scene.
    auto scene = CCDirector::get()->getRunningScene();
    unsigned children = scene ? scene->getChildrenCount() : 0;
    m_ui->clickOnPosition(touchPoint);
    return !scene || scene->getChildrenCount() == children;
}

void carbon::EditorBridge::endStroke() {
    if (!m_strokeActive) return;
    m_strokeActive = false;
    auto marker = m_strokeMarker;
    m_strokeMarker = nullptr;
    this->mergeStrokeUndo(marker);
    CC_SAFE_RELEASE(marker);
}

void carbon::EditorBridge::mergeStrokeUndo(CCObject* marker) {
    // Each placement records a New step with the object, after a Select step when something was
    // selected (onCreate), so a stroke would take many undos to take back. Its steps become one
    // Paste step holding every placed object, as vanilla's Paste records: undo removes them all.
    auto layer = m_ui->m_editorLayer;
    auto undo = layer->m_undoObjects;
    unsigned count = undo->count();
    unsigned start = 0;
    if (marker) {
        auto index = undo->indexOfObject(marker);
        if (index == CC_INVALID_INDEX) {
            // A full list drops its oldest steps, so every step left is from this stroke. Otherwise
            // something else took the marker away (an undo during the stroke): leave the list alone.
            unsigned limit = layer->m_increaseMaxUndoRedo ? kLargeUndoLimit : kUndoLimit;
            if (count < limit) return;
        }
        else {
            start = index + 1;
        }
    }
    if (start >= count) return;

    auto placed = CCArray::create();
    for (unsigned i = start; i < count; ++i) {
        auto step = static_cast<UndoObject*>(undo->objectAtIndex(i));
        if (step->m_command == UndoCommand::New && step->m_objectCopy && step->m_objectCopy->m_object) {
            placed->addObject(step->m_objectCopy->m_object);
        }
        // Anything but placing and its selection steps means something else happened: leave it.
        else if (step->m_command != UndoCommand::Select) {
            return;
        }
    }

    // A lone placement step is already one step.
    if (count - start == 1 && placed->count() == 1) return;

    while (undo->count() > start) {
        undo->removeLastObject();
    }
    // A stroke that placed nothing (every cell taken) leaves no step at all.
    if (placed->count() > 0) {
        layer->addToUndoList(UndoObject::createWithArray(placed, UndoCommand::Paste), false);
    }
}

float carbon::EditorBridge::gridSize() const {
    return m_ui->m_gridSize;
}

CCNode* carbon::EditorBridge::createObjectIcon(int objectID, int background) const {
    // Made by the functions vanilla makes its own build-tab buttons with, so icons match vanilla.
    CreateMenuItem* button = nullptr;
    if (objectID < 0) {
        auto text = GameManager::sharedState()->stringForCustomObject(objectID);
        if (text.empty()) return nullptr;
        button = m_ui->menuItemFromObjectString(text, objectID);
        unlist(m_ui->m_customObjectButtonArray, button);
    }
    else {
        button = m_ui->getCreateBtn(objectID, background > 0 ? background : kDefaultButtonBackground);
        unlist(m_ui->m_createButtonArray, button);
    }
    if (!button) return nullptr;

    // The button itself goes away at the end of the frame; its picture stays.
    auto icon = button->getNormalImage();
    if (!icon) return nullptr;
    icon->retain();
    icon->removeFromParentAndCleanup(false);
    icon->autorelease();
    return icon;
}

bool carbon::EditorBridge::isFrontmost() const {
    // GD sends keys only to the newest keyboard handler, and every popup adds one.
    auto handlers = CCKeyboardDispatcher::get()->m_pHandlers;
    if (!handlers || handlers->count() == 0) return false;
    auto top = static_cast<CCKeyboardHandler*>(handlers->lastObject());
    return top && top->m_pDelegate == static_cast<CCKeyboardDelegate*>(m_ui);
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
    auto backgrounds = buttonBackgroundTextures();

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
            if (tab.saved ? id < 0 : id > 0) {
                tab.objectIDs.push_back(id);
                tab.backgrounds.push_back(tab.saved ? 0 : buttonBackground(button, backgrounds));
            }
        }
        tabs.push_back(std::move(tab));
    }
    return tabs;
}

void carbon::EditorBridge::removeToolbarStrip() {
    m_ui->m_toolbarHeight = 0.f;
}
