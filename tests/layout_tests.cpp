// Tests for positioning, editing and CPS counting. No game needed.
//   g++ -std=c++23 -Wall -Wextra -fsanitize=address,undefined tests/layout_tests.cpp -o /tmp/l && /tmp/l

#include "../src/core/EditorModel.hpp"
#include "../src/core/Engine.hpp"
#include "../src/core/Presets.hpp"
#include "../src/core/View.hpp"

#include <cstdio>
#include <limits>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

using namespace lk;

static bool near_(float a, float b, float tol = 0.05f) { return std::abs(a - b) <= tol; }
static Element get(std::vector<Element> const& v, int id) {
    for (auto const& e : v) if (e.id == id) return e;
    std::printf("FAIL: element %d missing\n", id);
    ++failures;
    return {};
}
static bool onScreen(Rect r, Screen s) {
    return r.x >= -.05f && r.y >= -.05f && r.right() <= s.w + .05f && r.top() <= s.h + .05f;
}
static bool overlap(Rect a, Rect b) {
    return a.x < b.right() - .05f && b.x < a.right() - .05f && a.y < b.top() - .05f && b.y < a.top() - .05f;
}

constexpr Screen kWide{569, 320};   // 16:9
constexpr Screen kSquare{427, 320}; // 4:3
constexpr Screen kUltra{747, 320};  // 21:9
constexpr int Z = 0x5A, X = 0x58, SPACE = 0x20;

static Config plain() { // keys only, no counters: easier arithmetic
    Config c = defaultConfig();
    c.totalCps = c.maxCps = c.clicks = false;
    return c;
}

static void placement() {
    // the automatic layout matches the old positioning exactly
    Config c = plain();
    auto items = place(c, kWide);
    auto old = layoutKeys(c);
    CHECK(items.size() == 3 && old.size() == 3);
    for (size_t i = 0; i < items.size() && i < old.size(); ++i) {
        CHECK(near_(items[i].rect.x, old[i].rect.x + kWide.w * c.posX));
        CHECK(near_(items[i].rect.y, old[i].rect.y + kWide.h * c.posY));
    }

    // counters are elements under the keys, none overlapping
    Config d = defaultConfig();
    items = place(d, kWide);
    CHECK(items.size() == 6);
    CHECK(get(items, kStatTotal).kind == ElementKind::TotalCps);
    CHECK(get(items, kStatTotal).rect.top() < get(items, Z).rect.y);
    for (size_t i = 0; i < items.size(); ++i)
        for (size_t j = i + 1; j < items.size(); ++j) CHECK(!overlap(items[i].rect, items[j].rect));
    // rain falling: counters go above so trails do not run through them
    d.rainDirection = RainDirection::Fall;
    CHECK(get(place(d, kWide), kStatTotal).rect.y > get(place(d, kWide), Z).rect.top());

    // nothing is ever off screen, whatever the settings or aspect ratio
    for (Screen s : {kWide, kSquare, kUltra}) {
        for (float px : {0.f, .5f, 1.f}) {
            for (float py : {0.f, .5f, 1.f}) {
                Config k = defaultConfig();
                k.posX = px;
                k.posY = py;
                k.keySize = 70;
                for (auto const& e : place(k, s)) CHECK(onScreen(e.rect, s));
                k.customLayout = true;
                k.placements = {{Z, px, py, -50, 50, 0}, {X, px, py, 0, 0, 3}, {SPACE, px, py, 90, -90, 3}};
                for (auto const& e : place(k, s)) CHECK(onScreen(e.rect, s));
            }
        }
    }

    // committing what is shown changes nothing on screen
    Config e = defaultConfig();
    e.posX = .3f;
    auto before = place(e, kWide);
    commit(e, before, kWide);
    CHECK(e.customLayout);
    auto after = place(e, kWide);
    CHECK(after.size() == before.size());
    for (auto const& b : before) {
        CHECK(near_(get(after, b.id).rect.x, b.rect.x));
        CHECK(near_(get(after, b.id).rect.y, b.rect.y));
    }

    // a group keeps its internal spacing on another aspect ratio and stays at the same relative spot
    auto other = place(e, kSquare);
    float const gapWide = get(before, X).rect.x - get(before, Z).rect.right();
    float const gapSquare = get(other, X).rect.x - get(other, Z).rect.right();
    CHECK(near_(gapWide, gapSquare));
    CHECK(near_(boundsOf(other).cx() / kSquare.w, boundsOf(before).cx() / kWide.w, .002f));

    // separate elements keep their relative position: a key near the right edge stays there
    Config f = plain();
    auto items2 = place(f, kWide);
    for (auto& it : items2) {
        it.group = 0;
        if (it.id == X) it.rect.x = kWide.w * .9f - it.rect.w / 2;
    }
    commit(f, items2, kWide);
    CHECK(near_(get(place(f, kUltra), X).rect.cx() / kUltra.w, .9f, .002f));
    CHECK(near_(get(place(f, kSquare), X).rect.cx() / kSquare.w, .9f, .002f));

    // turning a key off and on again brings it back to where it was
    f.keys[1].enabled = false;
    commit(f, place(f, kWide), kWide);
    f.keys[1].enabled = true;
    CHECK(near_(get(place(f, kWide), X).rect.cx() / kWide.w, .9f, .002f));

    // a key added later gets a free spot, not on top of another
    f.keys.push_back({'C'});
    auto added = place(f, kWide);
    for (auto const& it : added) if (it.id != 'C') CHECK(!overlap(it.rect, get(added, 'C').rect));

    // bad saved values are repaired
    Config bad = defaultConfig();
    bad.customLayout = true;
    bad.placements = {{Z, std::numeric_limits<float>::quiet_NaN(), 7, 1e9f, -1e9f, -4}, {Z, .2f, .2f}, {0, .1f, .1f}};
    sanitize(bad);
    CHECK(bad.placements.size() == 1);
    CHECK(bad.placements[0].ax == .5f && bad.placements[0].ay == 1.f);
    CHECK(bad.placements[0].dx == 100 && bad.placements[0].dy == -100 && bad.placements[0].group == 0);
}

