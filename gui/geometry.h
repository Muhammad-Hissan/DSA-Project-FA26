// Map maths: latitude/longitude to metres, and metres to screen pixels. No window code here, so it can be tested.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct Point { float x, y; };

// Flat-earth approximation, accurate enough across one campus.
inline Point toMetres(double lat, double lon, double lat0, double lon0) {
    const double metresPerDegree = 111320.0, radians = 3.14159265358979 / 180.0;
    return {float((lon - lon0) * metresPerDegree * std::cos(lat0 * radians)), float((lat - lat0) * metresPerDegree)};
}

struct View {
    Point centre{0, 0};   // world point shown in the middle of the map
    Point middle{0, 0};   // screen position of the middle of the map
    float scale = 1;      // pixels per metre
    Point toScreen(Point w) const { return {middle.x + (w.x - centre.x) * scale, middle.y - (w.y - centre.y) * scale}; }
    Point toWorld(Point s) const { return {centre.x + (s.x - middle.x) / scale, centre.y - (s.y - middle.y) / scale}; }
};

// The view that fits the world box [low, high] inside the screen box at `corner` of size `size`.
inline View fitView(Point low, Point high, Point corner, Point size, float margin) {
    View v;
    v.centre = {(low.x + high.x) / 2, (low.y + high.y) / 2};
    v.middle = {corner.x + size.x / 2, corner.y + size.y / 2};
    float across = (size.x - 2 * margin) / std::max(high.x - low.x, 1.0f);
    float down = (size.y - 2 * margin) / std::max(high.y - low.y, 1.0f);
    v.scale = std::max(std::min(across, down), 0.05f);
    return v;
}

// Zoom by `factor` while keeping the world point under `cursor` where it is.
inline View zoomAt(View v, Point cursor, float factor) {
    Point held = v.toWorld(cursor);
    v.scale = std::min(std::max(v.scale * factor, 0.2f), 40.0f);
    Point moved = v.toWorld(cursor);
    v.centre = {v.centre.x + held.x - moved.x, v.centre.y + held.y - moved.y};
    return v;
}

inline float segmentDistance(Point p, Point a, Point b) {
    float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
    float t = length > 0 ? std::min(std::max(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.0f), 1.0f) : 0.0f;
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

// Tilts the ground plane for the illustrated map: turn by 25 degrees, then foreshorten north-south.
inline Point isometric(Point w) {
    const float c = 0.906f, s = 0.423f, squash = 0.62f;
    return {w.x * c - w.y * s, (w.x * s + w.y * c) * squash};
}

// Nudges movable points apart until neighbouring drawings no longer sit on top of each other.
inline void spreadApart(Point* p, const bool* movable, int count, float gap) {
    for (int round = 0; round < 60; round++)
        for (int i = 0; i < count; i++)
            for (int j = i + 1; j < count; j++) {
                if (!movable[i] && !movable[j]) continue;
                float dx = p[j].x - p[i].x, dy = p[j].y - p[i].y, d = std::hypot(dx, dy);
                if (d >= gap) continue;
                if (d < 0.01f) { dx = 1; dy = 0; d = 1; }
                float push = (gap - d) / (movable[i] && movable[j] ? 2.0f : 1.0f);
                if (movable[i]) { p[i].x -= dx / d * push; p[i].y -= dy / d * push; }
                if (movable[j]) { p[j].x += dx / d * push; p[j].y += dy / d * push; }
            }
}

struct Area { Point low, high; };
inline bool overlaps(const Area& a, const Area& b) {
    return a.low.x < b.high.x && b.low.x < a.high.x && a.low.y < b.high.y && b.low.y < a.high.y;
}

// The free spot nearest to `want` for a label of `size`, searched in widening rings. The spot is then taken.
inline Area placeLabel(Point want, Point size, const Area& sheet, std::vector<Area>& taken) {
    auto at = [&](float x, float y) {
        x = std::min(std::max(x, sheet.low.x + size.x / 2), sheet.high.x - size.x / 2);
        y = std::min(std::max(y, sheet.low.y + size.y / 2), sheet.high.y - size.y / 2);
        return Area{{x - size.x / 2, y - size.y / 2}, {x + size.x / 2, y + size.y / 2}};
    };
    auto free = [&](const Area& a) {
        for (const Area& other : taken)
            if (overlaps(a, other)) return false;
        return true;
    };
    Area best = at(want.x, want.y);
    for (int ring = 1; ring <= 40 && !free(best); ring++)
        for (int step = 0; step < 16; step++) {
            float angle = 1.5708f + step * 0.3927f, reach = ring * 8.0f;    // below first, then round
            Area a = at(want.x + std::cos(angle) * reach, want.y + std::sin(angle) * reach);
            if (free(a)) { best = a; break; }
        }
    taken.push_back(best);
    return best;
}
