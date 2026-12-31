#include "Theme.hpp"

using namespace geode::prelude;

namespace lk::ui {

CCLabelBMFont* label(std::string const& text, float capHeight, Color color, bool bold, float maxWidth) {
    auto node = CCLabelBMFont::create(text.c_str(), bold ? "lk-bold.fnt"_spr : "lk-medium.fnt"_spr);
    fitLabel(node, capHeight, maxWidth);
    node->setColor({color.r, color.g, color.b});
    return node;
}

MeshNode* panel(float w, float h, float radius) {
    auto node = MeshNode::create();
    Rect const r{0, 0, w, h};
    node->mesh.glow(r, radius, 14.f, rgba(kPink, 0.42f));
    node->mesh.roundRect(r, radius, rgba({18, 6, 17}), rgba({42, 14, 38}));
    // soft pink light falling from the top
    node->mesh.roundRect({4, h * .55f, w - 8, h * .45f - 4}, radius, rgba(kPink, 0.0f), rgba(kPink, 0.10f));
    node->mesh.border(r, radius, 1.6f, rgba(kMagenta, 0.85f), rgba(kPinkLight));
    node->setContentSize({w, h});
    return node;
}

MeshNode* card(float w, float h, float radius) {
    auto node = MeshNode::create();
    Rect const r{0, 0, w, h};
    node->mesh.roundRect(r, radius, rgba(kPlum, 0.92f), rgba(kPlumLight, 0.92f));
    node->mesh.border(r, radius, 0.9f, rgba(kPlumLine, 0.7f), rgba(kPinkLight, 0.35f));
    node->setContentSize({w, h});
    return node;
}

void paintButton(Mesh& mesh, float w, float h, bool primary) {
    Rect const r{0, 0, w, h};
    float const radius = std::min(h * .42f, 9.f);
    if (primary) {
        mesh.glow(r, radius, 4.f, rgba(kPink, 0.35f));
        mesh.roundRect(r, radius, rgba(kMagenta), rgba({255, 108, 192}));
        mesh.roundRect({2, h * .52f, w - 4, h * .40f}, radius, rgba(kWhite, 0.04f), rgba(kWhite, 0.34f));
        mesh.border(r, radius, 0.9f, rgba(kPinkLight, 0.6f), rgba(kPinkPale));
    } else {
        mesh.roundRect(r, radius, rgba({40, 16, 36}), rgba({64, 27, 57}));
        mesh.roundRect({2, h * .55f, w - 4, h * .36f}, radius, rgba(kWhite, 0.0f), rgba(kWhite, 0.07f));
        mesh.border(r, radius, 0.9f, rgba(kPlumLine), rgba(kPinkLight, 0.55f));
    }
}

namespace {

CCMenuItemSpriteExtra* clickable(CCNode* sprite, std::function<void()> onClick) {
    return CCMenuItemExt::createSpriteExtra(sprite, [onClick = std::move(onClick)](CCMenuItemSpriteExtra*) {
        if (onClick) onClick();
    });
}

// Switch with a knob that glides between states.
class SwitchFace : public CCNode {
public:
    bool m_on = false;

    static SwitchFace* create(bool on) {
        auto node = new SwitchFace();
        node->init();
        node->autorelease();
        node->m_on = on;
        node->m_at = on ? 1.f : 0.f;
        node->m_mesh = MeshNode::create();
        node->addChild(node->m_mesh);
        node->setContentSize({30, 16});
        node->paint();
        node->scheduleUpdate();
        return node;
    }

    void update(float dt) override {
        float const target = m_on ? 1.f : 0.f;
        if (std::abs(target - m_at) < 0.001f) return;
        m_at += (target - m_at) * (1.f - std::exp(-dt * 18.f));
        this->paint();
    }

private:
    float m_at = 0;
    MeshNode* m_mesh = nullptr;

