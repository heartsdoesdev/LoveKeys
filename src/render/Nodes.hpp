#pragma once

// Keystroke rendering: a node that draws a Mesh, and a node that draws the whole visualizer.

#include "../core/Engine.hpp"

#include <Geode/cocos/include/cocos2d.h>
#include <Geode/utils/cocos.hpp>
#include <unordered_map>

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
    // Redraws from the current settings and animation state, in screen points from this node's origin.
    void redraw(Config const& config, Engine const& engine);

private:
    // Rasterised text, shared by every letter showing the same thing. Counters change
    // often but repeat the same few values, so each is only drawn once.
    struct Art {
        geode::Ref<cocos2d::CCTexture2D> fill, outline;
        cocos2d::CCPoint anchor;
        float inkWidth = 0;
    };
    Art const& art(Config const& config, std::string const& text);

    // One piece of text on screen: fill, optional outline and shadow.
    struct Letter {
        std::string key;               // what it was built from
        cocos2d::CCNode* node = nullptr;
        cocos2d::CCRGBAProtocol* fill = nullptr;
        cocos2d::CCRGBAProtocol* outline = nullptr;
        cocos2d::CCRGBAProtocol* shadow = nullptr;
        float cap = 1.f;               // capital height in the node's own units
        float width = 0.f;
    };
    void buildLetter(Letter& letter, Config const& config, std::string const& text);

    MeshNode* m_mesh = nullptr;
    std::unordered_map<std::string, Art> m_art;
    std::string m_artStyle; // the font settings m_art was made with
    std::vector<Letter> m_letters;
    std::vector<TextItem> m_text;
};

// Sets a label's size from the wanted capital height, shrinking to fit maxWidth.
void fitLabel(cocos2d::CCLabelBMFont* label, float capHeight, float maxWidth);

} // namespace lk
