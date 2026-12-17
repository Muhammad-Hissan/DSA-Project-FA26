// The illustration: isometric buildings, open shelter grounds with crowds, trees, incidents and teams.
#include <vector>
#include "map.h"

namespace {
struct Box { ImVec2 base[4], top[4]; };

// A box standing on the ground at `ground`, half-width w and half-depth h in drawing metres.
Box box(const App& app, Point ground, float w, float d, float height) {
    const float k = inkScale(app);
    const Point corner[4] = {{-w, -d}, {w, -d}, {w, d}, {-w, d}};
    ImVec2 c = screenOf(app, ground);
    Box b;
    for (int i = 0; i < 4; i++) {
        Point o = project(app, corner[i]);
        b.base[i] = ImVec2(c.x + o.x * k, c.y - o.y * k);
        b.top[i] = ImVec2(b.base[i].x, b.base[i].y - height * k * (app.tilted ? 1.0f : 0.6f));
    }
    return b;
}

ImVec2 mix(ImVec2 a, ImVec2 b, float t) { return ImVec2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); }

// Walls facing the viewer, with rows of windows.
void walls(ImDrawList* d, const Box& b, int floors, ImU32 lit, ImU32 shaded, bool windows) {
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        float nx = b.base[j].y - b.base[i].y, ny = b.base[i].x - b.base[j].x;   // outward normal on screen
        if (ny <= 0) continue;
        d->AddQuadFilled(b.base[i], b.base[j], b.top[j], b.top[i], nx < 0 ? lit : shaded);
        d->AddQuad(b.base[i], b.base[j], b.top[j], b.top[i], theme::BROWN, 1);
        float length = std::hypot(b.base[j].x - b.base[i].x, b.base[j].y - b.base[i].y);
        int across = windows ? std::min(int(length / 6), 6) : 0;
        for (int f = 0; f < floors; f++)
            for (int n = 0; n < across; n++) {
                float u = (n + 0.5f) / across, v = (f + 0.5f) / floors;
                ImVec2 p = mix(mix(b.base[i], b.base[j], u), mix(b.top[i], b.top[j], u), v);
                float tall = (b.base[i].y - b.top[i].y) / floors * 0.22f;
                d->AddLine(ImVec2(p.x, p.y - tall), ImVec2(p.x, p.y + tall), theme::BROWN, 1.4f);
            }
    }
}

void roof(ImDrawList* d, const Box& b, ImU32 fill) {
    d->AddQuadFilled(b.top[0], b.top[1], b.top[2], b.top[3], fill);
    d->AddQuad(b.top[0], b.top[1], b.top[2], b.top[3], theme::BROWN, 1.2f);
}

void flatRoof(ImDrawList* d, const Box& b, ImU32 fill) {
    roof(d, b, fill);
    ImVec2 centre = mix(b.top[0], b.top[2], 0.5f), inner[4];
    for (int i = 0; i < 4; i++) inner[i] = mix(b.top[i], centre, 0.18f);
    d->AddQuad(inner[0], inner[1], inner[2], inner[3], theme::BROWN, 1);
}

void pitchedRoof(ImDrawList* d, const Box& b, float rise, ImU32 fill) {
    ImVec2 a = mix(b.top[0], b.top[3], 0.5f), c = mix(b.top[1], b.top[2], 0.5f);
    a.y -= rise; c.y -= rise;
    const ImVec2 back[4] = {b.top[3], b.top[2], c, a}, front[4] = {b.top[0], b.top[1], c, a};
    for (const ImVec2* side : {back, front}) {
        d->AddQuadFilled(side[0], side[1], side[2], side[3], side == front ? fill : theme::SHADE);
        d->AddQuad(side[0], side[1], side[2], side[3], theme::BROWN, 1.2f);
    }
    d->AddTriangle(b.top[0], b.top[3], a, theme::BROWN, 1);
    d->AddTriangle(b.top[1], b.top[2], c, theme::BROWN, 1);
}

