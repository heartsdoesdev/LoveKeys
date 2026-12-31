#include "Overlay.hpp"
#include "../Input.hpp"
#include "../Store.hpp"
#include "../render/Nodes.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <chrono>

using namespace geode::prelude;

namespace lk::overlay {
namespace {

int s_suppressed = 0;

class Overlay : public CCNode {
    Visualizer* m_view = nullptr;
    std::chrono::steady_clock::time_point m_last = std::chrono::steady_clock::now();

public:
    static Overlay* create() {
        auto node = new Overlay();
        if (node->init()) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        m_view = Visualizer::create();
        this->addChild(m_view);
        this->scheduleUpdate();
        return true;
    }

    void update(float) override {
        // Real time, so speed hacks and slow motion do not change the animation.
        auto const now = std::chrono::steady_clock::now();
        double const dt = std::chrono::duration<double>(now - m_last).count();
        m_last = now;
        input::tick(dt);

        auto const& config = store::config();
        bool show = config.enabled && s_suppressed == 0;
        if (show && config.showIn != ShowIn::Everywhere) {
            bool const inLevel = PlayLayer::get() != nullptr;
            bool const inEditor = LevelEditorLayer::get() != nullptr;
            show = inLevel || (inEditor && config.showIn == ShowIn::LevelsAndEditor);
        }
        m_view->setVisible(show);
        if (!show) return;

        auto const win = CCDirector::get()->getWinSize();
        m_view->setPosition({win.width * config.posX, win.height * config.posY});
        m_view->redraw(config, input::engine());
    }
};

} // namespace

void ensure() {
    auto manager = OverlayManager::get();
    if (manager->getChildByID("visualizer"_spr)) return;
    auto node = Overlay::create();
    node->setID("visualizer"_spr);
    // Placed at the origin: the manager uses a layout, which only moves nodes that ask for it.
    node->setPosition({0, 0});
    manager->addChild(node, -10);
}

void setSuppressed(bool on) {
    s_suppressed = std::max(0, s_suppressed + (on ? 1 : -1));
}

} // namespace lk::overlay