static void snapping() {
    SnapOptions o;
    o.spacing = false;
    // screen centre
    auto s = snap({282.5f - 10, 50, 20, 20}, {}, kWide, o);
    CHECK(near_(272.5f + s.offset.x + 10, 284.5f));
    CHECK(!s.guides.empty() && s.guides[0].vertical && near_(s.guides[0].at, 284.5f));
    // screen edges
    s = snap({3, 300 - 2, 20, 20}, {}, kWide, o);
    CHECK(near_(s.offset.x, -3) && near_(s.offset.y, 2));
    // another element's edge and centre
    s = snap({102, 141, 20, 20}, {{100, 40, 40, 20}}, kWide, o);
    CHECK(near_(s.offset.x, -2) && near_(s.offset.y, 0));
    // too far: nothing happens
    s = snap({150, 120, 20, 20}, {{100, 40, 30, 20}}, kWide, o);
    CHECK(s.offset.x == 0 && s.offset.y == 0 && s.guides.empty());
    // grid, measured from the screen centre
    o.screen = o.elements = false;
    o.grid = 10;
    s = snap({286.f, 162, 20, 20}, {}, kWide, o);
    CHECK(near_(286 + s.offset.x, 284.5f) && near_(162 + s.offset.y, 160));
    // everything off
    o.grid = 0;
    s = snap({286, 162, 20, 20}, {}, kWide, o);
    CHECK(s.offset.x == 0 && s.offset.y == 0);
    // equal spacing: continue a row with the same gap, or sit evenly between two
    o = {};
    o.screen = false;
    s = snap({192, 101, 20, 20}, {{100, 100, 20, 20}, {132, 100, 20, 20}, }, kWide, o);
    CHECK(s.offset.x == 0); // too far from any matching gap
    s = snap({166, 101, 20, 20}, {{100, 100, 20, 20}, {132, 100, 20, 20}}, kWide, o);
    CHECK(near_(166 + s.offset.x, 164, .1f)); // 132+20+12
    s = snap({140, 101, 20, 20}, {{100, 100, 20, 20}, {200, 100, 20, 20}}, kWide, o);
    CHECK(s.offset.x == 0);
    s = snap({151, 101, 20, 20}, {{100, 100, 20, 20}, {200, 100, 20, 20}}, kWide, o);
    CHECK(near_(151 + s.offset.x, 150)); // gaps of 30 each side
}

