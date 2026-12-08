#include "core/EditorBridge.hpp"

#include "core/PropertyUndo.hpp"
#include "core/UnifiedColors.hpp"
#include "query/Query.hpp"

#include <alphalaneous.editor-touch-api/API.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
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

    // The Transform section shows rotations from -180 (left out) to 180 degrees. GD turns objects
    // clockwise for positive angles.
    double normalizeDegrees(double degrees) {
        double wrapped = std::fmod(degrees + 180.0, 360.0);
        if (wrapped <= 0.0) wrapped += 360.0;
        return wrapped - 180.0;
    }

    // A scale rounded to thousandths, as GD rounds it, so a change smaller than that is no change.
    long long scaleKey(float scale) {
        return std::llround(static_cast<double>(scale) * 1000.0);
    }

    // Objects share a rotation or scale for Center when they are this close, which covers every
    // pair the panel shows as one value (it rounds to hundredths of a degree and thousandths).
    constexpr double kSharedRotation = 0.01;
    constexpr double kSharedScale = 0.001;

    double clampScale(double scale) {
        return std::clamp(scale, carbon::EditorBridge::kMinScale, carbon::EditorBridge::kMaxScale);
    }

    // Moves closer than this, in level units, are no move.
    constexpr float kPositionEpsilon = 0.001f;

    bool samePoint(CCPoint a, CCPoint b) {
        return std::abs(a.x - b.x) < kPositionEpsilon && std::abs(a.y - b.y) < kPositionEpsilon;
    }

    // A point turned clockwise around the pivot, as vanilla's rotateObjects moves the objects it
    // turns as one.
    CCPoint turnedAround(CCPoint point, CCPoint pivot, double degrees) {
        double radians = -degrees * std::numbers::pi / 180.0;
        double cosA = std::cos(radians);
        double sinA = std::sin(radians);
        double dx = point.x - pivot.x;
        double dy = point.y - pivot.y;
        return {static_cast<float>(pivot.x + dx * cosA - dy * sinA), static_cast<float>(pivot.y + dx * sinA + dy * cosA)};
    }

    // The scale vanilla's scale control shows (GameObjectEditorState::loadValues): GD's own scale
    // over the object's pixel scale.
    float editorScale(float scale, float pixelScale) {
        return pixelScale != 0.f ? scale / pixelScale : scale;
    }

    // The highest editor layer the panel and the layer field accept.
    constexpr int kMaxEditorLayer = 9999;

    // The sender tag EditorUI::activateScaleControl takes for the uniform scale control.
    constexpr int kUniformScaleTag = 45;

    // Vanilla's grid counts its rows from the ground, 90 units up (EditorUI::getGridSnappedPos).
    constexpr float kGridOriginY = 90.f;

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

CCPoint carbon::EditorBridge::screenToTouch(CCPoint screenPoint) const {
    // The reverse of toScreen's rotation.
    float angle = m_ui->m_editorLayer->m_gameState.m_cameraAngle;
    if (angle == 0.f) return screenPoint;
    auto size = CCDirector::get()->getWinSize();
    CCPoint pivot{size.width / 2.f, size.height / 2.f};
    float radians = CC_DEGREES_TO_RADIANS(angle);
    float cosA = std::cos(radians);
    float sinA = std::sin(radians);
    auto offset = screenPoint - pivot;
    return {pivot.x + offset.x * cosA - offset.y * sinA, pivot.y + offset.x * sinA + offset.y * cosA};
}

