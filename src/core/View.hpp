#pragma once

// The editor canvas camera. Zooming and panning change only how the screen is
// looked at, never where anything is.

#include "Layout.hpp"

#include <cmath>

namespace lk {

struct View {
    static constexpr float kMinZoom = 0.5f, kMaxZoom = 4.f;

    Rect frame{0, 0, 100, 100}; // canvas area, in the editor's own coordinates
    Screen screen;
    float zoom = 1.f;           // 1 = the whole game screen just fits the canvas
    Point pan{0, 0};            // where the screen centre sits, from the canvas centre

    float scale() const { return std::min(frame.w / screen.w, frame.h / screen.h) * zoom; }

    Point toCanvas(Point p) const {
        float const k = scale();
        return {frame.cx() + pan.x + (p.x - screen.w / 2) * k, frame.cy() + pan.y + (p.y - screen.h / 2) * k};
    }

    Point toLayout(Point p) const {
        float const k = scale();
        return {screen.w / 2 + (p.x - frame.cx() - pan.x) / k, screen.h / 2 + (p.y - frame.cy() - pan.y) / k};
    }

    // Zooms while the point under the cursor stays under the cursor.
    void zoomAt(Point canvas, float factor) {
        if (!std::isfinite(factor)) return;
        Point const held = toLayout(canvas);
        zoom = std::clamp(zoom * factor, kMinZoom, kMaxZoom);
        Point const now = toCanvas(held);
        panBy({canvas.x - now.x, canvas.y - now.y});
    }

    // Panning stops while the screen is still in view.
    void panBy(Point d) {
        float const k = scale();
        pan.x = std::clamp(pan.x + d.x, -screen.w / 2 * k, screen.w / 2 * k);
        pan.y = std::clamp(pan.y + d.y, -screen.h / 2 * k, screen.h / 2 * k);
    }

    void reset() {
        zoom = 1.f;
        pan = {0, 0};
    }

    // Fills the canvas with the given part of the screen.
    void fit(Rect content) {
        if (content.w <= 0 || content.h <= 0) return this->reset();
        float const base = std::min(frame.w / screen.w, frame.h / screen.h);
        zoom = std::clamp(std::min(frame.w / (content.w * base * 1.15f), frame.h / (content.h * base * 1.15f)),
                          kMinZoom, kMaxZoom);
        pan = {0, 0};
        float const k = scale();
        panBy({(screen.w / 2 - content.cx()) * k, (screen.h / 2 - content.cy()) * k});
    }
};

} // namespace lk