    void paint() {
        auto& mesh = m_mesh->mesh;
        mesh.clear();
        Rect const r{0, 0, 30, 16};
        mesh.glow(r, 8, 4.f, rgba(kPink, 0.35f * m_at));
        mesh.roundRect(r, 8, mix(rgba({38, 16, 35}), rgba(kMagenta), m_at),
                       mix(rgba({58, 26, 52}), rgba(kPink), m_at));
        mesh.border(r, 8, 0.9f, rgba(kPlumLine), rgba(kPinkLight, 0.8f));
        Point const knob{8.f + 14.f * m_at, 8.f};
        mesh.circle(knob, 6.f, mix(rgba({196, 160, 188}), rgba(kWhite), m_at), 20);
    }
};

} // namespace

CCMenuItemSpriteExtra* button(std::string const& text, float w, float h, bool primary,
                              std::function<void()> onClick) {
    auto face = CCNode::create();
    face->setContentSize({w, h});
    auto mesh = MeshNode::create();
    paintButton(mesh->mesh, w, h, primary);
    face->addChild(mesh);
    auto caption = label(text, std::min(h * .36f, 7.5f), primary ? kWhite : kPinkPale, true, w - 8);
    caption->setPosition({w / 2, h / 2});
    face->addChild(caption);
    return clickable(face, std::move(onClick));
}

CCMenuItemSpriteExtra* closeButton(std::function<void()> onClick) {
    auto face = CCNode::create();
    face->setContentSize({22, 22});
    auto mesh = MeshNode::create();
    paintButton(mesh->mesh, 22, 22, true);
    face->addChild(mesh);
    auto x = label("×", 11.f);
    x->setPosition({11, 11});
    face->addChild(x);
    return clickable(face, std::move(onClick));
}

CCMenuItemSpriteExtra* swatch(Color color, float size, bool selected, std::function<void()> onClick) {
    auto face = MeshNode::create();
    face->setContentSize({size, size});
    Rect const r{0, 0, size, size};
    if (selected) face->mesh.glow(r, size * .3f, 4.f, rgba(kWhite, 0.55f));
    face->mesh.roundRect(r, size * .3f, rgba(color), lighten(rgba(color), .22f));
    face->mesh.border(r, size * .3f, selected ? 1.8f : 0.8f,
                      rgba(kWhite, selected ? 1.f : .25f), rgba(kWhite, selected ? 1.f : .45f));
    return clickable(face, std::move(onClick));
}

CCMenuItemSpriteExtra* toggle(bool value, std::function<void(bool)> onChange) {
    auto face = SwitchFace::create(value);
    return CCMenuItemExt::createSpriteExtra(face, [face, onChange = std::move(onChange)](CCMenuItemSpriteExtra*) {
        face->m_on = !face->m_on;
        if (onChange) onChange(face->m_on);
    });
}

Slider* Slider::create(float width, float min, float max, float step, float value, Callback onChange) {
    auto node = new Slider();
    if (node->init(width, min, max, step, value, std::move(onChange))) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

bool Slider::init(float width, float min, float max, float step, float value, Callback onChange) {
    if (!CCNode::init()) return false;
    m_width = width;
    m_min = min;
    m_max = max;
    m_step = step;
    m_value = std::clamp(value, min, max);
    m_onChange = std::move(onChange);
    m_mesh = MeshNode::create();
    this->addChild(m_mesh);
    this->setContentSize({width, 14});
    this->setAnchorPoint({0.5f, 0.5f});
    this->paint();
    return true;
}

void Slider::setTrack(std::function<RGBA(float)> track) {
    m_track = std::move(track);
    this->paint();
}

void Slider::paint() {
    auto& mesh = m_mesh->mesh;
    mesh.clear();
    float const t = m_max > m_min ? (m_value - m_min) / (m_max - m_min) : 0.f;
    Rect const groove{0, 4.5f, m_width, 5.f};
    if (m_track) {
        constexpr int kSlices = 24;
        for (int i = 0; i < kSlices; ++i) {
            float const a = i / float(kSlices), b = (i + 1) / float(kSlices);
            mesh.quad({a * m_width, 4.5f, m_track(a)}, {b * m_width, 4.5f, m_track(b)},
                      {b * m_width, 9.5f, m_track(b)}, {a * m_width, 9.5f, m_track(a)});
        }
    } else {
        mesh.roundRect(groove, 2.5f, rgba({20, 7, 18}), rgba({44, 18, 40}));
        mesh.roundRect({0, 4.5f, std::max(5.f, m_width * t), 5.f}, 2.5f, rgba(kMagenta), rgba(kPinkLight));
    }
    Point const thumb{m_width * t, 7.f};
    mesh.glow({thumb.x - 5, 2, 10, 10}, 5, 4.f, rgba(kPink, 0.55f));
    mesh.circle(thumb, 6.f, rgba(kWhite), 20);
    mesh.circle(thumb, 2.6f, rgba(kPink), 14);
}

void Slider::follow(CCTouch* touch) {
    float const x = this->convertToNodeSpace(touch->getLocation()).x;
    float value = m_min + std::clamp(x / m_width, 0.f, 1.f) * (m_max - m_min);
    if (m_step > 0) value = std::round(value / m_step) * m_step;
    value = std::clamp(value, m_min, m_max);
    if (value == m_value) return;
    m_value = value;
    this->paint();
    if (m_onChange) m_onChange(m_value);
}

void Slider::onEnter() {
    CCNode::onEnter();
    CCTouchDispatcher::get()->addTargetedDelegate(this, kCCMenuHandlerPriority, true);
}

void Slider::onExit() {
    CCTouchDispatcher::get()->removeDelegate(this);
    CCNode::onExit();
}

bool Slider::ccTouchBegan(CCTouch* touch, CCEvent*) {
    auto const p = this->convertToNodeSpace(touch->getLocation());
    if (p.x < -8 || p.x > m_width + 8 || p.y < -3 || p.y > 17) return false;
    this->follow(touch);
    return true;
}

void Slider::ccTouchMoved(CCTouch* touch, CCEvent*) {
    this->follow(touch);
}

} // namespace lk::ui
