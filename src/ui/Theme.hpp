#pragma once

// UI components in the Love Studios style: deep plum surfaces, glossy pink
// accents and white highlights, all drawn from meshes so they stay crisp.

#include "../render/Nodes.hpp"

#include <Geode/Geode.hpp>
#include <functional>

namespace lk::ui {

// Palette taken from the Love Studios logo.
constexpr Color kPink{255, 79, 176};
constexpr Color kPinkLight{255, 164, 214};
constexpr Color kPinkPale{255, 222, 240};
constexpr Color kMagenta{205, 34, 142};
constexpr Color kPlum{30, 11, 27};
constexpr Color kPlumLight{52, 21, 47};
constexpr Color kPlumLine{94, 40, 82};
constexpr Color kWhite{255, 255, 255};

cocos2d::CCLabelBMFont* label(std::string const& text, float capHeight, Color color = kWhite,
                              bool bold = true, float maxWidth = 0);

// Surfaces. Their origin is the bottom-left corner.
MeshNode* panel(float w, float h, float radius);  // window background with glow
MeshNode* card(float w, float h, float radius);   // inner section
void paintButton(Mesh& mesh, float w, float h, bool primary);

CCMenuItemSpriteExtra* button(std::string const& text, float w, float h, bool primary,
                              std::function<void()> onClick);
CCMenuItemSpriteExtra* closeButton(std::function<void()> onClick);
CCMenuItemSpriteExtra* swatch(Color color, float size, bool selected, std::function<void()> onClick);
CCMenuItemSpriteExtra* toggle(bool value, std::function<void(bool)> onChange);

class Slider : public cocos2d::CCNode, public cocos2d::CCTouchDelegate {
public:
    using Callback = std::function<void(float)>;
    static Slider* create(float width, float min, float max, float step, float value, Callback onChange);
    bool init(float width, float min, float max, float step, float value, Callback onChange);
    // Optional hue / gradient track: colour at t in 0..1.
    void setTrack(std::function<RGBA(float)> track);
    void repaint() { this->paint(); }

    void onEnter() override;
    void onExit() override;
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;

private:
    void follow(cocos2d::CCTouch* touch);
    void paint();

    float m_width = 0, m_min = 0, m_max = 1, m_step = 0, m_value = 0;
    MeshNode* m_mesh = nullptr;
    Callback m_onChange;
    std::function<RGBA(float)> m_track;
};

} // namespace lk::ui