void building(const App& app, ImDrawList* d, int id) {
    const Location& l = app.planner.locs[id];
    const float k = inkScale(app);
    float w = 10, depth = 8, height = 13;
    if (l.population >= 200) { w = 15; depth = 11; height = 21; }
    else if (l.population >= 100) { w = 13; depth = 9; height = 18; }
    else if (l.population == 80) { w = 12; depth = 7; height = 16; }
    ImU32 cover = l.evacuating ? theme::AMBER : theme::PAPER;
    Box b = box(app, app.at[id], w, depth, height);
    d->AddQuadFilled(ImVec2(b.base[0].x + 6 * k, b.base[0].y + 2 * k), ImVec2(b.base[1].x + 6 * k, b.base[1].y + 2 * k),
                     ImVec2(b.base[2].x + 6 * k, b.base[2].y + 2 * k), ImVec2(b.base[3].x + 6 * k, b.base[3].y + 2 * k), theme::INK_FAINT);
    walls(d, b, height > 17 ? 3 : 2, theme::PAPER, theme::SHADE, k > 0.7f);
    bool mosque = l.name.find("Mosque") != std::string::npos;
    bool house = l.name.find("Hostel") != std::string::npos || l.name.find("Lodge") != std::string::npos ||
                 l.name.find("Mess") != std::string::npos || l.name.find("School") != std::string::npos;
    if (house) pitchedRoof(d, b, (app.tilted ? 7 : 3) * k, cover);
    else flatRoof(d, b, cover);
    ImVec2 centre = mix(b.top[0], b.top[2], 0.5f);
    if (mosque) {
        d->PathArcTo(centre, 7 * k, 3.1415927f, 6.2831853f);
        d->PathFillConvex(theme::MINT);
        d->PathArcTo(centre, 7 * k, 3.1415927f, 6.2831853f);
        d->PathStroke(theme::BROWN, 0, 1.2f);
        d->AddLine(ImVec2(centre.x, centre.y - 7 * k), ImVec2(centre.x, centre.y - 12 * k), theme::BROWN, 1.2f);
    } else if (!house && l.population >= 100) {          // a plant room on the big flat roofs
        Box hut = box(app, app.at[id], 4, 3, 0);
        for (int i = 0; i < 4; i++) { hut.base[i].y -= height * k * (app.tilted ? 1.0f : 0.6f); hut.top[i] = ImVec2(hut.base[i].x, hut.base[i].y - 4 * k); }
        walls(d, hut, 1, theme::PAPER, theme::SHADE, false);
        roof(d, hut, theme::PAPER);
    }
}

void person(ImDrawList* d, ImVec2 at, float k) {
    d->AddCircleFilled(ImVec2(at.x, at.y - 5.5f * k), 1.4f * k, theme::BROWN);
    d->AddLine(ImVec2(at.x, at.y - 4.5f * k), ImVec2(at.x, at.y - 1.5f * k), theme::BROWN, 1.2f * k);
    d->AddLine(ImVec2(at.x, at.y - 1.5f * k), ImVec2(at.x - 1.3f * k, at.y + k), theme::BROWN, k);
    d->AddLine(ImVec2(at.x, at.y - 1.5f * k), ImVec2(at.x + 1.3f * k, at.y + k), theme::BROWN, k);
}

// An open ground: one figure for roughly every 25 people who have gathered there.
void shelter(const App& app, ImDrawList* d, int id) {
    const Location& l = app.planner.locs[id];
    const float k = inkScale(app);
    Box b = box(app, app.at[id], 24, 17, 0);
    d->AddQuadFilled(b.base[0], b.base[1], b.base[2], b.base[3], l.usable() ? theme::MINT : theme::SHADE);
    d->AddQuad(b.base[0], b.base[1], b.base[2], b.base[3], theme::BROWN, 1.4f);
    Box inner = box(app, app.at[id], 19, 13, 0);
    d->AddQuad(inner.base[0], inner.base[1], inner.base[2], inner.base[3], theme::PAPER, 1.5f);
    if (!l.usable()) {
        d->AddLine(b.base[0], b.base[2], theme::RUST, 3);
        d->AddLine(b.base[1], b.base[3], theme::RUST, 3);
    }
    int figures = std::min((l.occupancy + 24) / 25, 36);
    for (int n = 0; n < figures; n++) {
        float u = 0.1f + 0.8f * std::fmod(n * 0.618f + 0.13f, 1.0f), v = 0.12f + 0.76f * std::fmod(n * 0.414f + 0.29f, 1.0f);
        person(d, mix(mix(b.base[0], b.base[1], u), mix(b.base[3], b.base[2], u), v), k);
    }
}