static std::vector<Element> boxes(std::initializer_list<Rect> rs) {
    std::vector<Element> v;
    int id = 1;
    for (auto r : rs) v.push_back({id++, ElementKind::Key, 0, r, 0});
    return v;
}

static void arranging() {
    Units const all{{1}, {2}, {3}};
    auto v = boxes({{100, 100, 20, 20}, {150, 130, 40, 20}, {260, 90, 20, 30}});
    align(v, all, Align::Left, kWide);
    CHECK(v[0].rect.x == 100 && v[1].rect.x == 100 && v[2].rect.x == 100);
    align(v, all, Align::Bottom, kWide);
    CHECK(v[0].rect.y == 90 && v[1].rect.y == 90 && v[2].rect.y == 90);

    v = boxes({{100, 100, 20, 20}, {150, 130, 40, 20}, {260, 90, 20, 30}});
    align(v, all, Align::CentreY, kWide);
    CHECK(near_(v[0].rect.cy(), 120) && near_(v[1].rect.cy(), 120) && near_(v[2].rect.cy(), 120));
    distribute(v, all, Axis::Horizontal, kWide);
    CHECK(v[0].rect.x == 100 && v[2].rect.x == 260); // ends stay put
    CHECK(near_(v[1].rect.x - v[0].rect.right(), v[2].rect.x - v[1].rect.right()));
    setGap(v, all, Axis::Horizontal, 8, kWide);
    CHECK(near_(v[1].rect.x, 128) && near_(v[2].rect.x, 176));

    // a single unit is aligned to the screen, and a group moves as one
    v = boxes({{100, 100, 20, 20}, {124, 100, 20, 20}});
    align(v, {{1, 2}}, Align::CentreX, kWide);
    CHECK(near_(boundsOf(v).cx(), 284.5f) && near_(v[1].rect.x - v[0].rect.x, 24));
    align(v, {{1, 2}}, Align::Right, kWide);
    CHECK(near_(boundsOf(v).right(), kWide.w));

    // moving a block past an edge stops at the edge without squashing it
    v = boxes({{100, 100, 20, 20}, {124, 100, 20, 20}});
    auto moved = moveBy(v, {1, 2}, {-500, 5}, kWide);
    CHECK(near_(moved.x, -100) && near_(moved.y, 5));
    CHECK(near_(v[0].rect.x, 0) && near_(v[1].rect.x, 24));
}

static Point centre(EditorModel const& m, int id) {
    auto r = get(m.items(), id).rect;
    return {r.cx(), r.cy()};
}
static void drag(EditorModel& m, Point from, Point to, Mods mods = {}) {
    m.pointerDown(from, mods);
    for (int i = 1; i <= 8; ++i) {
        float const t = i / 8.f;
        m.pointerMove({from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t}, mods);
    }
    m.pointerUp();
}

