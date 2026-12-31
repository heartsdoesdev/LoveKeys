#pragma once

// Keystroke rendering: a node that draws a Mesh, and a node that draws the whole visualizer.

#include "../core/Engine.hpp"

#include <Geode/cocos/include/cocos2d.h>

namespace lk {

class MeshNode : public cocos2d::CCNode {
public:
    Mesh mesh;
    static MeshNode* create();
    bool init() override;
    void draw() override;
};

class Visualizer : public cocos2d::CCNode {
public:
    static Visualizer* create();
    bool init() override;
    // Redraws from the current settings and animation state. Block centre is this node's origin.
    void redraw(Config const& config, Engine const& engine);

private:
    MeshNode* m_mesh = nullptr;
    std::vector<cocos2d::CCLabelBMFont*> m_labels;
    std::vector<TextItem> m_text;
};

// Sets a label's size from the wanted capital height, shrinking to fit maxWidth.
void fitLabel(cocos2d::CCLabelBMFont* label, float capHeight, float maxWidth);

} // namespace lk