void tree(const App& app, ImDrawList* d, Point ground) {
    const float k = inkScale(app);
    ImVec2 at = screenOf(app, ground);
    d->AddLine(at, ImVec2(at.x, at.y - 7 * k), theme::BROWN, 1.2f);
    const float blob[3][3] = {{-3, -9, 3.8f}, {3, -10, 3.6f}, {0, -13, 4.2f}};
    for (const float* c : blob) d->AddCircle(ImVec2(at.x + c[0] * k, at.y + c[1] * k), c[2] * k + 0.8f, theme::INK_SOFT, 0, 1.6f);
    for (const float* c : blob) d->AddCircleFilled(ImVec2(at.x + c[0] * k, at.y + c[1] * k), c[2] * k, theme::MINT);
}

void gate(const App& app, ImDrawList* d, int id) {
    const float k = inkScale(app);
    ImVec2 at = px(app, id);
    for (float side : {-9.0f, 9.0f}) {
        d->AddRectFilled(ImVec2(at.x + side * k - 3 * k, at.y - 16 * k), ImVec2(at.x + side * k + 3 * k, at.y), theme::PAPER);
        d->AddRect(ImVec2(at.x + side * k - 3 * k, at.y - 16 * k), ImVec2(at.x + side * k + 3 * k, at.y), theme::BROWN);
    }
    d->AddRectFilled(ImVec2(at.x - 14 * k, at.y - 20 * k), ImVec2(at.x + 14 * k, at.y - 15 * k), theme::RUST);
}

// A round badge with a hand-drawn symbol for the kind of emergency.
void incidentBadge(ImDrawList* d, ImVec2 c, const std::string& kind, bool waiting) {
    ImU32 fill = waiting ? theme::RUST : theme::AMBER, ink = waiting ? theme::PAPER : theme::BROWN;
    d->AddLine(c, ImVec2(c.x, c.y + 16), theme::BROWN, 1.5f);
    d->AddCircleFilled(c, 11, fill);
    d->AddCircle(c, 11, theme::BROWN, 0, 1.5f);
    auto at = [&](float x, float y) { return ImVec2(c.x + x, c.y + y); };
    if (kind == "FIRE") {               // a flame with two tongues
        d->AddTriangleFilled(at(-6, 1), at(-4, -7), at(0, 1), ink);
        d->AddTriangleFilled(at(-4, 0), at(2, -9), at(5, 1), ink);
        d->AddTriangleFilled(at(1, 0), at(6, -4), at(6, 2), ink);
        d->AddCircleFilled(at(0, 2), 6, ink);
        d->AddCircleFilled(at(0, 4), 2.5f, fill);
    } else if (kind == "MEDICAL") {     // a cross
        d->AddRectFilled(at(-2, -6), at(2, 6), ink);
        d->AddRectFilled(at(-6, -2), at(6, 2), ink);
    } else if (kind == "GAS_LEAK") {    // rising fumes
        for (float x : {-5.0f, 0.0f, 5.0f}) d->AddBezierCubic(at(x, 7), at(x - 5, 2), at(x + 5, -2), at(x, -7), ink, 1.8f);
    } else if (kind == "STRUCTURAL") {  // a cracked wall
        d->AddRect(at(-7, -6), at(7, 6), ink, 0, 0, 1.6f);
        const ImVec2 crack[4] = {at(1, -6), at(-2, -1), at(2, 1), at(-1, 6)};
        d->AddPolyline(crack, 4, ink, 0, 1.8f);
    } else {                            // a cloud with rain
        d->AddCircleFilled(at(-3, -2), 3.5f, ink);
        d->AddCircleFilled(at(2, -4), 4.5f, ink);
        d->AddCircleFilled(at(5, -1), 3, ink);
        d->AddRectFilled(at(-4, -2), at(5, 1.5f), ink);
        for (float x : {-4.0f, 0.0f, 4.0f}) d->AddLine(at(x, 3), at(x - 2, 7), ink, 1.5f);
    }
}
}

void tag(ImDrawList* d, const Area& box, const char* text, ImU32 fill, ImU32 ink) {
    ImVec2 low(box.low.x, box.low.y), high(box.high.x, box.high.y);
    d->AddRectFilled(low, high, fill, 4);
    d->AddRect(low, high, theme::BROWN, 4);
    d->AddText(ImVec2(low.x + 6, low.y + 2), ink, text);
}