static void editing() {
    Config c = defaultConfig();
    EditorModel m(c, kWide);
    m.snapping = false;

    // a click, or a tiny wobble, selects without moving or creating history
    Point z = centre(m, Z);
    m.pointerDown(z);
    m.pointerMove({z.x + 1, z.y});
    m.pointerUp();
    CHECK(!c.customLayout && !m.canUndo() && !m.dirty());
    CHECK(m.selection().size() == 6); // everything starts as one group

    // dragging in group mode moves the whole group exactly with the pointer
    Point const x = centre(m, X);
    drag(m, z, {z.x + 100, z.y + 50});
    CHECK(near_(centre(m, Z).x, z.x + 100) && near_(centre(m, Z).y, z.y + 50));
    CHECK(near_(centre(m, X).x, x.x + 100));
    CHECK(c.customLayout && m.dirty() && m.canUndo());

    // one gesture is one undo step
    CHECK(m.undo());
    CHECK(near_(centre(m, Z).x, z.x) && !c.customLayout && !m.canUndo() && m.canRedo());
    CHECK(m.redo());
    CHECK(near_(centre(m, Z).x, z.x + 100));

    // single mode moves one key and leaves the rest
    m.setGroupMode(false);
    z = centre(m, Z);
    Point const x2 = centre(m, X);
    drag(m, z, {z.x, z.y + 80});
    CHECK(near_(centre(m, Z).y, z.y + 80) && near_(centre(m, X).y, x2.y));
    CHECK(m.selection() == std::vector<int>{Z});

    // alt does the same while in group mode
    m.setGroupMode(true);
    Point const sp = centre(m, SPACE);
    drag(m, sp, {sp.x, sp.y + 40}, {false, false, true});
    CHECK(near_(centre(m, SPACE).y, sp.y + 40) && near_(centre(m, X).y, x2.y));

    // ctrl-click adds and removes; several selected move together keeping their spacing
    m.setGroupMode(false);
    m.pointerDown(centre(m, Z)); m.pointerUp();
    m.pointerDown(centre(m, X), {true}); m.pointerUp();
    CHECK(m.selection().size() == 2);
    m.pointerDown(centre(m, X), {true}); m.pointerUp();
    CHECK(m.selection() == std::vector<int>{Z});
    m.pointerDown(centre(m, X), {true}); m.pointerUp();
    Point const za = centre(m, Z), xa = centre(m, X);
    drag(m, xa, {xa.x + 30, xa.y + 10});
    CHECK(near_(centre(m, Z).x - za.x, 30) && near_(centre(m, X).x - xa.x, 30));

    // box selection on empty space; clicking empty space clears
    m.clearSelection();
    drag(m, {0, 319}, {568, 0});
    CHECK(m.selection().size() == 6);
    CHECK(!m.box());
    m.pointerDown({560, 310}); m.pointerUp();
    CHECK(m.selection().empty());

    // exact coordinates of the selection centre, with undo
    m.select({Z});
    m.setPosition(200.f, 120.f);
    CHECK(near_(m.position().x, 200) && near_(m.position().y, 120));
    m.setPosition(std::nullopt, 200.f);
    CHECK(near_(centre(m, Z).x, 200) && near_(centre(m, Z).y, 200));
    m.setPosition(-9999.f, 9999.f);
    CHECK(onScreen(get(m.items(), Z).rect, kWide));
    m.undo(); m.undo();
    CHECK(near_(centre(m, Z).y, 120));
    m.setPosition(std::numeric_limits<float>::quiet_NaN(), std::nullopt);
    CHECK(near_(centre(m, Z).x, 200));

    // typing a number is one undo step, however many keystrokes it took
    float const typedFrom = centre(m, Z).x;
    for (float v : {2.f, 25.f, 250.f}) {
        m.beginEntry(1);
        m.setPosition(v, std::nullopt);
    }
    CHECK(near_(centre(m, Z).x, 250));
    CHECK(m.undo() && near_(centre(m, Z).x, typedFrom));
    CHECK(m.redo() && near_(centre(m, Z).x, 250));
    m.beginEntry(1);
    m.setPosition(300.f, std::nullopt);
    m.endEntry();
    m.beginEntry(1);
    m.setPosition(200.f, std::nullopt); // a second visit to the field is its own step
    CHECK(m.undo() && near_(centre(m, Z).x, 300));
    m.setPosition(200.f, std::nullopt);
    // another action while the field is still active is not swallowed into the typing step
    m.beginEntry(1);
    m.setPosition(210.f, std::nullopt);
    m.nudge(0, 7);
    CHECK(m.undo() && near_(centre(m, Z).x, 210));
    m.redo();
    m.nudge(-10, -7);
    m.endEntry();

    // leaving without saving puts the saved layout back and forgets nothing else
    Config keep = defaultConfig();
    EditorModel q(keep, kWide);
    q.selectAll();
    q.nudge(9, 9);
    keep.keyColor = {9, 9, 9};
    q.discard();
    CHECK(!keep.customLayout && keep.keyColor == (Color{9, 9, 9}) && !q.dirty());

    // nudging
    m.nudge(1, 0);
    m.nudge(0, -10);
    CHECK(near_(centre(m, Z).x, 201) && near_(centre(m, Z).y, 110));

    // group and ungroup
    m.select({Z, X});
    m.group();
    m.setGroupMode(true);
    m.clearSelection();
    m.pointerDown(centre(m, Z)); m.pointerUp();
    CHECK(m.selection().size() == 2);
    m.ungroup();
    m.clearSelection();
    m.pointerDown(centre(m, Z)); m.pointerUp();
    CHECK(m.selection().size() == 1);

    // align two separate keys through the model
    m.select({Z, X});
    m.align(Align::Bottom);
    CHECK(near_(get(m.items(), Z).rect.y, get(m.items(), X).rect.y));
    m.gap(Axis::Horizontal, 12);
    auto const items = m.items();
    Rect const a = get(items, Z).rect, b = get(items, X).rect;
    CHECK(near_(std::max(a.x, b.x) - std::min(a.right(), b.right()), 12));
    CHECK(m.currentGap(Axis::Horizontal) && near_(*m.currentGap(Axis::Horizontal), 12));

    // reset selected puts only that key back where the automatic layout has it
    Config fresh = c;
    fresh.customLayout = false;
    fresh.placements.clear();
    Point const xb = centre(m, X);
    m.select({Z});
    m.resetSelected();
    CHECK(near_(centre(m, Z).x, get(place(fresh, kWide), Z).rect.cx()));
    CHECK(near_(centre(m, X).x, xb.x));

    // reset everything, and undo it
    m.resetAll();
    CHECK(!c.customLayout && c.placements.empty() && c.posX == Config{}.posX);
    CHECK(m.undo() && c.customLayout);

    // revert goes back to the last save
    m.markSaved();
    Config const saved = c;
    m.selectAll();
    m.nudge(5, 5);
    CHECK(m.dirty());
    m.revert();
    CHECK(c == saved && !m.dirty());

    // snapping while dragging shows guides, shift turns it off
    Config s = plain();
    EditorModel n(s, kWide);
    n.setGroupMode(false);
    Point const zc = centre(n, Z);
    n.pointerDown(zc);
    n.pointerMove({kWide.w / 2 + 2, 200});
    CHECK(near_(centre(n, Z).x, kWide.w / 2));
    CHECK(!n.guides().empty());
    n.pointerMove({kWide.w / 2 + 2, 200}, {false, true});
    CHECK(near_(centre(n, Z).x, kWide.w / 2 + 2));
    n.pointerUp();
    CHECK(n.guides().empty());
    // a cancelled drag is undone
    Point const before = centre(n, Z);
    n.pointerDown(before);
    n.pointerMove({before.x + 60, before.y});
    n.pointerCancel();
    CHECK(near_(centre(n, Z).x, before.x));

    // where elements overlap, pressing on the selected one drags it, not whatever is drawn on top
    for (int low : {Z, X}) {
        Config o = plain();
        EditorModel v(o, kWide);
        v.setGroupMode(false);
        v.snapping = false;
        int const high = low == Z ? X : Z;
        v.select({high});
        v.setPosition(centre(v, low).x, centre(v, low).y); // stack them
        v.select({low});
        Point const spot = centre(v, low);
        drag(v, spot, {spot.x, spot.y + 80});
        CHECK(v.selection() == std::vector<int>{low});
        CHECK(near_(centre(v, low).y, spot.y + 80) && near_(centre(v, high).y, spot.y));
    }
}

