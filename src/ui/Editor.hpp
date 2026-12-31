#pragma once

// The layout editor: a canvas showing the game screen with the visualizer on it,
// and an inspector for exact values and saved layouts. All editing rules live in
// core/EditorModel.hpp; this file only draws and passes input along.

#include "Theme.hpp"
#include "../core/EditorModel.hpp"
#include "../core/View.hpp"

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <memory>

namespace lk::ui {

class Editor : public geode::Popup {
public:
    // onDone runs after the editor closes, so the menu can catch up.
    static Editor* create(std::function<void()> onDone = nullptr);
    void onEnter() override;
    void onExit() override;
    void onClose(cocos2d::CCObject* sender) override;
    void keyDown(cocos2d::enumKeyCodes key, double timestamp) override;
    void update(float dt) override;
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    // Mouse wheel. Its return type differs between game versions.
    using ScrollResult = decltype(std::declval<cocos2d::CCMouseDelegate&>().scrollWheel(0.f, 0.f));
    ScrollResult scrollWheel(float y, float x) override;

private:
    bool setup();
    void buildBackdrop();
    void buildBars();
    void buildInspector();
    void buildInspectPage();
    void buildPresetPage();
    void paintCanvas();
    void syncFields();
    void runDemo(float dt);
    void save(bool close);
    void leave();

    cocos2d::CCPoint local(cocos2d::CCTouch* touch) const;
    Point toLayout(cocos2d::CCPoint at) const;
    Mods mods() const;
    void refresh() { m_dirtyUi = true; }

    CCMenuItemSpriteExtra* add(cocos2d::CCNode* parent, cocos2d::CCMenu* menu, std::string const& text,
                                        float x, float y, float w, bool active, std::function<void()> fn);
    geode::TextInput* field(cocos2d::CCNode* parent, float x, float y, float w, char const* placeholder);

    std::unique_ptr<EditorModel> m_model;
    View m_view;
    Screen m_screen;
    Engine m_demo;
    std::function<void()> m_onDone;

    cocos2d::CCNode* m_world = nullptr;  // the mock level, in screen points scaled by the camera
    cocos2d::CCNode* m_keyLayer = nullptr; // the visualizer, scaled the same way
    Visualizer* m_keys = nullptr;
    MeshNode* m_under = nullptr;         // grid, in canvas points
    MeshNode* m_over = nullptr;          // outlines and guides, in canvas points
    cocos2d::CCNode* m_bars = nullptr;
    cocos2d::CCNode* m_inspector = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    cocos2d::CCLabelBMFont* m_zoomText = nullptr;
    cocos2d::CCLabelBMFont* m_title = nullptr; // what is selected
    CCMenuItemSpriteExtra* m_undo = nullptr;
    CCMenuItemSpriteExtra* m_redo = nullptr;
    geode::TextInput* m_x = nullptr;
    geode::TextInput* m_y = nullptr;
    geode::TextInput* m_gap = nullptr;
    geode::TextInput* m_name = nullptr;
    std::string m_shownX, m_shownY, m_shownGap, m_shownTitle, m_nameText, m_gapText;
    std::vector<int> m_shownSelection;

    bool m_dirtyUi = false;
    bool m_presetsTab = false;
    bool m_showGrid = false;
    bool m_panTool = false;
    bool m_demoOn = false;
    bool m_closing = false;
    int m_preset = -1;
    int m_presetPage = 0;
    int m_typing = 0;          // 1 = X, 2 = Y
    bool m_panning = false;    // a touch is moving the camera
    bool m_touching = false;
    bool m_middle = false;
    cocos2d::CCPoint m_last;
    double m_demoClock = 0;
    int m_demoStep = 0;
    int m_demoDown = 0;
};

} // namespace lk::ui