// Everything standing on the ground, drawn back to front.
void drawScenery(const App& app, ImDrawList* d) {
    struct Item { float y; int id, tree; };
    std::vector<Item> items;
    for (int i = 0; i < app.planner.locs.size(); i++)
        if (app.planner.locs[i].type != "JUNCTION") items.push_back({px(app, i).y, i, -1});
    for (int t = 0; t < app.trees.size(); t++) items.push_back({screenOf(app, app.trees[t]).y, -1, t});
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.y < b.y; });
    for (const Item& it : items)        // grounds lie flat, so they go under everything that stands
        if (it.id != -1 && app.planner.locs[it.id].type == "SHELTER") shelter(app, d, it.id);
    for (const Item& it : items) {
        if (it.tree != -1) tree(app, d, app.trees[it.tree]);
        else if (app.planner.locs[it.id].type == "BUILDING") building(app, d, it.id);
        else if (app.planner.locs[it.id].type == "GATE") gate(app, d, it.id);
    }
}

// Selection ring, emergencies, names and rescue teams. `taken` holds the space already used.
void drawMarkers(const App& app, ImDrawList* d, std::vector<Area>& taken) {
    const Planner& p = app.planner;
    const float k = inkScale(app);
    ImVec2 corner = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    const Area sheet{{corner.x + 4, corner.y + 4}, {corner.x + size.x - 4, corner.y + size.y - 4}};
    auto label = [&](ImVec2 anchor, ImVec2 want, const char* text, ImU32 fill, ImU32 ink) {
        ImVec2 t = ImGui::CalcTextSize(text);
        Area spot = placeLabel({want.x, want.y}, {t.x + 12, t.y + 4}, sheet, taken);
        ImVec2 middle((spot.low.x + spot.high.x) / 2, (spot.low.y + spot.high.y) / 2);
        if (std::hypot(middle.x - want.x, middle.y - want.y) > 22) {    // moved away: point back to its place
            d->AddLine(anchor, middle, theme::INK_SOFT, 1);
            d->AddCircleFilled(anchor, 2.5f, theme::BROWN);
        }
        tag(d, spot, text, fill, ink);
    };
    if (app.place != -1) d->AddEllipse(px(app, app.place), ImVec2(20 * k, 12 * k), theme::ORANGE, 0, 0, 3.5f);

    for (const Incident& in : p.incidents) {
        if (in.state != PENDING && in.state != DISPATCHED) continue;
        ImVec2 ground = px(app, in.loc), want(ground.x, ground.y - 30 * k - 14);
        Area spot = placeLabel({want.x, want.y}, {25, 25}, sheet, taken);
        ImVec2 c((spot.low.x + spot.high.x) / 2, (spot.low.y + spot.high.y) / 2);
        d->AddLine(c, ImVec2(ground.x, ground.y - 17 * k), theme::INK_SOFT, 1.2f);
        incidentBadge(d, c, in.kind, in.state == PENDING);
    }
    for (int i = 0; i < p.locs.size(); i++) {
        const Location& l = p.locs[i];
        if (l.type != "SHELTER") continue;
        char text[160];
        std::snprintf(text, sizeof text, "%s  %d/%d", pretty(l.name).c_str(), l.occupancy, l.capacity);
        ImVec2 c = px(app, i);
        label(c, ImVec2(c.x, c.y + 18 * k + 9), text, l.usable() ? theme::PAPER : theme::RUST, l.usable() ? theme::BROWN : theme::PAPER);
    }
    for (const Team& t : p.teams) {
        ImVec2 c = px(app, t.loc);
        label(c, ImVec2(c.x + 24 * k + 20, c.y), t.code.c_str(), t.job == -1 ? theme::BROWN : theme::AMBER,
              t.job == -1 ? theme::PAPER : theme::BROWN);
    }
    for (int i = 0; i < p.locs.size(); i++) {
        const Location& l = p.locs[i];
        if (l.type == "SHELTER" || l.type == "JUNCTION" || !(app.view.scale > 1.6f || i == app.place)) continue;
        ImVec2 c = px(app, i);
        label(c, ImVec2(c.x, c.y + 14 * k + 9), l.code.c_str(), theme::PAPER, theme::BROWN);
    }
}