static void presetsAndHistory() {
    History<int> h;
    int v = 0;
    for (int i = 1; i <= 150; ++i) { h.record(v); v = i; }
    int steps = 0;
    while (h.undo(v)) ++steps;
    CHECK(steps == 100 && v == 50);
    CHECK(h.redo(v) && v == 51);
    h.record(v);
    CHECK(!h.canRedo());

    Config c = defaultConfig();
    auto items = place(c, kWide);
    for (auto& e : items) e.rect.x += 40;
    commit(c, items, kWide);
    std::vector<LayoutPreset> list;
    CHECK(savePreset(list, "Mine", captureLayout(c)) == 0);
    CHECK(savePreset(list, "Mine", captureLayout(c)) == 1 && list[1].name == "Mine 2");
    CHECK(savePreset(list, "   ", captureLayout(c)) == 2 && list[2].name == "Layout");
    CHECK(renamePreset(list, 1, "Wide") && list[1].name == "Wide");
    CHECK(renamePreset(list, 1, "Mine") && list[1].name == "Mine 2");
    CHECK(!renamePreset(list, 9, "x"));
    CHECK(duplicatePreset(list, 0) == 3 && list[3].name == "Mine copy" && list[3].state == list[0].state);
    CHECK(deletePreset(list, 3) && list.size() == 3 && !deletePreset(list, 3));
    for (int i = 0; i < 40; ++i) savePreset(list, "n", captureLayout(c));
    CHECK(list.size() == kMaxPresets);

    Config d = defaultConfig();
    d.keyColor = {1, 2, 3};
    applyLayout(d, list[0].state);
    CHECK(d.customLayout && d.keyColor == (Color{1, 2, 3}));
    CHECK(near_(get(place(d, kWide), Z).rect.x, get(items, Z).rect.x));

    // built-ins arrange the keys without overlaps and go back to automatic
    for (auto const& b : builtinLayouts()) {
        Config e = c;
        applyBuiltin(e, b);
        CHECK(!e.customLayout && e.placements.empty());
        auto placed = place(e, kWide);
        for (size_t i = 0; i < placed.size(); ++i)
            for (size_t j = i + 1; j < placed.size(); ++j) CHECK(!overlap(placed[i].rect, placed[j].rect));
    }
}

