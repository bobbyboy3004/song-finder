#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    // Same limits as the editor's own zoom buttons
    constexpr float MIN_ZOOM = .1f;
    constexpr float MAX_ZOOM = 10.f;
}

class $modify(ScrollZoomUI, EditorUI) {
    // y is positive when scrolling down
    bool scrollWheel(float y, float x) {
        // The camera follows the player during a playtest
        if (m_editorLayer->m_playbackMode == PlaybackMode::Playing) return true;

        // Shift + scroll still moves left and right
        if (CCKeyboardDispatcher::get()->getShiftKeyPressed()) {
            return EditorUI::scrollWheel(y, x);
        }

        // The normal up and down movement is never called, so it's gone
        if (y != 0.f) this->zoomBy(y);
        return true;
    }

    void zoomBy(float amount) {
        auto mod = Mod::get();
        if (mod->getSettingValue<bool>("invert")) amount = -amount;
        amount *= static_cast<float>(mod->getSettingValue<double>("zoom-speed"));

        // Multiplying makes every step feel the same size at any zoom level
        auto layer = m_editorLayer->m_objectLayer;
        float const oldZoom = layer->getScale();
        float const factor = std::exp(std::clamp(-amount * .01f, -.7f, .7f));
        float const zoom = std::clamp(oldZoom * factor, MIN_ZOOM, MAX_ZOOM);
        if (zoom == oldZoom) return;

        if (!mod->getSettingValue<bool>("zoom-to-mouse")) {
            this->updateZoom(zoom);
            return;
        }

        // Keep whatever is under the mouse in the same place on screen
        auto const mouse = getMousePos();
        auto const target = layer->convertToNodeSpace(mouse);
        this->updateZoom(zoom);
        auto const moved = layer->convertToWorldSpace(target);
        layer->setPosition(layer->getPosition() + mouse - moved);

        this->constrainGameLayerPosition();
        this->updateSlider();
    }
};
