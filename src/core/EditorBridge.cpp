#include "core/EditorBridge.hpp"

#include "core/PropertyUndo.hpp"

#include <alphalaneous.editor-touch-api/API.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>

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

    // The EditorSFXManager action vanilla plays when Edit Object opens a popup.
    constexpr int kEditObjectSound = 107;

    // The Z layers vanilla's Edit Group popup offers (B5 to T4), and 0 for an object's default.
    constexpr std::array<int, 10> kZLayers{0, -5, -3, -1, 1, 3, 5, 7, 9, 11};

    bool contains(std::vector<int> const& values, int value) {
        return std::find(values.begin(), values.end(), value) != values.end();
    }

    // The highest channel vanilla keeps (GJSpriteColor's channels are clamped to 0 to 1101).
    constexpr int kMaxChannel = 1101;

    // The pulse trigger, which aims at a channel or at a group (m_pulseTargetType 0 or 1).
    constexpr int kPulseTrigger = 1006;
    constexpr int kPulseTargetsChannel = 0;
    // The color triggers that aim at a channel of their choice (the color trigger, and the old Col1
    // to Col4 triggers); EffectGameObject::getTargetColorIndex gives the channel.
    constexpr std::array<int, 5> kColorTriggers{899, 221, 717, 718, 743};

    carbon::ColorState readColor(GJSpriteColor const* color) {
        carbon::ColorState state;
        if (!color) return state;
        state.channel = color->m_colorID;
        state.hue = color->m_hsv.h;
        state.saturation = color->m_hsv.s;
        state.brightness = color->m_hsv.v;
        state.absoluteSaturation = color->m_hsv.absoluteSaturation;
        state.absoluteBrightness = color->m_hsv.absoluteBrightness;
        return state;
    }

    // A channel the player may pick for the color: vanilla's canChangeMainColor and
    // canChangeSecondaryColor test the same.
    bool canPickChannel(GJSpriteColor const* color) {
        return color && color->m_defaultColorID != 0;
    }

    bool canChangeColors(GameObject* object) {
        return (object->m_baseColor && object->canChangeMainColor()) || object->canChangeSecondaryColor();
    }

    // The object as a trigger (vanilla's EffectGameObject), or null. Only triggers have a channel
    // and a Control ID. Vanilla tells them apart by their class type (SetGroupIDLayer::
    // determineStartValues), which is cheap enough for every object of a large selection.
    EffectGameObject* triggerOf(GameObject* object) {
        if (object->m_classType != GameObjectClassType::Effect) return nullptr;
        return typeinfo_cast<EffectGameObject*>(object);
    }

    // The field behind each tick-box option, as vanilla's Extra popup writes it, or null when the
    // object has none (Single PTouch and Center Effect are triggers' only).
    bool* flagField(GameObject* object, carbon::ObjectFlag flag) {
        using carbon::ObjectFlag;
        switch (flag) {
            case ObjectFlag::DontFade: return &object->m_isDontFade;
            case ObjectFlag::DontEnter: return &object->m_isDontEnter;
            case ObjectFlag::NoTouch: return &object->m_isNoTouch;
            case ObjectFlag::Hide: return &object->m_isHide;
            case ObjectFlag::NoEffects: return &object->m_hasNoEffects;
            case ObjectFlag::HighDetail: return &object->m_isHighDetail;
            case ObjectFlag::NoGlow: return &object->m_hasNoGlow;
            case ObjectFlag::NoParticles: return &object->m_hasNoParticles;
            case ObjectFlag::NoAudioScale: return &object->m_hasNoAudioScale;
            case ObjectFlag::ScaleStick: return &object->m_isScaleStick;
            case ObjectFlag::GroupParent: return &object->m_hasGroupParent;
            case ObjectFlag::AreaParent: return &object->m_hasAreaParent;
            case ObjectFlag::DontBoostX: return &object->m_isDontBoostX;
            case ObjectFlag::DontBoostY: return &object->m_isDontBoostY;
            case ObjectFlag::Passable: return &object->m_isPassable;
            case ObjectFlag::NonStickX: return &object->m_isNonStickX;
            case ObjectFlag::NonStickY: return &object->m_isNonStickY;
            case ObjectFlag::ExtraSticky: return &object->m_isExtraSticky;
            case ObjectFlag::ExtendedCollision: return &object->m_hasExtendedCollision;
            case ObjectFlag::IceBlock: return &object->m_isIceBlock;
            case ObjectFlag::GripSlope: return &object->m_isGripSlope;
            case ObjectFlag::SinglePTouch:
                if (auto trigger = triggerOf(object)) return &trigger->m_isSinglePTouch;
                return nullptr;
            case ObjectFlag::CenterEffect:
                if (auto trigger = triggerOf(object)) return &trigger->m_hasCenterEffect;
                return nullptr;
            case ObjectFlag::Count: break;
        }
        return nullptr;
    }

    // Puts the object's own group list in the given order. It must already hold exactly those
    // groups, so only the order changes; which groups it is in always changes through vanilla.
    void reorderGroups(GameObject* object, std::vector<int> const& order) {
        if (!object->m_groups || static_cast<std::size_t>(object->m_groupCount) != order.size()) return;
        auto& groups = *object->m_groups;
        std::vector<int> current(groups.begin(), groups.begin() + order.size());
        if (current == order) return;
        auto sortedCurrent = current;
        auto sortedOrder = order;
        std::sort(sortedCurrent.begin(), sortedCurrent.end());
        std::sort(sortedOrder.begin(), sortedOrder.end());
        if (sortedCurrent != sortedOrder) return;
        for (std::size_t i = 0; i < order.size(); ++i) {
            groups[i] = static_cast<short>(order[i]);
        }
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
    // The stroke's own step, if it placed anything, for takeBackLastStroke.
    auto undo = m_ui->m_editorLayer->m_undoObjects;
    auto last = undo->count() > 0 ? undo->lastObject() : nullptr;
    m_lastStroke = last != marker ? last : nullptr;
    CC_SAFE_RELEASE(marker);
}

