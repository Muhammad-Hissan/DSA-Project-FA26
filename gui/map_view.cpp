// The campus map: paper, layers in drawing order, legend and mouse (drag, wheel, click).
#include <cstdio>
#include "map.h"

namespace {
int placeUnder(const App& app, Point mouse) {
    int best = -1;
    float nearest = 16 * inkScale(app);
    for (int i = 0; i < app.planner.locs.size(); i++) {
        Point s = app.view.toScreen(app.at[i]);
        bool junction = app.planner.locs[i].type == "JUNCTION";
        float gap = std::hypot(s.x - mouse.x, s.y - (junction ? 0 : 6 * inkScale(app)) - mouse.y);
        if (junction) gap *= 2;                  // buildings and grounds are the easier targets
        if (gap < nearest) { nearest = gap; best = i; }
    }
    return best;
}

void pick(App& app, Point mouse) {
    int hit = placeUnder(app, mouse);
    if (hit != -1) { app.select(hit); return; }
    float nearest = 8;
    app.select(-1);
    const Graph& g = app.planner.graph;
    for (int u = 0; u < g.size(); u++)
        for (int v : g.neighbours(u)) {
            float gap = segmentDistance(mouse, app.view.toScreen(app.at[u]), app.view.toScreen(app.at[v]));
            if (v > u && gap < nearest) { nearest = gap; app.roadU = u; app.roadV = v; }
        }
}

void handleMouse(App& app, ImVec2 size) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::InvisibleButton("map", size);
    Point mouse{io.MousePos.x, io.MousePos.y};
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        app.view.centre.x -= io.MouseDelta.x / app.view.scale;
        app.view.centre.y += io.MouseDelta.y / app.view.scale;
    }
    if (ImGui::IsItemHovered()) {
        if (io.MouseWheel != 0) app.view = zoomAt(app.view, mouse, std::pow(1.15f, io.MouseWheel));
        int hit = placeUnder(app, mouse);
        if (hit != -1) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            std::string text = pretty(app.planner.locs[hit].name) + " (" + app.planner.locs[hit].code + ")";
            for (const Incident& in : app.planner.incidents)
                if (in.loc == hit && (in.state == PENDING || in.state == DISPATCHED))
                    text += "\n" + pretty(in.kind) + ", severity " + std::to_string(in.severity);
            ImGui::SetTooltip("%s", text.c_str());
        }
    }
    if (ImGui::IsItemDeactivated() && io.MouseDragMaxDistanceSqr[0] < io.MouseDragThreshold * io.MouseDragThreshold) pick(app, mouse);
}

// Fine flecks so the sheet reads as paper.
void paperGrain(ImDrawList* d, ImVec2 corner, ImVec2 size) {
    for (int n = 0; n < 2200; n++) {
        float x = corner.x + std::fmod(n * 0.7548777f, 1.0f) * size.x, y = corner.y + std::fmod(n * 0.5698403f, 1.0f) * size.y;
        d->AddRectFilled(ImVec2(x, y), ImVec2(x + 1, y + 1), theme::INK_FAINT);
    }
}

// Every path condition has its own pattern as well as its own colour.
void legend(ImDrawList* d, ImVec2 at) {
    const char* names[] = {"Evacuation route", "Congested", "Hazardous", "Blocked"};
    d->AddRectFilled(at, ImVec2(at.x + 150, at.y + 82), theme::PAPER, 6);
    d->AddRect(at, ImVec2(at.x + 150, at.y + 82), theme::INK_FAINT, 6);
    for (int i = 0; i < 4; i++) {
        float y = at.y + 13 + 19 * i, x = at.x + 10;
        if (i == 0) { d->AddLine(ImVec2(x, y - 2), ImVec2(x + 26, y - 2), theme::RUST, 2.5f); d->AddLine(ImVec2(x, y + 3), ImVec2(x + 26, y + 3), theme::RUST, 2.5f); }
        if (i == 1) for (int s = 0; s < 4; s++) d->AddRectFilled(ImVec2(x + 7 * s, y - 3), ImVec2(x + 7 * s + 3, y + 3), theme::AMBER);
        if (i == 2) for (int s = 0; s < 2; s++) d->AddLine(ImVec2(x + 15 * s, y), ImVec2(x + 15 * s + 10, y), theme::ORANGE, 4);
        if (i == 3) { d->AddCircleFilled(ImVec2(x + 13, y), 7, theme::BROWN); d->AddLine(ImVec2(x + 10, y - 3), ImVec2(x + 16, y + 3), theme::PAPER, 2); d->AddLine(ImVec2(x + 10, y + 3), ImVec2(x + 16, y - 3), theme::PAPER, 2); }
        d->AddText(ImVec2(x + 36, y - 8), theme::BROWN, names[i]);
    }
}
}

void drawMap(App& app, ImVec2 corner, ImVec2 size) {
    ImGui::SetNextWindowPos(corner);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::vec(theme::PAPER));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##map", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    if (app.fit) { app.view = fitView(app.low, app.high, {corner.x, corner.y}, {size.x, size.y}, 46); app.fit = false; }
    app.view.middle = {corner.x + size.x / 2, corner.y + size.y / 2};
    handleMouse(app, size);
    if (app.showCritical && app.criticalAt != app.revision) { app.critical = app.planner.criticalRoads(); app.criticalAt = app.revision; }
    ImDrawList* d = ImGui::GetWindowDrawList();
    paperGrain(d, corner, size);
    drawPaths(app, d);
    drawRoutes(app, d);
    drawScenery(app, d);
    std::vector<Area> taken{{{corner.x + 12, corner.y + 12}, {corner.x + 162, corner.y + 94}}};    // the legend
    drawMarkers(app, d, taken);
    legend(d, ImVec2(corner.x + 12, corner.y + 12));
    d->AddText(ImVec2(corner.x + 12, corner.y + size.y - 24), theme::INK_SOFT, "Drag to move, scroll to zoom, click for details");
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
