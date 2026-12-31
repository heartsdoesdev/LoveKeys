#pragma once

#include "Theme.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <chrono>

namespace lk::ui {

// The LoveKeys settings window: tabs on the left, a live preview on the right.
class Menu : public geode::Popup {
public:
    static Menu* create();
    void onEnter() override;
    void onExit() override;
    void keyDown(cocos2d::enumKeyCodes key, double timestamp) override;
    void update(float dt) override;

private:
    enum class Tab { General, Keys, Colours, Font, Shape, Rainy, Counters, Particles, Position };

    bool setup();
    void buildTabs();
    void buildPage();
    void fitPreview();

    void pageGeneral();
    void pageKeys();
    void pageColours();
    void pageFont();
    void importFont();
    void pageShape();
    void pageRainy();
    void pageCounters();
    void openEditor();
    void pageParticles();
    void pagePosition();

    // Row helpers. `y` is measured up from the bottom of the page.
    void rowLabel(std::string const& text, float y);
    void rowToggle(std::string const& text, float y, bool& value);
    void rowSlider(std::string const& text, float y, float& value, float min, float max, float step,
                   std::string const& suffix = "", float shownScale = 1.f);
    void rowChoice(std::string const& text, float y, std::vector<std::string> const& options,
                   int selected, std::function<void(int)> pick);
    void add(cocos2d::CCNode* node, float x, float y);    // plain node
    void click(cocos2d::CCNode* item, float x, float y);  // menu item

    void toggleKey(int code);
    void refresh() { m_dirty = true; } // rebuild the page on the next frame

    Tab m_tab = Tab::General;
    bool m_dirty = false;
    int m_colorTarget = 0;
    int m_selectedKey = 0;
    int m_fontPage = 0;
    float m_hue = 0, m_sat = 0, m_val = 1;

    cocos2d::CCNode* m_root = nullptr;
    cocos2d::CCNode* m_tabs = nullptr;
    cocos2d::CCNode* m_page = nullptr;
    cocos2d::CCMenu* m_pageMenu = nullptr;
    Visualizer* m_preview = nullptr;
};

} // namespace lk::ui