bool carbon::EditorBridge::takeBackLastStroke() {
    auto step = m_lastStroke;
    m_lastStroke = nullptr;
    auto layer = m_ui->m_editorLayer;
    auto undo = layer->m_undoObjects;
    // Only while nothing else happened since.
    if (!step || undo->count() == 0 || undo->lastObject() != step.data()) return false;
    layer->undoLastAction();
    // It was never meant to place anything, so redo doesn't bring it back.
    auto redo = layer->m_redoObjects;
    if (redo->count() > 0 && redo->lastObject() == step.data()) redo->removeLastObject();
    this->refreshAfterSelectionChange();
    return true;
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

std::vector<GameObject*> carbon::EditorBridge::selection() const {
    std::vector<GameObject*> result;
    if (m_ui->m_selectedObject) result.push_back(m_ui->m_selectedObject);
    for (auto object : CCArrayExt<GameObject*>(m_ui->m_selectedObjects)) {
        if (object && object != m_ui->m_selectedObject) result.push_back(object);
    }
    return result;
}

carbon::ObjectState carbon::EditorBridge::readState(GameObject* object) const {
    ObjectState state;
    auto layer = m_ui->m_editorLayer;
    for (int i = 0; i < object->m_groupCount; ++i) {
        int group = object->getGroupID(i);
        if (group <= 0) continue;
        state.groups.push_back(group);
        if (layer->isGroupParentOf(object, group)) state.parentGroups.push_back(group);
    }
    state.editorLayer = object->m_editorLayer;
    state.editorLayer2 = object->m_editorLayer2;
    state.zLayer = static_cast<int>(object->m_zLayer);
    state.zOrder = object->m_zOrder;
    if (auto trigger = triggerOf(object)) {
        if (object->canBeOrdered()) state.channel = trigger->m_channelValue;
        state.controlID = trigger->m_controlID;
    }
    state.enterChannel = object->m_enterChannel;
    state.material = object->m_objectMaterial;
    for (std::size_t i = 0; i < kObjectFlagCount; ++i) {
        auto field = flagField(object, static_cast<ObjectFlag>(i));
        state.flags[i] = field && *field;
    }
    for (auto part : {ColorPart::Base, ColorPart::Detail}) {
        auto color = this->spriteColor(object, part);
        if (!canPickChannel(color)) continue;
        (part == ColorPart::Base ? state.base : state.detail) = readColor(color);
    }
    return state;
}

GJSpriteColor* carbon::EditorBridge::spriteColor(GameObject* object, ColorPart part) const {
    // Vanilla's color popup asks this which of the object's colors is Base and which is Detail
    // (read from the 2.2091 binary). It reads the base color, which a few objects don't have.
    if (!object || !object->m_baseColor) return nullptr;
    return object->getRelativeSpriteColor(part == ColorPart::Base ? 1 : 2);
}

carbon::ObjectColor carbon::EditorBridge::colorFacts(GameObject* object, ColorPart part) const {
    auto color = this->spriteColor(object, part);
    if (!color) return {};
    return describeColor(readColor(color), color->m_defaultColorID, canPickChannel(color));
}

void carbon::EditorBridge::writeColor(GameObject* object, ColorPart part, ColorState const& from, ColorState const& to) {
    auto color = this->spriteColor(object, part);
    // An edit that leaves the color as it is doesn't make the editor refile the object either.
    if (!canPickChannel(color) || from == to) return;
    // What the color popup writes (read from the 2.2091 binary): updateSelected sets the channel,
    // hsvPopupClosed the HSV. The editor draws both from these fields every frame.
    if (from.channel != to.channel) color->m_colorID = std::clamp(to.channel, 0, kMaxChannel);
    if (!from.sameHSV(to)) {
        color->m_hsv = cocos2d::cchsv(to.hue, to.saturation, to.brightness, to.absoluteSaturation, to.absoluteBrightness);
    }
    object->updateHSVState();
    // updateSelected flags this, so the editor moves the object to the batch for its blending.
    object->m_updateParents = true;
}

void carbon::EditorBridge::editColor(std::vector<GameObject*> const& objects, ColorPart part, ColorChange const& change) {
    this->editObjects(objects, [this, part, &change](GameObject* object) {
        auto color = this->colorFacts(object, part);
        if (!color.changeable) return;
        this->writeColor(object, part, color.state, change(color));
    });
}

void carbon::EditorBridge::dragColor(ColorPart part, ColorChange const& change) {
    if (!m_dragging) return;
    for (auto& [object, before] : m_drag) {
        auto color = this->spriteColor(object.data(), part);
        if (!canPickChannel(color)) continue;
        // From the color before the drag, so each move replaces the last one.
        auto start = describeColor(before.color(part), color->m_defaultColorID, true);
        this->writeColor(object.data(), part, readColor(color), change(start));
    }
}

GJEffectManager* carbon::EditorBridge::levelColors() const {
    // The level's own channels, as its Edit Level colors set them and the level saves them. The
    // editor draws with a copy of them, which it makes again every frame.
    auto settings = m_ui->m_editorLayer->m_levelSettings;
    return settings ? settings->m_effectManager : nullptr;
}

namespace {
    // The level's channel, or null when the level never set it (getColorAction would make it).
    ColorAction* existingChannel(GJEffectManager* colors, int channel) {
        if (!colors || channel < 0) return nullptr;
        auto const& actions = colors->m_colorActionVector;
        if (static_cast<std::size_t>(channel) >= actions.size()) return nullptr;
        return actions[channel];
    }
}

bool carbon::EditorBridge::channelIs(int channel, ChannelColor const& color) const {
    auto colors = this->levelColors();
    if (!colors) return false;
    auto action = existingChannel(colors, channel);
    // One the level never set is GD's plain white (ColorAction::create).
    if (!action) return color == ChannelColor{};
    auto const& from = action->m_fromColor;
    return from.r == color.r && from.g == color.g && from.b == color.b
        && action->m_blending == color.blending
        && action->m_playerColor <= 0
        && action->m_copyID == 0
        && std::abs(action->m_fromOpacity - 1.f) < 0.001f;
}

bool carbon::EditorBridge::isChannelUnset(int channel) const {
    return this->channelIs(channel, ChannelColor{});
}

void carbon::EditorBridge::setChannel(int channel, ChannelColor const& color) {
    auto colors = this->levelColors();
    if (!colors) return;
    // getColorAction makes the channel when the level has none, as vanilla's channel list does
    // when it opens one (GJColorSetupLayer::onColor). ColorSelectPopup writes the color as
    // m_fromColor, and its player color toggles leave 0 for none.
    auto action = colors->getColorAction(channel);
    if (!action) return;
    bool blendingChanged = action->m_blending != color.blending;
    action->m_fromColor = cocos2d::ccc3(color.r, color.g, color.b);
    action->m_blending = color.blending;
    if (action->m_playerColor > 0) action->m_playerColor = 0;
    action->m_fromOpacity = 1.f;
    action->m_copyID = 0;
    action->m_copyHSV = cocos2d::cchsv(0.f, 1.f, 1.f, false, false);
    action->m_copyOpacity = false;
    if (!blendingChanged) return;

    // Blended and plain objects draw in different batches: the objects on the channel move.
    for (auto object : CCArrayExt<GameObject*>(m_ui->m_editorLayer->m_objects)) {
        if (!object) continue;
        bool onIt = (object->m_baseColor && object->m_baseColor->getColorMode() == channel)
            || (object->m_detailColor && object->m_detailColor->getColorMode() == channel);
        if (onIt) object->m_updateParents = true;
    }
}

unsigned carbon::EditorBridge::channelsInUse(int first, int last) const {
    unsigned used = 0;
    auto mark = [&](int channel) {
        if (channel >= first && channel <= last && channel - first < 32) used |= 1u << (channel - first);
    };
    for (auto object : CCArrayExt<GameObject*>(m_ui->m_editorLayer->m_objects)) {
        if (!object) continue;
        if (object->m_baseColor) mark(object->m_baseColor->getColorMode());
        if (object->m_detailColor) mark(object->m_detailColor->getColorMode());
        auto trigger = triggerOf(object);
        if (!trigger) continue;
        bool colorTrigger = object->m_isColorTrigger
            || std::find(kColorTriggers.begin(), kColorTriggers.end(), object->m_objectID) != kColorTriggers.end();
        if (colorTrigger) mark(trigger->getTargetColorIndex());
        if (object->m_objectID == kPulseTrigger && trigger->m_pulseTargetType == kPulseTargetsChannel) {
            mark(trigger->m_targetGroupID);
        }
        mark(trigger->m_copyColorID);
    }
    if (auto colors = this->levelColors()) {
        for (auto action : colors->m_colorActionVector) {
            if (action) mark(action->m_copyID);
        }
    }
    return used;
}

carbon::ObjectFacts carbon::EditorBridge::facts(GameObject* object) const {
    ObjectFacts facts;
    facts.objectID = object->m_objectID;
    facts.trigger = object->m_isTrigger;
    auto trigger = triggerOf(object);
    facts.orderable = trigger && object->canBeOrdered();
    facts.hasControlID = trigger != nullptr;
    facts.state = this->readState(object);
    // What vanilla's Edit Group popup shows: the object's own value, or its default when it has none.
    facts.zLayer = static_cast<int>(object->getObjectZLayer());
    facts.zOrder = object->getObjectZOrder();
    facts.zLayerFixed = object->m_zFixedZLayer;
    facts.base = this->colorFacts(object, ColorPart::Base);
    facts.detail = this->colorFacts(object, ColorPart::Detail);

    return facts;
}

carbon::EditorBridge::Range carbon::EditorBridge::range(ObjectValue value) {
    switch (value) {
        case ObjectValue::ZOrder: return {-9999, 9999};
        case ObjectValue::EditorLayer:
        case ObjectValue::EditorLayer2:
        case ObjectValue::Channel:
        case ObjectValue::EnterChannel:
        case ObjectValue::Material:
        case ObjectValue::ControlID:
            return {0, 9999};
    }
    return {0, 0};
}

void carbon::EditorBridge::addGroup(std::vector<GameObject*> const& objects, int group) {
    this->addGroups(objects, {group});
}

void carbon::EditorBridge::addGroups(std::vector<GameObject*> const& objects, std::vector<int> const& groups) {
    auto layer = m_ui->m_editorLayer;
    this->editObjects(objects, [layer, &groups](GameObject* object) {
        for (int group : groups) {
            if (group < kMinGroup || group > kMaxGroup) continue;
            // SetGroupIDLayer::addGroupID. The object refuses a group it is already in, or an 11th
            // one, and only a group it took goes into the level's group lists.
            if (object->addToGroup(group) == 1) layer->addToGroup(object, group, false);
        }
    });
}

void carbon::EditorBridge::removeGroup(std::vector<GameObject*> const& objects, int group) {
    auto layer = m_ui->m_editorLayer;
    this->editObjects(objects, [layer, group](GameObject* object) {
        if (!object->belongsToGroup(group)) return;
        // Vanilla's popup takes two clicks to remove a group the object is the parent of: the first
        // only takes the parent away (SetGroupIDLayer::callRemoveFromGroup). Both run here.
        if (layer->isGroupParentOf(object, group)) layer->removeGroupParent(object, group);
        object->removeFromGroup(group);
        layer->removeFromGroup(object, group);
    });
}

void carbon::EditorBridge::toggleGroupParent(GameObject* object, int group) {
    if (!object) return;
    auto layer = m_ui->m_editorLayer;
    this->editObjects({object}, [layer, group](GameObject* object) {
        if (!object->belongsToGroup(group)) return;
        // The first click on a parent's group in vanilla's popup takes the parent away. Its Add
        // Group Parent makes the object a parent and, pressed again, the first of the group's
        // parents (promoteGroupParent); both happen at once here.
        if (layer->isGroupParentOf(object, group)) {
            layer->removeGroupParent(object, group);
        }
        else {
            layer->setGroupParent(object, group);
            layer->promoteGroupParent(object, group);
        }
    });
}

void carbon::EditorBridge::setValue(std::vector<GameObject*> const& objects, ObjectValue value, int to) {
    auto [min, max] = range(value);
    int clamped = std::clamp(to, min, max);
    this->editObjects(objects, [this, value, clamped](GameObject* object) {
        this->writeValue(object, value, clamped);
    });
}

void carbon::EditorBridge::writeValue(GameObject* object, ObjectValue value, int to) {
    // Every one is a field write in vanilla too (read from the 2.2091 binary).
    switch (value) {
        // SetGroupIDLayer::updateEditorLayerID, updateEditorLayerID2 and updateZOrder.
        case ObjectValue::EditorLayer: object->m_editorLayer = static_cast<short>(to); break;
        case ObjectValue::EditorLayer2: object->m_editorLayer2 = static_cast<short>(to); break;
        case ObjectValue::ZOrder: object->m_zOrder = to; break;
        // SetGroupIDLayer::updateOrderChannel, which sets it only on triggers that can be ordered.
        case ObjectValue::Channel:
            if (auto trigger = triggerOf(object); trigger && object->canBeOrdered()) trigger->m_channelValue = to;
            break;
        // The Extra 2 popup's properties 343, 446 and 534 (SetupTriggerPopup::valueChanged).
        case ObjectValue::EnterChannel: object->m_enterChannel = static_cast<short>(to); break;
        case ObjectValue::Material: object->m_objectMaterial = static_cast<short>(to); break;
        case ObjectValue::ControlID:
            if (auto trigger = triggerOf(object)) trigger->m_controlID = to;
            break;
    }
}

void carbon::EditorBridge::setZLayer(std::vector<GameObject*> const& objects, int zLayer) {
    if (std::find(kZLayers.begin(), kZLayers.end(), zLayer) == kZLayers.end()) return;
    // SetGroupIDLayer::onZLayer, which leaves objects with a fixed Z layer alone.
    this->editObjects(objects, [zLayer](GameObject* object) {
        if (!object->m_zFixedZLayer) object->m_zLayer = static_cast<ZLayer>(zLayer);
    });
}

void carbon::EditorBridge::setFlag(std::vector<GameObject*> const& objects, ObjectFlag flag, bool on) {
    this->editObjects(objects, [this, flag, on](GameObject* object) {
        this->writeFlag(object, flag, on);
    });
}

void carbon::EditorBridge::writeFlag(GameObject* object, ObjectFlag flag, bool on) {
    auto field = flagField(object, flag);
    if (!field || *field == on) return;
    // SetupObjectOptionsPopup's toggles (read from the 2.2091 binary) only write the field, except
    // two that change where the object is filed: No Touch (onDisableObject) and Extended Collision
    // (onExtendedCollision) take it out of its section, change it and put it back.
    auto layer = m_ui->m_editorLayer;
    switch (flag) {
        case ObjectFlag::NoTouch:
            layer->removeObjectFromSection(object);
            *field = on;
            object->setType(object->m_savedObjectType);
            object->saveActiveColors();
            layer->addToSection(object);
            break;
        case ObjectFlag::ExtendedCollision:
            layer->removeObjectFromSection(object);
            *field = on;
            layer->addToSection(object);
            break;
        default:
            *field = on;
            break;
    }
}

void carbon::EditorBridge::beginDrag(std::vector<GameObject*> const& objects) {
    this->endDrag();
    m_dragging = true;
    for (auto object : objects) {
        if (object) m_drag.emplace_back(object, this->readState(object));
    }
}

void carbon::EditorBridge::dragValue(ObjectValue value, int offset) {
    if (!m_dragging) return;
    auto [min, max] = range(value);
    for (auto& [object, before] : m_drag) {
        int raw = 0;
        switch (value) {
            case ObjectValue::EditorLayer: raw = before.editorLayer; break;
            case ObjectValue::EditorLayer2: raw = before.editorLayer2; break;
            case ObjectValue::ZOrder: raw = before.zOrder; break;
            case ObjectValue::Channel: raw = before.channel; break;
            case ObjectValue::EnterChannel: raw = before.enterChannel; break;
            case ObjectValue::Material: raw = before.material; break;
            case ObjectValue::ControlID: raw = before.controlID; break;
        }
        // A drag starts from the Z order the object draws with, as the panel shows it, and back at
        // its start the object gets its own value again.
        int start = value == ObjectValue::ZOrder && raw == 0 ? object->m_defaultZOrder : raw;
        int to = offset == 0 ? raw : std::clamp(start + offset, min, max);
        this->writeValue(object.data(), value, to);
        object->m_updateParents = true;
    }
}

void carbon::EditorBridge::endDrag() {
    if (!m_dragging) return;
    m_dragging = false;
    std::vector<PropertyUndo::Change> changes;
    EditEffects effects;
    for (auto& [object, before] : m_drag) {
        auto after = this->readState(object.data());
        if (after == before) continue;
        effects.add(before, after);
        changes.push_back({object, std::move(before), std::move(after)});
    }
    m_drag.clear();
    this->record(std::move(changes), effects);
}

int carbon::EditorBridge::nextFreeGroup() const {
    // EditorUI::editGroup asks with nothing excluded when it opens the popup. The level's GroupID
    // Offset is where vanilla's search starts.
    std::unordered_set<int> exclude;
    return m_ui->m_editorLayer->getNextFreeGroupID(exclude);
}

int carbon::EditorBridge::groupIDOffset() const {
    auto settings = m_ui->m_editorLayer->m_levelSettings;
    return settings ? settings->m_nextFreeID : 0;
}

void carbon::EditorBridge::setGroupIDOffset(int offset) {
    // SetGroupIDLayer::valuePopupClosed keeps it in the level settings, 0 to 9999.
    if (auto settings = m_ui->m_editorLayer->m_levelSettings) {
        settings->m_nextFreeID = std::clamp(offset, 0, kMaxGroupIDOffset);
    }
}

void carbon::EditorBridge::EditEffects::add(ObjectState const& before, ObjectState const& after) {
    if (after.groups != before.groups || after.parentGroups != before.parentGroups) groups = true;
    if (after.channel != before.channel) channels = true;
}

void carbon::EditorBridge::editObjects(std::vector<GameObject*> const& objects, std::function<void(GameObject*)> const& change) {
    std::vector<PropertyUndo::Change> changes;
    EditEffects effects;
    for (auto object : objects) {
        if (!object) continue;
        auto before = this->readState(object);
        change(object);
        auto after = this->readState(object);
        if (after == before) continue;
        effects.add(before, after);
        // Vanilla's popup sets this on every object it edited, so the editor moves the object to the
        // node for its Z layer and order.
        object->m_updateParents = true;
        changes.push_back({object, std::move(before), std::move(after)});
    }
    this->record(std::move(changes), effects);
}

void carbon::EditorBridge::record(std::vector<PropertyUndo::Change> changes, EditEffects effects) {
    if (changes.empty()) return;
    // A new step clears the redo list, as vanilla's own steps do.
    m_ui->m_editorLayer->addToUndoList(PropertyUndo::create(std::move(changes)), false);
    this->finishPropertyEdit(effects);
    m_ui->updateButtons();
}

void carbon::EditorBridge::applyChange(GameObject* object, ObjectState const& from, ObjectState const& to) {
    auto layer = m_ui->m_editorLayer;

    // Groups the change takes away go the way removeGroup takes them, and groups it adds the way
    // addGroup adds them.
    for (int group : from.groups) {
        if (contains(to.groups, group) || !object->belongsToGroup(group)) continue;
        if (layer->isGroupParentOf(object, group)) layer->removeGroupParent(object, group);
        object->removeFromGroup(group);
        layer->removeFromGroup(object, group);
    }
    for (int group : to.groups) {
        if (contains(from.groups, group) || object->belongsToGroup(group)) continue;
        if (object->addToGroup(group) == 1) layer->addToGroup(object, group, false);
    }
    // Group parents the change sets or clears, also on the groups it gives back.
    for (int group : to.groups) {
        bool parent = contains(to.parentGroups, group);
        bool touched = !contains(from.groups, group) || contains(from.parentGroups, group) != parent;
        if (!touched || !object->belongsToGroup(group)) continue;
        if (parent == layer->isGroupParentOf(object, group)) continue;
        if (parent) layer->setGroupParent(object, group);
        else layer->removeGroupParent(object, group);
    }
    // A group taken away and given back lands at the end of the object's list. When the object
    // holds exactly the groups of `to` again, the list goes back to that order too.
    reorderGroups(object, to.groups);

    if (from.editorLayer != to.editorLayer) this->writeValue(object, ObjectValue::EditorLayer, to.editorLayer);
    if (from.editorLayer2 != to.editorLayer2) this->writeValue(object, ObjectValue::EditorLayer2, to.editorLayer2);
    if (from.zLayer != to.zLayer && !object->m_zFixedZLayer) object->m_zLayer = static_cast<ZLayer>(to.zLayer);
    if (from.zOrder != to.zOrder) this->writeValue(object, ObjectValue::ZOrder, to.zOrder);
    if (from.channel != to.channel) this->writeValue(object, ObjectValue::Channel, to.channel);
    if (from.enterChannel != to.enterChannel) this->writeValue(object, ObjectValue::EnterChannel, to.enterChannel);
    if (from.material != to.material) this->writeValue(object, ObjectValue::Material, to.material);
    if (from.controlID != to.controlID) this->writeValue(object, ObjectValue::ControlID, to.controlID);
    for (std::size_t i = 0; i < kObjectFlagCount; ++i) {
        if (from.flags[i] != to.flags[i]) this->writeFlag(object, static_cast<ObjectFlag>(i), to.flags[i]);
    }
    for (auto part : {ColorPart::Base, ColorPart::Detail}) {
        if (from.color(part) != to.color(part)) this->writeColor(object, part, from.color(part), to.color(part));
    }
    object->m_updateParents = true;
}

void carbon::EditorBridge::finishPropertyEdit(EditEffects effects) {
    // What vanilla's Edit Group popup runs when it closes (SetGroupIDLayer::onClose, read from the
    // 2.2091 binary), including its flag for a changed channel.
    auto layer = m_ui->m_editorLayer;
    m_ui->updateObjectInfoLabel();
    if (effects.groups) layer->resetToggledGroupsAndObjects();
    if (effects.channels) layer->m_spawnOrderObjectsChanged = true;
    layer->m_groupsChanged = true;
}

void carbon::EditorBridge::applyUndoStep(bool undo, CCArray* list) {
    if (!list || list->count() == 0) return;
    auto step = typeinfo_cast<PropertyUndo*>(list->lastObject());
    if (!step) return;

    EditEffects effects;
    for (auto const& change : step->changes()) {
        auto const& from = undo ? change.after : change.before;
        auto const& to = undo ? change.before : change.after;
        this->applyChange(change.object.data(), from, to);
        effects.add(from, to);
    }
    this->finishPropertyEdit(effects);
}

bool carbon::EditorBridge::canOpen(Popup popup) const {
    if (!this->hasSelection() || this->isPlaytesting()) return false;
    switch (popup) {
        // Vanilla dims these two buttons by the same checks; their handlers check again.
        case Popup::EditObject: return m_ui->editButtonUsable();
        case Popup::EditSpecial: return m_ui->editButton2Usable();
        // EditorUI::editObject opens the color popup only for objects whose colors can change.
        case Popup::Colors: {
            auto objects = this->selection();
            return std::any_of(objects.begin(), objects.end(), canChangeColors);
        }
        // This one needs only a selection.
        case Popup::LiveColors:
            return true;
    }
    return false;
}

void carbon::EditorBridge::notePopupOpened(int sound) {
    m_ui->m_editorLayer->m_buildStats.noteAction();
    EditorSFXManager::sharedState()->playAction(sound);
}

void carbon::EditorBridge::open(Popup popup) {
    if (!this->canOpen(popup)) return;

    // Vanilla's popups take the selection as vanilla keeps it: one object, or an array of several.
    auto object = m_ui->m_selectedObject;
    auto objects = m_ui->m_selectedObjects;
    auto press = [](CCMenuItem* button) {
        if (button) button->activate();
    };
    switch (popup) {
        // Vanilla's own buttons, so their handlers decide what opens. Vanilla never disables them,
        // it only dims them.
        case Popup::EditObject: press(m_ui->m_editObjectBtn); break;
        case Popup::EditSpecial: press(m_ui->m_editSpecialBtn); break;
        case Popup::LiveColors: press(m_ui->m_editHSVBtn); break;

        // What EditorUI::editObject runs for an object without settings of its own.
        case Popup::Colors: {
            this->notePopupOpened(kEditObjectSound);
            m_ui->closeLiveColorSelect();
            if (auto layer = CustomizeObjectLayer::create(object, objects)) layer->show();
            break;
        }
    }
}

void carbon::EditorBridge::openObjectSettings() {
    auto object = this->soleSelection();
    if (!object || this->isPlaytesting()) return;
    // A trigger's settings are behind Edit Object. Other objects with settings of their own have
    // them behind Edit Special, and for the rest Edit Object opens the color popup.
    auto first = object->m_isTrigger ? Popup::EditObject : Popup::EditSpecial;
    auto second = object->m_isTrigger ? Popup::EditSpecial : Popup::EditObject;
    if (this->canOpen(first)) this->open(first);
    else if (this->canOpen(second)) this->open(second);
}
