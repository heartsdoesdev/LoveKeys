#include "Nodes.hpp"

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

void Visualizer::redraw(Config const& config, Engine const& engine) {
    engine.build(config, m_mesh->mesh, m_text);

    while (m_labels.size() < m_text.size()) {
        auto label = CCLabelBMFont::create(" ", "lk-bold.fnt"_spr);
        this->addChild(label, 1);
        m_labels.push_back(label);
    }
    for (size_t i = 0; i < m_labels.size(); ++i) {
        auto label = m_labels[i];
        label->setVisible(i < m_text.size());
        if (i >= m_text.size()) continue;
        auto const& item = m_text[i];
        if (item.text != label->getString()) label->setString(item.text.c_str());
        fitLabel(label, item.height, item.maxWidth);
        label->setPosition({item.centre.x, item.centre.y});
        label->setColor({config.textColor.r, config.textColor.g, config.textColor.b});
        label->setOpacity(static_cast<GLubyte>(item.alpha * 255));
    }
}

} // namespace lk
