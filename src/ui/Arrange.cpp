#include "Arrange.hpp"
#include "Overlay.hpp"
#include "../Input.hpp"
#include "../Store.hpp"

using namespace geode::prelude;

namespace lk::ui {
namespace {
constexpr float kSnap = 6.f;
}

Arrange* Arrange::create() {
    auto popup = new Arrange();
    if (popup->setup()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool Arrange::setup() {
    auto const win = CCDirector::get()->getWinSize();
    if (!Popup::init(win.width, win.height)) return false;
    m_bgSprite->setVisible(false);
    m_closeBtn->setVisible(false);
    m_closeBtn->setPosition({-2000, -2000});
    m_noElasticity = true;
    m_before = store::config();

    m_guides = MeshNode::create();
    m_mainLayer->addChild(m_guides, 1);
    m_view = Visualizer::create();
    m_mainLayer->addChild(m_view, 2);
    m_bar = CCNode::create();
    m_mainLayer->addChild(m_bar, 10);

    this->buildBar();
    this->scheduleUpdate();
    this->update(0);
    return true;
}

void Arrange::buildBar() {
    m_bar->removeAllChildren();
    auto const win = CCDirector::get()->getWinSize();
    float const w = 370, h = 52, left = (win.width - w) / 2, bottom = win.height - h - 8;

    auto back = panel(w, h, 12);
    back->setPosition({left, bottom});
    m_bar->addChild(back);

    auto title = label(m_single ? "Drag any key to move it" : "Drag your keys anywhere", 6.f);
    title->setPosition({win.width / 2, bottom + h - 12});
    m_bar->addChild(title, 2);

    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_bar->addChild(menu, 3);
    float x = left + 8;
    auto place = [&](std::string const& text, float bw, bool primary, std::function<void()> fn) {
        auto item = button(text, bw, 20, primary, std::move(fn));
        item->setPosition({x + bw / 2, bottom + 16});
        menu->addChild(item);
        x += bw + 5;
    };
    place("All keys", 62, !m_single, [this] { m_single = false; m_rebuild = true; });
    place("One key", 62, m_single, [this] { m_single = true; m_rebuild = true; });
    x += 18;
    place("Reset", 58, false, [] { store::resetLayout(); });
    place("Cancel", 58, false, [this] { this->cancel(); });
    place("Save", 60, true, [this] {
        m_keep = true;
        store::save();
        this->onClose(nullptr);
    });
}

void Arrange::cancel() {
    m_keep = false;
    this->onClose(nullptr);
}

void Arrange::onEnter() {
    Popup::onEnter();
    overlay::setSuppressed(true);
}

void Arrange::onExit() {
    // Leaving any way other than Save puts the old layout back.
    if (!m_keep) {
        auto& now = store::config();
        now.posX = m_before.posX;
        now.posY = m_before.posY;
        now.keys = m_before.keys;
        store::save();
    }
    overlay::setSuppressed(false);
    Popup::onExit();
}

// Escape cancels; other keys are only for trying out the layout.
void Arrange::keyDown(enumKeyCodes key, double timestamp) {
    if (key == KEY_Escape) FLAlertLayer::keyDown(key, timestamp);
}

void Arrange::update(float) {
    if (m_rebuild) {
        m_rebuild = false;
        this->buildBar();
    }
    this->setOpacity(228); // show() fades to the stock dim, so hold ours

    auto const& c = store::config();
    auto const win = CCDirector::get()->getWinSize();
    CCPoint const centre{win.width * c.posX, win.height * c.posY};
    m_view->setPosition(centre);
    m_view->redraw(c, input::engine());

    auto& mesh = m_guides->mesh;
    mesh.clear();
    bool const midX = std::abs(c.posX - .5f) < .001f, midY = std::abs(c.posY - .5f) < .001f;
    RGBA const faint = rgba(kPinkLight, 0.14f), lit = rgba(kPink, 0.9f);
    mesh.roundRect({win.width / 2 - .5f, 0, 1, win.height}, 0, m_dragging && midX ? lit : faint);
    mesh.roundRect({0, win.height / 2 - .5f, win.width, 1}, 0, m_dragging && midY ? lit : faint);

    for (auto const& p : layoutKeys(c)) {
        Rect const r{centre.x + p.rect.x - 3, centre.y + p.rect.y - 3, p.rect.w + 6, p.rect.h + 6};
        bool const held = m_dragging && (!m_single || static_cast<int>(p.index) == m_dragKey);
        RGBA const line = rgba(kWhite, held ? 0.9f : 0.3f);
        mesh.border(r, p.rect.h * c.corner + 3, 0.8f, line, line);
    }
}

bool Arrange::ccTouchBegan(CCTouch* touch, CCEvent*) {
    auto& c = store::config();
    auto const win = CCDirector::get()->getWinSize();
    CCPoint const at = touch->getLocation();
    CCPoint const centre{win.width * c.posX, win.height * c.posY};
    auto const placed = layoutKeys(c);
    m_dragging = false;
    m_dragKey = -1;

    if (m_single) {
        for (auto const& p : placed) {
            if (!p.rect.contains(at.x - centre.x, at.y - centre.y)) continue;
            m_dragKey = static_cast<int>(p.index);
            m_dragging = true;
            auto const& key = c.keys[p.index];
            m_grab = ccp(key.offsetX - at.x, key.offsetY - at.y);
        }
    } else {
        Rect b = boundsOf(placed);
        Rect const hit{b.x - 12, b.y - 12, b.w + 24, b.h + 24};
        if (!placed.empty() && hit.contains(at.x - centre.x, at.y - centre.y)) {
            m_dragging = true;
            m_grab = centre - at;
        }
    }
    return true; // the screen always swallows touches
}

void Arrange::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (!m_dragging) return;
    auto& c = store::config();
    auto const win = CCDirector::get()->getWinSize();
    CCPoint const at = touch->getLocation();

    if (m_single) {
        if (m_dragKey < 0 || m_dragKey >= static_cast<int>(c.keys.size())) return;
        c.keys[m_dragKey].offsetX = std::clamp(at.x + m_grab.x, -600.f, 600.f);
        c.keys[m_dragKey].offsetY = std::clamp(at.y + m_grab.y, -600.f, 600.f);
        return;
    }
    CCPoint target = at + m_grab;
    if (std::abs(target.x - win.width / 2) < kSnap) target.x = win.width / 2;
    if (std::abs(target.y - win.height / 2) < kSnap) target.y = win.height / 2;
    c.posX = std::clamp(target.x / win.width, 0.f, 1.f);
    c.posY = std::clamp(target.y / win.height, 0.f, 1.f);
}

void Arrange::ccTouchEnded(CCTouch*, CCEvent*) { m_dragging = false; }
void Arrange::ccTouchCancelled(CCTouch*, CCEvent*) { m_dragging = false; }

} // namespace lk::ui
