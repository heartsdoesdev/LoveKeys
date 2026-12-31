#include "Nodes.hpp"
#include "../Fonts.hpp"

#include <Geode/loader/Mod.hpp>

using namespace geode::prelude;

namespace lk {

void fitLabel(CCLabelBMFont* label, float capHeight, float maxWidth) {
    // Fonts are built at size 96 (UHD), so a capital is about 16.8 points tall at scale 1.
    float scale = capHeight / 16.8f;
    float const width = label->getContentSize().width;
    if (maxWidth > 0 && width * scale > maxWidth) scale = maxWidth / width;
    label->setScale(scale);
}

MeshNode* MeshNode::create() {
    auto node = new MeshNode();
    if (node->init()) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

bool MeshNode::init() {
    if (!CCNode::init()) return false;
    this->setShaderProgram(CCShaderCache::sharedShaderCache()->programForKey(kCCShader_PositionColor));
    return true;
}

void MeshNode::draw() {
    if (mesh.verts.empty()) return;
    CC_NODE_DRAW_SETUP();
    ccGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_Color);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    auto const stride = static_cast<GLsizei>(sizeof(Vertex));
    glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, stride, &mesh.verts.front().x);
    glVertexAttribPointer(kCCVertexAttrib_Color, 4, GL_FLOAT, GL_FALSE, stride, &mesh.verts.front().color.r);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.verts.size()));
}

Visualizer* Visualizer::create() {
    auto node = new Visualizer();
    if (node->init()) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

bool Visualizer::init() {
    if (!CCNode::init()) return false;
    m_mesh = MeshNode::create();
    this->addChild(m_mesh, 0);
    return true;
}

namespace {

constexpr float kRenderCap = 64.f; // letters are rasterised at this capital height, in pixels

// A white texture whose transparency is the given alpha image.
geode::Ref<CCTexture2D> alphaTexture(std::vector<uint8_t> const& alpha, font::TextImage const& image) {
    std::vector<uint8_t> rgba(alpha.size() * 4, 255);
    for (size_t i = 0; i < alpha.size(); ++i) rgba[i * 4 + 3] = alpha[i];
    auto texture = new CCTexture2D();
    if (!texture->initWithData(rgba.data(), kCCTexture2DPixelFormat_RGBA8888, image.width, image.height,
                               CCSizeMake(image.width, image.height))) {
        texture->release();
        return nullptr;
    }
    geode::Ref<CCTexture2D> held = texture;
    texture->release();
    return held;
}

CCSprite* anchored(CCTexture2D* texture, CCPoint anchor) {
    if (!texture) return nullptr;
    auto sprite = CCSprite::createWithTexture(texture);
    if (sprite) sprite->setAnchorPoint(anchor);
    return sprite;
}

ccColor3B toCC(Color c) { return {c.r, c.g, c.b}; }

} // namespace

Visualizer::Art const& Visualizer::art(Config const& config, std::string const& text) {
    if (m_art.size() > 300) m_art.clear(); // a long session of click counts
    auto [it, fresh] = m_art.try_emplace(text);
    if (!fresh) return it->second;

    auto face = fonts::face(config.font);
    auto const spare = fonts::fallback();
    if (!face) face = spare;
    if (!face) return it->second;
    float const outlinePx = config.outline > 0 ? 2.f + config.outline * 9.f : 0.f;
    auto const image = font::render(text, *face, spare.get(), kRenderCap, outlinePx);
    if (image.width <= 0) return it->second;
    it->second.anchor = CCPoint(image.centreX / image.width, 1.f - image.centreY / image.height);
    it->second.inkWidth = static_cast<float>(image.inkWidth);
    it->second.fill = alphaTexture(image.fill, image);
    if (!image.outline.empty()) it->second.outline = alphaTexture(image.outline, image);
    return it->second;
}

void Visualizer::buildLetter(Letter& letter, Config const& config, std::string const& text) {
    if (letter.node) letter.node->removeFromParent();
    letter.node = CCNode::create();
    letter.fill = letter.outline = letter.shadow = nullptr;
    this->addChild(letter.node, 1);

    auto const offset = [](float cap) { return CCPoint{cap * 0.08f, -cap * 0.11f}; };

    if (!fonts::isGameFont(config.font)) {
        auto const& cached = this->art(config, text);
        if (cached.fill) {
            float const csf = CCDirector::get()->getContentScaleFactor();
            letter.cap = kRenderCap / csf;
            letter.width = cached.inkWidth / csf;
            auto add = [&](CCTexture2D* texture, int order, CCPoint at) -> CCSprite* {
                auto sprite = anchored(texture, cached.anchor);
                if (!sprite) return nullptr;
                sprite->setPosition(at);
                letter.node->addChild(sprite, order);
                return sprite;
            };
            if (config.shadow) {
                auto const& silhouette = cached.outline ? cached.outline : cached.fill;
                letter.shadow = add(silhouette, 0, offset(letter.cap));
            }
            if (cached.outline) letter.outline = add(cached.outline, 1, {0, 0});
            letter.fill = add(cached.fill, 2, {0, 0});
            return;
        }
    }

    // Geometry Dash's own font (which already has an outline), and the last resort.
    auto make = [&](int order, CCPoint at) {
        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setPosition(at);
        letter.node->addChild(label, order);
        return label;
    };
    auto fill = make(2, {0, 0});
    letter.cap = fill->getContentSize().height * 0.6f;
    letter.width = fill->getContentSize().width;
    letter.fill = fill;
    if (config.shadow) letter.shadow = make(0, offset(letter.cap));
}

void Visualizer::redraw(Config const& config, Engine const& engine) {
    engine.build(config, m_mesh->mesh, m_text);

    auto const style = fmt::format("{}|{}|{}", fonts::generation(), config.font, config.outline);
    if (style != m_artStyle) {
        m_art.clear();
        m_artStyle = style;
    }

    while (m_letters.size() < m_text.size()) m_letters.emplace_back();
    for (size_t i = 0; i < m_letters.size(); ++i) {
        auto& letter = m_letters[i];
        if (i >= m_text.size()) {
            if (letter.node) letter.node->setVisible(false);
            continue;
        }
        auto const& item = m_text[i];
        auto const key = fmt::format("{}|{}|{}", style, config.shadow, item.text);
        if (key != letter.key) {
            this->buildLetter(letter, config, item.text);
            letter.key = key;
        }

        float scale = item.height / letter.cap;
        if (item.maxWidth > 0 && letter.width * scale > item.maxWidth) scale = item.maxWidth / letter.width;
        letter.node->setVisible(true);
        letter.node->setScale(scale);
        letter.node->setPosition({item.centre.x, item.centre.y});

        auto const alpha = static_cast<GLubyte>(std::clamp(item.alpha, 0.f, 1.f) * 255);
        auto paint = [](CCRGBAProtocol* part, ccColor3B color, GLubyte opacity) {
            if (!part) return;
            part->setColor(color);
            part->setOpacity(opacity);
        };
        paint(letter.fill, toCC(config.textColor), alpha);
        paint(letter.outline, toCC(config.outlineColor), alpha);
        paint(letter.shadow, {0, 0, 0}, static_cast<GLubyte>(alpha * 0.55f));
    }
}

} // namespace lk