static void view() {
    View v;
    v.frame = {10, 40, 300, 240};
    v.screen = kWide;
    Point const mid = v.toCanvas({kWide.w / 2, kWide.h / 2});
    CHECK(near_(mid.x, 160) && near_(mid.y, 160));
    CHECK(near_(v.toCanvas({0, 0}).x, 10)); // whole screen visible, fitted to width
    Point const p{123, 77};
    Point back = v.toLayout(v.toCanvas(p));
    CHECK(near_(back.x, p.x) && near_(back.y, p.y));
    Point const at{80, 90};
    Point const under = v.toLayout(at);
    v.zoomAt(at, 2);
    CHECK(near_(v.zoom, 2) && near_(v.toCanvas(under).x, at.x) && near_(v.toCanvas(under).y, at.y));
    v.zoomAt(at, 100);
    CHECK(v.zoom == View::kMaxZoom);
    v.zoomAt(at, 0);
    CHECK(v.zoom == View::kMinZoom);
    v.panBy({1e6f, 1e6f});
    CHECK(v.toCanvas({0, 0}).x <= v.frame.right() && v.toCanvas({0, 0}).y <= v.frame.top()); // never lost
    v.reset();
    CHECK(v.zoom == 1 && v.pan.x == 0);
    Rect const content{100, 100, 100, 40};
    v.fit(content);
    Point const a = v.toCanvas({content.x, content.y}), b = v.toCanvas({content.right(), content.top()});
    CHECK(a.x >= v.frame.x && b.x <= v.frame.right() && a.y >= v.frame.y && b.y <= v.frame.top());
    CHECK(b.x - a.x > v.frame.w * .6f);
}