CCPoint carbon::EditorBridge::screenToWorld(CCPoint screenPoint) const {
    // The reverse of toScreen: rotate into Editor Touch API's touch space, then into the level.
    return this->toWorld(this->screenToTouch(screenPoint));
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
    // The rotate control moves to the selection as vanilla's moves move it (moveObjectCall, read
    // from the 2.2091 binary): with the flag set, activateRotationControl puts it there again.
    if (this->hasSelection() && this->isShown(Control::Rotate)) {
        m_ui->m_canActivateControls = true;
        m_ui->activateRotationControl(nullptr);
    }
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
        case EditAction::SnapToGrid:
        case EditAction::SnapToHalfGrid:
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
        case EditAction::SnapToGrid: this->snapToGrid(false); break;
        case EditAction::SnapToHalfGrid: this->snapToGrid(true); break;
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
        // Vanilla has no action for these, so GD's keybinds have none either.
        case EditAction::SnapToGrid:
        case EditAction::SnapToHalfGrid:
            return "";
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

float carbon::EditorBridge::zoom() const {
    return m_ui->m_editorLayer->m_objectLayer->getScale();
}

std::optional<CCRect> carbon::EditorBridge::boundsOf(std::vector<GameObject*> const& objects) const {
    // Objects sit in batch nodes at the object layer's origin, so their boxes and positions are in
    // the level already (as getGroupCenter reads positions). An object without a picture still
    // counts with its position.
    std::optional<CCRect> bounds;
    auto grow = [&bounds](CCRect const& rect) {
        if (!bounds) {
            bounds = rect;
            return;
        }
        float minX = std::min(bounds->getMinX(), rect.getMinX());
        float minY = std::min(bounds->getMinY(), rect.getMinY());
        float maxX = std::max(bounds->getMaxX(), rect.getMaxX());
        float maxY = std::max(bounds->getMaxY(), rect.getMaxY());
        bounds = CCRect{minX, minY, maxX - minX, maxY - minY};
    };
    for (auto object : objects) {
        if (!object) continue;
        auto position = object->getPosition();
        grow({position.x, position.y, 0.f, 0.f});
        auto box = object->boundingBox();
        if (box.size.width > 0.f || box.size.height > 0.f) grow(box);
    }
    return bounds;
}

void carbon::EditorBridge::applyCamera(CCPoint levelPoint, float zoom, CCPoint touchPoint) {
    auto layer = m_ui->m_editorLayer->m_objectLayer;
    // Vanilla's zoom buttons go through updateZoom, which zooms around the screen's center and
    // scales its canvas controls to match.
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (std::abs(layer->getScale() - zoom) > 0.0001f) m_ui->updateZoom(zoom);
    this->pan(touchPoint - layer->convertToWorldSpace(levelPoint));
}

void carbon::EditorBridge::glideCamera(CCPoint levelPoint, float zoom, CCPoint screenPoint, float duration) {
    auto layer = m_ui->m_editorLayer->m_objectLayer;
    auto at = this->screenToTouch(screenPoint);
    CameraGlide glide;
    glide.at = at;
    glide.from = layer->convertToNodeSpace(at);
    glide.fromZoom = layer->getScale();
    // Where the camera ends once vanilla has kept it inside the level: go there, read it, and come
    // back, all before anything draws, so the glide heads for where it really stops.
    auto position = layer->getPosition();
    this->applyCamera(levelPoint, zoom, at);
    glide.to = layer->convertToNodeSpace(at);
    glide.toZoom = layer->getScale();
    if (duration <= 0.f) {
        m_glide.reset();
        return;
    }
    if (std::abs(glide.fromZoom - glide.toZoom) > 0.0001f) m_ui->updateZoom(glide.fromZoom);
    layer->setPosition(position);
    m_ui->updateSlider();
    glide.duration = duration;
    glide.position = layer->getPosition();
    glide.scale = layer->getScale();
    m_glide = glide;
}

void carbon::EditorBridge::updateCamera(float dt) {
    if (!m_glide) return;
    auto layer = m_ui->m_editorLayer->m_objectLayer;
    // The player moved or zoomed the camera, or a playtest started: the glide gives way.
    bool moved = layer->getPosition().getDistance(m_glide->position) > 0.01f
        || std::abs(layer->getScale() - m_glide->scale) > 0.0001f;
    if (moved || this->isPlaytesting()) {
        m_glide.reset();
        return;
    }
    m_glide->elapsed += dt;
    float t = std::min(1.f, m_glide->elapsed / m_glide->duration);
    // Quick at first, settling at the end; the zoom changes by the same factor each frame.
    float eased = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
    float zoom = std::exp(std::lerp(std::log(m_glide->fromZoom), std::log(m_glide->toZoom), eased));
    auto point = m_glide->from + (m_glide->to - m_glide->from) * eased;
    this->applyCamera(point, zoom, m_glide->at);
    if (t >= 1.f) {
        m_glide.reset();
        return;
    }
    m_glide->position = layer->getPosition();
    m_glide->scale = layer->getScale();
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

namespace {
    // The frame an editor window takes presses in (EditorWindowPopup::beginTouch, read from the
    // 2.2091 binary): its size at its scale around m_windowPosition, and this much more on every
    // side, for its resize corners.
    constexpr float kWindowTouchMargin = 6.f;

    // The editor's windows that are open: vanilla adds them to the running scene
    // (SetupTriggerPopup::show, with m_ZOrder 90 from EditorWindowPopup::show).
    std::vector<EditorWindowPopup*> openWindows(EditorUI* ui) {
        std::vector<EditorWindowPopup*> windows;
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || !scene->getChildren()) return windows;
        for (auto child : CCArrayExt<CCNode*>(scene->getChildren())) {
            auto window = typeinfo_cast<EditorWindowPopup*>(child);
            if (window && window->m_editorUI == ui) windows.push_back(window);
        }
        return windows;
    }
}

bool carbon::EditorBridge::isFrontmost() const {
    // GD sends keys only to the newest keyboard handler, and every popup adds one. The editor's
    // windows add one too, but pass keys on to the editor unless one of their own fields is
    // typing (EditorWindowPopup::keyDown and handleAction, read from the 2.2091 binary), so the
    // editor still has the keyboard while one is on top. A field typing anywhere shows as a text
    // input delegate, which InputRouter checks as well.
    auto handlers = CCKeyboardDispatcher::get()->m_pHandlers;
    if (!handlers || handlers->count() == 0) return false;
    auto top = static_cast<CCKeyboardHandler*>(handlers->lastObject());
    if (!top || !top->m_pDelegate) return false;
    if (top->m_pDelegate == static_cast<CCKeyboardDelegate*>(m_ui)) return true;
    auto window = typeinfo_cast<EditorWindowPopup*>(top->m_pDelegate);
    return window && window->m_editorUI == m_ui;
}

bool carbon::EditorBridge::isWindowOpen(EditorWindow window) const {
    auto windows = openWindows(m_ui);
    return std::any_of(windows.begin(), windows.end(), [window](EditorWindowPopup* open) {
        return open->m_windowID == static_cast<int>(window);
    });
}

void carbon::EditorBridge::toggleWindow(EditorWindow window) {
    m_ui->toggleWindow(static_cast<int>(window));
}

bool carbon::EditorBridge::isOverEditorWindow(CCPoint screenPoint) const {
    for (auto window : openWindows(m_ui)) {
        if (!window->isVisible()) continue;
        // Its frame is in the scene's points, as the touches it checks are.
        float width = window->m_windowWidth * window->m_windowScale;
        float height = window->m_windowHeight * window->m_windowScale;
        auto center = window->m_windowPosition;
        CCRect frame{
            center.x - width / 2.f - kWindowTouchMargin,
            center.y - height / 2.f - kWindowTouchMargin,
            width + 2.f * kWindowTouchMargin,
            height + 2.f * kWindowTouchMargin,
        };
        if (frame.containsPoint(screenPoint)) return true;
    }
    return false;
}

bool carbon::EditorBridge::objectLayerHasChild(std::string_view id) const {
    auto layer = m_ui->m_editorLayer ? m_ui->m_editorLayer->m_objectLayer : nullptr;
    return layer && layer->getChildByID(id);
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

int carbon::EditorBridge::currentLayer() const {
    return m_ui->m_editorLayer->m_currentLayer;
}

void carbon::EditorBridge::goToLayer(int layer) {
    if (this->isPlaytesting()) return;
    // What onGroupUp and onGoToBaseLayer do (read from the 2.2091 binary): set the layer, then
    // refresh the layer label, which also refreshes what the layer shows.
    m_ui->m_editorLayer->m_currentLayer = static_cast<short>(std::clamp(layer, 0, kMaxEditorLayer));
    m_ui->updateGroupIDLabel();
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
    auto placement = this->readPlacement(object);
    facts.rotation = static_cast<float>(normalizeDegrees(placement.rotationX));
    facts.scaleX = placement.scaleX;
    facts.scaleY = placement.scaleY;
    return facts;
}

void carbon::EditorBridge::readQueryFacts(GameObject* object, unsigned needs, query::Object& facts) const {
    // The same values the panel shows, read the same way (readState, facts, readPlacement).
    facts = query::Object{};
    facts.id = object->m_objectID;
    if (needs & query::NeedTransform) {
        auto placement = this->readPlacement(object);
        facts.x = placement.position.x;
        facts.y = placement.position.y;
        facts.rotation = normalizeDegrees(placement.rotationX);
        facts.scaleX = placement.scaleX;
        facts.scaleY = placement.scaleY;
    }
    if (needs & query::NeedGroups) {
        int count = 0;
        for (int i = 0; i < object->m_groupCount && count < static_cast<int>(facts.groups.size()); ++i) {
            int group = object->getGroupID(i);
            if (group > 0) facts.groups[count++] = group;
        }
        facts.groupCount = count;
    }
    if (needs & query::NeedColors) {
        for (auto part : {ColorPart::Base, ColorPart::Detail}) {
            auto color = this->colorFacts(object, part);
            auto& out = part == ColorPart::Base ? facts.base : facts.detail;
            out.present = color.changeable;
            if (!color.changeable) continue;
            out.channel = color.channel;
            out.isDefault = color.isDefault;
            // The sliders' values, as the panel reads them.
            auto sliders = unified::slidersOf(color.state);
            out.hue = sliders.hue;
            out.saturation = sliders.saturation;
            out.brightness = sliders.brightness;
            out.blending = this->channelBlends(color.channel);
        }
    }
    if (needs & query::NeedLayers) {
        facts.editorLayer = object->m_editorLayer;
        facts.editorLayer2 = object->m_editorLayer2;
        // What the panel shows: the object's own value, or its default when it has none.
        facts.zLayer = static_cast<int>(object->getObjectZLayer());
        facts.zOrder = object->getObjectZOrder();
    }
    if (needs & query::NeedFlow) {
        if (auto trigger = triggerOf(object)) {
            if (object->canBeOrdered()) facts.channel = trigger->m_channelValue;
            facts.controlID = trigger->m_controlID;
        }
        facts.enterChannel = object->m_enterChannel;
        facts.material = object->m_objectMaterial;
    }
    if (needs & query::NeedFlags) {
        for (std::size_t i = 0; i < kObjectFlagCount; ++i) {
            auto field = flagField(object, static_cast<ObjectFlag>(i));
            facts.flags[i] = field && *field;
        }
    }
}

carbon::EditorBridge::QueryRun carbon::EditorBridge::runQuery(query::Query const& query) const {
    QueryRun run;
    auto layer = m_ui->m_editorLayer;
    auto needs = query.needs();
    query::Object facts;
    for (auto object : CCArrayExt<GameObject*>(layer->m_objects)) {
        if (!object || !query.lists(object->m_objectID)) continue;
        this->readQueryFacts(object, needs, facts);
        if (!query.matches(facts)) continue;
        // What a marquee could select now. validGroup's own lock test skips the layer locking
        // switch isLayerLocked reads, so the locks are checked as isSelectable does.
        bool selectable = layer->validGroup(object, false)
            && !layer->isLayerLocked(object->m_editorLayer)
            && (object->m_editorLayer2 == 0 || !layer->isLayerLocked(object->m_editorLayer2))
            && m_ui->canSelectObject(object);
        if (selectable) run.matches.push_back(object);
        else ++run.elsewhere;
    }
    return run;
}

void carbon::EditorBridge::forEachLevelColor(std::function<void(ObjectColor const&)> const& visit) const {
    for (auto object : CCArrayExt<GameObject*>(m_ui->m_editorLayer->m_objects)) {
        if (!object) continue;
        for (auto part : {ColorPart::Base, ColorPart::Detail}) {
            auto color = this->colorFacts(object, part);
            if (color.changeable) visit(color);
        }
    }
}

ccColor3B carbon::EditorBridge::shownColor(ColorState const& state) const {
    // The editor's live colors, which it copies from the level every frame, player colors included.
    auto effects = m_ui->m_editorLayer->m_effectManager;
    auto color = effects ? effects->activeColorForIndex(state.channel) : ccColor3B{255, 255, 255};
    if (!state.hasHSV()) return color;
    return GameToolbox::transformColor(
        color, cocos2d::cchsv(state.hue, state.saturation, state.brightness, state.absoluteSaturation, state.absoluteBrightness)
    );
}

bool carbon::EditorBridge::channelBlends(int channel) const {
    auto action = existingChannel(this->levelColors(), channel);
    return action && action->m_blending;
}

void carbon::EditorBridge::setColor(std::vector<GameObject*> const& objects, bool detail, ColorState const& state) {
    this->editObjects(objects, [this, detail, &state](GameObject* object) {
        auto part = detail ? ColorPart::Detail : ColorPart::Base;
        // The panel shows an object whose only color is its Detail under Detail; a Base color goes there.
        if (!detail && !this->colorFacts(object, ColorPart::Base).changeable) part = ColorPart::Detail;
        auto color = this->colorFacts(object, part);
        if (!color.changeable) return;
        this->writeColor(object, part, color.state, state);
    });
}

carbon::EditorBridge::Placement carbon::EditorBridge::readPlacement(GameObject* object) const {
    Placement placement;
    placement.position = object->getPosition();
    placement.rotationX = object->getRotationX();
    placement.rotationY = object->getRotationY();
    placement.scaleX = editorScale(object->m_scaleX, object->m_pixelScaleX);
    placement.scaleY = editorScale(object->m_scaleY, object->m_pixelScaleY);
    return placement;
}

bool carbon::EditorBridge::samePlacement(Placement const& a, Placement const& b) {
    return samePoint(a.position, b.position)
        && a.rotationX == b.rotationX && a.rotationY == b.rotationY
        && scaleKey(a.scaleX) == scaleKey(b.scaleX) && scaleKey(a.scaleY) == scaleKey(b.scaleY);
}

void carbon::EditorBridge::applyPlacement(GameObject* object, Placement const& to) {
    auto now = this->readPlacement(object);
    // moveObject keeps the object inside the level and files it in the section for its new place.
    if (!samePoint(now.position, to.position)) m_ui->moveObject(object, to.position - now.position);
    if (now.rotationX != to.rotationX || now.rotationY != to.rotationY) {
        // What rotateObjects writes: one rotation, or both of a skewed object's.
        if (to.rotationX == to.rotationY) {
            object->setRotation(to.rotationX);
        }
        else {
            object->setRotationX(to.rotationX);
            object->setRotationY(to.rotationY);
            object->m_isDirty = true;
        }
    }
    // What scaleObjects writes (GameObject::updateCustomScaleX, which rounds to thousandths), with
    // the object's pixel scale.
    float pixelX = object->m_pixelScaleX != 0.f ? object->m_pixelScaleX : 1.f;
    float pixelY = object->m_pixelScaleY != 0.f ? object->m_pixelScaleY : 1.f;
    if (scaleKey(now.scaleX) != scaleKey(to.scaleX)) object->updateCustomScaleX(to.scaleX * pixelX);
    if (scaleKey(now.scaleY) != scaleKey(to.scaleY)) object->updateCustomScaleY(to.scaleY * pixelY);
}

std::vector<carbon::EditorBridge::Placement> carbon::EditorBridge::transformed(
    std::vector<Placement> const& from, TransformValue value, bool typed, double amount,
    TransformOptions options, CCPoint center, CCPoint pivot
) {
    auto to = from;
    if (from.empty()) return to;
    bool several = from.size() > 1;

    switch (value) {
        case TransformValue::X:
        case TransformValue::Y: {
            // The whole selection moves; a typed value is where its center lands.
            bool horizontal = value == TransformValue::X;
            double start = horizontal ? center.x : center.y;
            auto shift = static_cast<float>(typed ? amount - start : amount);
            for (auto& placement : to) (horizontal ? placement.position.x : placement.position.y) += shift;
            break;
        }

        case TransformValue::Rotation: {
            // Center turns the selection as one. A drag turns it by how far it moved, whatever the
            // objects' own rotations; a typed value needs one rotation they share, and otherwise
            // sets each object in place.
            double first = from.front().rotationX;
            bool shared = std::all_of(from.begin(), from.end(), [first](Placement const& placement) {
                return std::abs(normalizeDegrees(placement.rotationX - first)) < kSharedRotation;
            });
            bool asOne = several && options.pivot == Pivot::Center && (!typed || shared);
            for (std::size_t i = 0; i < from.size(); ++i) {
                double current = from[i].rotationX;
                // Kept from -180 to 180, which also keeps vanilla's own turns from cutting it to whole
                // degrees (rotateObjects does once a rotation passes 360).
                double target = normalizeDegrees(typed ? amount : current + amount);
                double turn = target - current;
                to[i].rotationX = static_cast<float>(target);
                to[i].rotationY = static_cast<float>(from[i].rotationY + turn);
                // Each turn differs from the others by whole turns only, so the shape holds.
                if (asOne) to[i].position = turnedAround(from[i].position, pivot, turn);
            }
            break;
        }

        case TransformValue::ScaleX:
        case TransformValue::ScaleY: {
            bool horizontal = value == TransformValue::ScaleX;
            auto primary = [horizontal](Placement const& placement) {
                return static_cast<double>(horizontal ? placement.scaleX : placement.scaleY);
            };
            double first = primary(from.front());
            bool shared = std::all_of(from.begin(), from.end(), [&](Placement const& placement) {
                return std::abs(primary(placement) - first) < kSharedScale;
            });

            // Center scales the selection as one, by one factor. A drag needs no shared scale: the
            // factor is how far it moved from their shared scale, or from their average one. A typed
            // value needs a shared scale, and otherwise sets each object in place.
            if (several && options.pivot == Pivot::Center && (!typed || shared)) {
                double reference = first;
                if (!shared) {
                    reference = 0.0;
                    for (auto const& placement : from) reference += primary(placement);
                    reference /= static_cast<double>(from.size());
                }
                double target = clampScale(typed ? amount : reference + amount);
                double factor = reference > 0.0 ? target / reference : 1.0;
                double other = options.lockScale ? factor : 1.0;
                double factorX = horizontal ? factor : other;
                double factorY = horizontal ? other : factor;
                for (std::size_t i = 0; i < from.size(); ++i) {
                    // Objects that shared the scale all get exactly the new one.
                    double scaled = shared ? target : clampScale(primary(from[i]) * factor);
                    if (horizontal) {
                        to[i].scaleX = static_cast<float>(scaled);
                        if (options.lockScale) to[i].scaleY = static_cast<float>(clampScale(from[i].scaleY * factor));
                    }
                    else {
                        to[i].scaleY = static_cast<float>(scaled);
                        if (options.lockScale) to[i].scaleX = static_cast<float>(clampScale(from[i].scaleX * factor));
                    }
                    // As vanilla's scaleObjects does: the distance to the pivot scales along the level's axes.
                    to[i].position = CCPoint{
                        static_cast<float>(pivot.x + (from[i].position.x - pivot.x) * factorX),
                        static_cast<float>(pivot.y + (from[i].position.y - pivot.y) * factorY),
                    };
                }
                break;
            }

            for (std::size_t i = 0; i < from.size(); ++i) {
                double start = primary(from[i]);
                double target = clampScale(typed ? amount : start + amount);
                double factor = start > 0.0 ? target / start : 1.0;
                // Locked, the other scale keeps its ratio to this one.
                if (horizontal) {
                    to[i].scaleX = static_cast<float>(target);
                    if (options.lockScale) to[i].scaleY = static_cast<float>(clampScale(from[i].scaleY * factor));
                }
                else {
                    to[i].scaleY = static_cast<float>(target);
                    if (options.lockScale) to[i].scaleX = static_cast<float>(clampScale(from[i].scaleX * factor));
                }
            }
            break;
        }
    }
    return to;
}

CCPoint carbon::EditorBridge::groupCenter(std::vector<GameObject*> const& objects, bool absolute) const {
    if (objects.empty()) return {0.f, 0.f};
    return m_ui->getGroupCenter(toArray(objects), absolute);
}

CCPoint carbon::EditorBridge::selectionCenter() const {
    return this->groupCenter(this->selection(), true);
}

void carbon::EditorBridge::finishTransform() {
    // What vanilla refreshes after its own moves and turns.
    this->refreshAfterSelectionChange();
}

void carbon::EditorBridge::setTransform(TransformValue value, double to, TransformOptions options) {
    if (this->isPlaytesting()) return;
    this->endTransformDrag();
    auto objects = this->selection();
    if (objects.empty()) return;

    std::vector<Placement> from;
    from.reserve(objects.size());
    for (auto object : objects) from.push_back(this->readPlacement(object));
    // Group parents only matter to Center's turns and scales, as in vanilla's controls.
    auto targets = transformed(from, value, true, to, options, this->groupCenter(objects, true), this->groupCenter(objects, false));
    bool changes = false;
    for (std::size_t i = 0; i < from.size() && !changes; ++i) changes = !samePlacement(from[i], targets[i]);
    if (!changes) return;

    // Vanilla's own step, taken from the selection before it changes. Its second argument leaves
    // the step out of the undo list when true (read from the 2.2091 binary), so false lists it, as
    // vanilla's own moves do.
    m_ui->createUndoObject(UndoCommand::Transform, false);
    for (std::size_t i = 0; i < objects.size(); ++i) this->applyPlacement(objects[i], targets[i]);
    m_ui->m_editorLayer->m_buildStats.noteAction();
    this->finishTransform();
}

void carbon::EditorBridge::beginTransformDrag() {
    this->endTransformDrag();
    auto objects = this->selection();
    if (objects.empty() || this->isPlaytesting()) return;

    TransformDrag drag;
    for (auto object : objects) drag.objects.emplace_back(object, this->readPlacement(object));
    // Made now, from where the objects start, and listed only if the drag changes something.
    drag.step = m_ui->createUndoObject(UndoCommand::Transform, true);
    drag.center = this->groupCenter(objects, true);
    drag.pivot = this->groupCenter(objects, false);
    m_transformDrag = std::move(drag);
}

void carbon::EditorBridge::dragTransform(TransformValue value, double offset, TransformOptions options) {
    if (!m_transformDrag) return;
    auto& drag = *m_transformDrag;
    std::vector<Placement> from;
    from.reserve(drag.objects.size());
    for (auto const& [object, start] : drag.objects) from.push_back(start);
    auto targets = transformed(from, value, false, offset, options, drag.center, drag.pivot);
    for (std::size_t i = 0; i < targets.size(); ++i) this->applyPlacement(drag.objects[i].first.data(), targets[i]);
    this->finishTransform();
}

void carbon::EditorBridge::endTransformDrag() {
    if (!m_transformDrag) return;
    auto drag = std::move(*m_transformDrag);
    m_transformDrag.reset();
    bool changed = std::any_of(drag.objects.begin(), drag.objects.end(), [this](auto const& entry) {
        return !samePlacement(this->readPlacement(entry.first.data()), entry.second);
    });
    if (!changed || !drag.step) return;
    // A new step clears the redo list, as vanilla's own do.
    m_ui->m_editorLayer->addToUndoList(drag.step.data(), false);
    m_ui->m_editorLayer->m_buildStats.noteAction();
    this->finishTransform();
}

void carbon::EditorBridge::dragMove(CCPoint offset) {
    if (!m_transformDrag) return;
    for (auto const& [object, start] : m_transformDrag->objects) {
        auto to = start;
        to.position = start.position + offset;
        this->applyPlacement(object.data(), to);
    }
    this->finishTransform();
}

bool carbon::EditorBridge::canRun(EditorTool tool) const {
    if (this->isPlaytesting()) return false;
    switch (tool) {
        // These work on everything, or on what is copied.
        case EditorTool::SelectAll:
        case EditorTool::SelectAllLeft:
        case EditorTool::SelectAllRight:
        case EditorTool::UnlockLayers:
        case EditorTool::ResetUnusedColors:
            return true;
        case EditorTool::PasteWithColor:
            return !GameManager::sharedState()->m_editorClipboard.empty();
        default:
            return this->hasSelection();
    }
}

void carbon::EditorBridge::run(EditorTool tool) {
    if (!this->canRun(tool)) return;
    auto layer = m_ui->m_editorLayer;
    switch (tool) {
        case EditorTool::Regroup: m_ui->dynamicGroupUpdate(true); break;
        case EditorTool::BuildHelper: m_ui->dynamicGroupUpdate(false); break;
        case EditorTool::CreateLoop: m_ui->createLoop(); break;
        case EditorTool::CreateGradient: m_ui->createGradientFromSelection(); break;
        case EditorTool::CreateExtras: m_ui->createRockBases(m_ui->getSelectedObjects()); break;
        case EditorTool::AlignX: m_ui->alignObjectsOnAxis(m_ui->getSelectedObjects(), false); break;
        case EditorTool::AlignY: m_ui->alignObjectsOnAxis(m_ui->getSelectedObjects(), true); break;
        case EditorTool::DistributeX: m_ui->alignObjects(m_ui->getSelectedObjects(), false); break;
        case EditorTool::DistributeY: m_ui->alignObjects(m_ui->getSelectedObjects(), true); break;
        case EditorTool::SelectAll: m_ui->selectAll(); break;
        case EditorTool::SelectAllLeft: m_ui->selectAllWithDirection(true); break;
        case EditorTool::SelectAllRight: m_ui->selectAllWithDirection(false); break;
        case EditorTool::NewGroupX: m_ui->assignNewGroups(false); break;
        case EditorTool::NewGroupY: m_ui->assignNewGroups(true); break;
        case EditorTool::CopyWithColor: m_ui->doCopyObjects(true); break;
        case EditorTool::PasteWithColor: m_ui->doPasteObjects(true); break;
        // The window clears every locked layer's bit and the count itself.
        case EditorTool::UnlockLayers:
            for (auto&& locked : layer->m_lockedLayers) locked = false;
            layer->m_lockedLayerCount = 0;
            break;
        case EditorTool::ResetUnusedColors: layer->resetUnusedColorChannels(); break;
        case EditorTool::UncheckPortals: m_ui->uncheckPortals(); break;
    }
    this->refreshAfterSelectionChange();
}

bool carbon::EditorBridge::isViewOptionOn(int tag) const {
    return m_ui->getViewButtonState(tag);
}

void carbon::EditorBridge::toggleViewOption(int tag) {
    m_ui->toggleViewOption(tag);
}

bool carbon::EditorBridge::isShown(Control control) const {
    CCNode* node = nullptr;
    switch (control) {
        case Control::Warp: node = m_ui->m_transformControl; break;
        case Control::Rotate: node = m_ui->m_rotationControl; break;
        case Control::Scale: node = m_ui->m_scaleControl; break;
    }
    return node && node->isVisible();
}

void carbon::EditorBridge::showControl(Control control) {
    if (this->isPlaytesting() || !this->hasSelection() || this->isShown(control)) return;
    // Vanilla's handlers for its Warp, Rotate and Scale buttons (read from the 2.2091 binary). Warp
    // closes the other two itself; Rotate and Scale close only the warp control.
    switch (control) {
        case Control::Warp:
            m_ui->activateTransformControl(nullptr);
            break;
        case Control::Rotate:
            this->hideControl(Control::Scale);
            m_ui->activateRotationControl(nullptr);
            break;
        case Control::Scale: {
            this->hideControl(Control::Rotate);
            // It reads the scale mode from its sender's tag, so it needs one. Vanilla's ShowScale
            // keybind hands it a plain node tagged 45, the uniform scale (46 is ShowScaleXY).
            auto sender = CCNode::create();
            sender->setTag(kUniformScaleTag);
            m_ui->activateScaleControl(sender);
            break;
        }
    }
}

void carbon::EditorBridge::hideControl(Control control) {
    if (!this->isShown(control)) return;
    switch (control) {
        case Control::Warp: m_ui->deactivateTransformControl(); break;
        case Control::Rotate: m_ui->deactivateRotationControl(); break;
        case Control::Scale: m_ui->deactivateScaleControl(); break;
    }
}

void carbon::EditorBridge::hideControls() {
    for (auto control : {Control::Warp, Control::Rotate, Control::Scale}) this->hideControl(control);
}

void carbon::EditorBridge::snapToGrid(bool half) {
    if (this->isPlaytesting()) return;
    auto objects = this->selection();
    if (objects.empty()) return;

    // The grid getGridSnappedPos snaps to: the grid layer's cells, with rows from the ground up.
    auto layer = m_ui->m_editorLayer;
    float cell = layer->m_drawGridLayer ? layer->m_drawGridLayer->m_gridSize : this->gridSize();
    if (cell <= 0.f) return;
    float step = cell / 2.f;
    float originY = std::fmod(kGridOriginY, cell);

    std::vector<std::pair<GameObject*, CCPoint>> moves;
    for (auto object : objects) {
        // Vanilla's free-move snap (EditorUI::ccTouchEnded): the object's point without its own
        // offset in a cell (offsetForKey, turned and flipped with it) snaps to the grid, and the
        // offset goes back on. applySpecialOffset flips that offset to the nearer side for the
        // objects that snap that way (isSpecialSnapObject). The bindings name its two points the
        // other way round: the first is the offset, the last the snapped point.
        auto offset = m_ui->getRelativeOffset(object);
        auto point = object->getPosition() - offset;
        CCPoint snapped = half
            ? CCPoint{std::round(point.x / step) * step, originY + std::round((point.y - originY) / step) * step}
            : m_ui->getGridSnappedPos(point);
        auto target = snapped + m_ui->applySpecialOffset(offset, object, snapped);
        auto move = target - object->getPosition();
        if (!samePoint(move, {0.f, 0.f})) moves.emplace_back(object, move);
    }
    if (moves.empty()) return;

    m_ui->createUndoObject(UndoCommand::Transform, false);
    for (auto const& [object, move] : moves) m_ui->moveObject(object, move);
    layer->m_buildStats.noteAction();
    this->finishTransform();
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
