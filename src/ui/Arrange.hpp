#pragma once

#include "Theme.hpp"
#include <Geode/ui/Popup.hpp>

namespace lk::ui {

// Positioning and dragging. Full screen preview at real size: drag the whole
// visualizer, or switch to single keys and move them one at a time.
class Arrange : public geode::Popup {
public:
    static Arrange* create();
    void onEnter() override;
    void onExit() override;
    void keyDown(cocos2d::enumKeyCodes key, double timestamp) override;
    void update(float dt) override;
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;

private:
    bool setup();
    void buildBar();
    void cancel();

    Config m_before;          // restored by Cancel
    bool m_single = false;    // move one key instead of everything
    bool m_keep = false;
    bool m_rebuild = false;
    int m_dragKey = -1;       // index into Config::keys
    bool m_dragging = false;
    cocos2d::CCPoint m_grab;  // touch offset from the thing being dragged

    Visualizer* m_view = nullptr;
    MeshNode* m_guides = nullptr;
    cocos2d::CCNode* m_bar = nullptr;
};

} // namespace lk::ui