static void counting() {
    Stats s;
    for (int i = 0; i < 5; ++i) s.press(Z, 1.0 + i * .1);
    s.press(X, 1.45);
    CHECK(s.cps(Z, 1.5) == 5 && s.cps(X, 1.5) == 1 && s.totalCps(1.5) == 6);
    CHECK(s.cps(Z, 2.05) == 4 && s.totalCps(2.05) == 5); // the press at 1.0 is over a second old
    CHECK(s.totalCps(9) == 0 && s.peak() == 6 && s.total() == 6 && s.count(Z) == 5);
    for (int i = 0; i < 5000; ++i) s.press(Z, 10 + i * .001);
    CHECK(s.totalCps(15.0) <= 1000 && s.total() == 5006 && s.peak() == 1000);
    s.reset();
    CHECK(s.total() == 0 && s.peak() == 0 && s.totalCps(15) == 0 && s.count(Z) == 0);

    auto has = [](std::vector<TextItem> const& t, std::string const& v) {
        for (auto const& i : t) if (i.text == v) return true;
        return false;
    };
    Config c = defaultConfig();
    Engine e;
    e.screen = kWide;
    auto step = [&](double sec) { for (double t = 0; t < sec; t += 1. / 240) e.update(c, 1. / 240); };
    for (int i = 0; i < 7; ++i) { e.press(c, Z); e.release(Z, .01); step(.05); }
    e.press(c, Z); e.press(c, Z); // key repeat is not a click
    e.press(c, 'Q');              // not shown, not counted
    CHECK(e.stats.total() == 8 && e.stats.count(Z) == 8 && e.stats.totalCps(e.clock) == 8);
    Mesh m;
    std::vector<TextItem> text;
    e.build(c, m, text);
    CHECK(has(text, "8") && has(text, "CPS") && has(text, "MAX") && has(text, "CLICKS"));
    CHECK(has(text, "0")); // the untouched keys
    e.release(Z, .01);
    step(1.2);
    e.build(c, m, text);
    CHECK(e.stats.totalCps(e.clock) == 0 && e.stats.peak() == 8 && has(text, "8"));
    // a long stall must not freeze the CPS window
    e.press(c, X); e.release(X, .01);
    e.update(c, 3.0);
    CHECK(e.stats.totalCps(e.clock) == 0);

    c.keyCounter = KeyCounter::Off;
    c.totalCps = c.maxCps = c.clicks = false;
    e.build(c, m, text);
    CHECK(text.size() == 3 && !has(text, "CPS"));
    c.keyCounter = KeyCounter::Total;
    e.build(c, m, text);
    CHECK(text.size() == 6 && has(text, "8") && has(text, "1") && has(text, "0"));

    // the drawing follows the custom positions
    Config d = plain();
    d.keyCounter = KeyCounter::Off;
    d.customLayout = true;
    d.placements = {{Z, .9f, .9f}};
    Engine f;
    f.screen = kWide;
    f.build(d, m, text);
    bool found = false;
    for (auto const& t : text)
        if (t.text == "Z") found = near_(t.centre.x, kWide.w * .9f, .5f) && near_(t.centre.y, kWide.h * .9f, 1.f);
    CHECK(found);
}

int main() {
    placement();
    snapping();
    arranging();
    editing();
    presetsAndHistory();
    view();
    counting();
    std::printf(failures ? "%d FAILED\n" : "all layout tests passed\n", failures);
    return failures ? 1 : 0;
}
