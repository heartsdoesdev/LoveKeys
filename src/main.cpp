// LoveKeys: entry points into the menu, and keeping the overlay alive.

#include "Fonts.hpp"
#include "Input.hpp"
#include "Store.hpp"
#include "ui/Menu.hpp"
#include "ui/Overlay.hpp"

#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace {

// Round pink button with the Love Studios "L".
CCNode* logoButtonFace(float size) {
    auto face = CCNode::create();
    face->setContentSize({size, size});
    auto mesh = lk::MeshNode::create();
    lk::Rect const r{0, 0, size, size};
    mesh->mesh.glow(r, size / 2, size * .12f, lk::rgba(lk::ui::kPink, .5f));
    mesh->mesh.roundRect(r, size / 2, lk::rgba(lk::ui::kPlum), lk::rgba(lk::ui::kPlumLight));
    mesh->mesh.border(r, size / 2, size * .05f, lk::rgba(lk::ui::kMagenta), lk::rgba(lk::ui::kPinkLight));
    face->addChild(mesh);
    if (auto logo = CCSprite::create("lk-logo.png"_spr)) {
        logo->setScale(size * .68f / std::max(logo->getContentSize().height, 1.f));
        logo->setPosition({size / 2, size / 2});
        face->addChild(logo);
    }
    return face;
}

void addEntryButton(CCNode* layer, char const* menuID, float size) {
    auto menu = layer->getChildByID(menuID);
    if (!menu) return;
    auto button = CCMenuItemExt::createSpriteExtra(logoButtonFace(size), [](CCMenuItemSpriteExtra*) {
        if (auto popup = lk::ui::Menu::create()) popup->show();
    });
    button->setID("open-button"_spr);
    menu->addChild(button);
    menu->updateLayout();
}

} // namespace

struct LoveKeysMenuLayer : Modify<LoveKeysMenuLayer, MenuLayer> {
    bool init() {
        if (!MenuLayer::init()) return false;
        lk::fonts::invalidate(); // textures are rebuilt after the game reloads its graphics
        lk::overlay::ensure();
        addEntryButton(this, "bottom-menu", 40.f);
        return true;
    }
};

// Counters start over with each attempt, unless set otherwise.
struct LoveKeysPlayLayer : Modify<LoveKeysPlayLayer, PlayLayer> {
    void resetLevel() {
        PlayLayer::resetLevel();
        if (lk::store::config().counterReset == lk::CounterReset::Attempt) lk::input::engine().stats.reset();
    }
};

struct LoveKeysPauseLayer : Modify<LoveKeysPauseLayer, PauseLayer> {
    void customSetup() {
        PauseLayer::customSetup();
        addEntryButton(this, "right-button-menu", 32.f);
    }
};
