// Walking paths, and the evacuation routes drawn as parallel ribbons that weave through the campus.
#include <vector>
#include "map.h"

namespace {
ImVec2 add(ImVec2 a, ImVec2 b) { return ImVec2(a.x + b.x, a.y + b.y); }
ImVec2 mix(ImVec2 a, ImVec2 b, float t) { return ImVec2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); }

void dashed(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 colour, float width, float dash, float gap) {
    float length = std::hypot(b.x - a.x, b.y - a.y);
    for (float t = 0; t < length; t += dash + gap)
        d->AddLine(mix(a, b, t / length), mix(a, b, std::min(t + dash, length) / length), colour, width);
}

// Which shelters' evacuees walk from u to v, in id order, so each keeps a steady lane.
std::vector<int> sheltersToward(const App& app, int u, int v) {
    std::vector<int> found;
    for (const Allocation& a : app.planner.plan)
        for (int k = 0; k + 1 < a.path.size(); k++) {
            if (a.path[k] != u || a.path[k + 1] != v) continue;
            auto at = std::lower_bound(found.begin(), found.end(), a.to);
            if (at == found.end() || *at != a.to) found.insert(at, a.to);
        }
    return found;
}

// Lanes sit centred on the road; where people walk both ways, each direction keeps to its own side.
ImVec2 laneShift(const App& app, int u, int v, int to, float spacing) {
    std::vector<int> same = sheltersToward(app, u, v);
    int lane = int(std::lower_bound(same.begin(), same.end(), to) - same.begin());
    bool twoWay = !sheltersToward(app, v, u).empty();
    float side = (twoWay ? lane + 0.5f : lane - (int(same.size()) - 1) / 2.0f) * spacing;
    ImVec2 a = px(app, u), b = px(app, v);
    float dx = b.x - a.x, dy = b.y - a.y, length = std::max(std::hypot(dx, dy), 1.0f);
    return ImVec2(-dy / length * side, dx / length * side);
}

// One group's route: straight runs joined by rounded corners.
std::vector<ImVec2> ribbon(const App& app, const Allocation& a, float spacing) {
    std::vector<ImVec2> line;
    ImVec2 lastEnd(0, 0);
    for (int k = 0; k + 1 < a.path.size(); k++) {
        int u = a.path[k], v = a.path[k + 1];
        ImVec2 shift = laneShift(app, u, v, a.to, spacing);
        ImVec2 from = add(px(app, u), shift), to = add(px(app, v), shift);
        float length = std::max(std::hypot(to.x - from.x, to.y - from.y), 1.0f);
        float trim = std::min(14.0f * inkScale(app), length * 0.4f) / length;
        ImVec2 start = k ? mix(from, to, trim) : from;
        ImVec2 end = k + 2 < a.path.size() ? mix(from, to, 1 - trim) : to;
        if (k) {
            ImVec2 corner = mix(lastEnd, start, 0.5f), node = add(px(app, u), shift);
            corner = mix(corner, node, 0.8f);
            for (int step = 1; step < 8; step++) {
                float t = step / 8.0f;
                line.push_back(mix(mix(lastEnd, corner, t), mix(corner, start, t), t));
            }
        }
        line.push_back(start);
        line.push_back(end);
        lastEnd = end;
    }
    return line;
}

void arrowHead(ImDrawList* d, ImVec2 from, ImVec2 to, float size, ImU32 colour) {
    float dx = to.x - from.x, dy = to.y - from.y, length = std::max(std::hypot(dx, dy), 0.01f);
    dx /= length; dy /= length;
    d->AddTriangleFilled(to, ImVec2(to.x - dx * size - dy * size * 0.6f, to.y - dy * size + dx * size * 0.6f),
                         ImVec2(to.x - dx * size + dy * size * 0.6f, to.y - dy * size - dx * size * 0.6f), colour);
}
}

void drawPaths(const App& app, ImDrawList* d) {
    const Graph& g = app.planner.graph;
    const float k = inkScale(app);
    for (int u = 0; u < g.size(); u++)          // ink edges first, so junctions join cleanly
        for (int v : g.neighbours(u))
            if (v > u) d->AddLine(px(app, u), px(app, v), theme::INK_FAINT, 7 * k + 2);
    for (int u = 0; u < g.size(); u++)
        for (int v : g.neighbours(u)) {
            if (v < u) continue;
            ImVec2 a = px(app, u), b = px(app, v);
            if (u == app.roadU && v == app.roadV) d->AddLine(a, b, theme::AMBER, 7 * k + 10);
            d->AddLine(a, b, theme::PAPER, 7 * k);
        }
    for (int u = 0; u < g.size(); u++) for (int v : g.neighbours(u)) {
        if (v < u) continue;
        ImVec2 a = px(app, u), b = px(app, v), m = mix(a, b, 0.5f);
        Status s = g.effective(u, v);
        if (s == CONGESTED) dashed(d, a, b, theme::AMBER, 6 * k, 3, 4);
        if (s == HAZARDOUS) dashed(d, a, b, theme::ORANGE, 4 * k, 9, 6);
        if (s == BLOCKED) {
            d->AddLine(a, b, theme::BROWN, 2);
            d->AddCircleFilled(m, 8, theme::BROWN);
            d->AddLine(ImVec2(m.x - 4, m.y - 4), ImVec2(m.x + 4, m.y + 4), theme::PAPER, 2);
            d->AddLine(ImVec2(m.x - 4, m.y + 4), ImVec2(m.x + 4, m.y - 4), theme::PAPER, 2);
        }
    }
    if (app.showCritical)
        for (const Task& t : app.critical)
            dashed(d, px(app, t.id / g.size()), px(app, t.id % g.size()), theme::BROWN, 4 * k + 2, 4, 3);
}

void drawRoutes(const App& app, ImDrawList* d) {
    const float k = inkScale(app), width = 1.8f * k + 0.6f, spacing = width + 1.8f;
    for (int pass = 0; pass < 2; pass++)     // the selected place's routes go on top
        for (const Allocation& a : app.planner.plan) {
            bool chosen = a.from == app.place || a.to == app.place;
            if (chosen != (pass == 1) || a.path.size() < 2) continue;
            std::vector<ImVec2> line = ribbon(app, a, spacing);
            ImU32 colour = chosen ? theme::BROWN : theme::RUST;
            d->AddPolyline(line.data(), int(line.size()), theme::PAPER, 0, width + 3);   // casing gives the over-under weave
            d->AddPolyline(line.data(), int(line.size()), colour, 0, chosen ? width + 1.5f : width);
            ImVec2 tip = line.back(), before = line[line.size() - 2];
            arrowHead(d, before, mix(before, tip, 0.8f), 6 * k + 2, colour);
        }
}
