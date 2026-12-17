// Right panel: shelters, unserved people, and whatever is selected on the map.
#include <algorithm>
#include <cstdio>
#include "app.h"
#include "theme.h"

namespace {
// Name and count on one line, a thin bar below; the whole row selects the shelter.
void shelterRow(App& app, int i) {
    const Location& l = app.planner.locs[i];
    const double percent = app.planner.used(i);
    const std::string name = pretty(l.name);
    char count[48];
    std::snprintf(count, sizeof count, "%d / %d", l.occupancy, l.capacity);
    const char* note = !l.usable() ? "Unsafe, do not use" : percent >= 99.9 ? "Full" : percent >= 75 ? "Nearly full" : "";

    ImGui::PushID(i);
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x, line = ImGui::GetTextLineHeight();
    const float height = line + 22 + (*note ? line + 2 : 0);
    if (ImGui::InvisibleButton("row", ImVec2(width, height))) app.select(i);
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (app.place == i || ImGui::IsItemHovered())
        d->AddRectFilled(start, ImVec2(start.x + width, start.y + height), app.place == i ? theme::MINT : theme::MINT_PALE, 6);
    const float x = start.x + 6, right = start.x + width - 6, bar = start.y + line + 9;
    d->AddText(ImVec2(x, start.y + 4), theme::BROWN, name.c_str());
    d->AddText(ImVec2(right - ImGui::CalcTextSize(count).x, start.y + 4), theme::BROWN, count);
    d->AddRectFilled(ImVec2(x, bar), ImVec2(right, bar + 7), theme::SHADE, 4);
    if (l.occupancy > 0) {
        const float filled = (right - x) * float(std::min(percent, 100.0) / 100.0);
        d->AddRectFilled(ImVec2(x, bar), ImVec2(x + std::max(filled, 7.0f), bar + 7), percent >= 99.9 ? theme::BROWN : theme::RUST, 4);
    }
    if (*note) d->AddText(ImVec2(x, bar + 10), theme::BROWN, note);
    ImGui::PopID();
}

void shelterGauges(App& app) {
    int taken = 0, room = 0;
    for (int i = 0; i < app.planner.locs.size(); i++) {
        if (!app.planner.isShelter(i)) continue;
        taken += app.planner.locs[i].occupancy;
        if (app.planner.locs[i].usable()) room += app.planner.locs[i].capacity;
    }
    ImGui::SeparatorText("Shelters");
    ImGui::Text("%d people placed", taken);
    ImGui::TextDisabled("%d places in safe shelters", room);
    if (taken == 0) ImGui::TextWrapped("Nobody is evacuating. Use Evacuate at the top.");
    ImGui::Spacing();
    for (int i = 0; i < app.planner.locs.size(); i++)
        if (app.planner.isShelter(i)) shelterRow(app, i);
}

void unservedList(App& app) {
    if (app.planner.unserved.size() == 0) return;
    ImGui::SeparatorText("No shelter for");
    for (const Unserved& u : app.planner.unserved) {
        ImGui::TextColored(theme::vec(theme::RUST), "%s: %d people", pretty(app.planner.locs[u.loc].name).c_str(), u.people);
        ImGui::TextWrapped("%s", pretty(u.reason).c_str());
    }
}

void shelterControls(App& app, int s) {
    const Location& l = app.planner.locs[s];
    if (app.capacityFor != s) { app.capacityFor = s; app.capacity = l.capacity; }
    ImGui::InputInt("Capacity", &app.capacity);
    if (ImGui::Button("Apply capacity")) app.done(app.planner.setCapacity(s, app.capacity), "Capacity changed. Plan recalculated.");
    bool safe = app.planner.locs[s].safe;
    if (ImGui::Checkbox("Declared safe", &safe)) app.done(app.planner.setSafe(s, safe), "Shelter updated. Plan recalculated.");
}

void buildingControls(App& app, int b) {
    bool hold = app.planner.locs[b].hold;
    if (ImGui::Checkbox("Cancel its allocation (hold)", &hold)) app.done(app.planner.setHold(b, hold), "Updated. Plan recalculated.");
    int chosen = app.planner.locs[b].preferred;
    const std::string current = chosen == -1 ? "Automatic" : pretty(app.planner.locs[chosen].name);
    if (ImGui::BeginCombo("Shelter", current.c_str())) {
        if (ImGui::Selectable("Automatic", chosen == -1)) app.done(app.planner.setPreferred(b, -1), "Back to automatic.");
        for (int i = 0; i < app.planner.locs.size(); i++)
            if (app.planner.isShelter(i) && ImGui::Selectable(pretty(app.planner.locs[i].name).c_str(), chosen == i))
                app.done(app.planner.setPreferred(b, i), "Shelter chosen. Plan recalculated.");
        ImGui::EndCombo();
    }
    if (app.planner.locs[b].evacuating && ImGui::Button("All-clear: people may return"))
        app.done(app.planner.allClear(b), "All-clear given.", "Refused: an incident is still active here.");
    for (const Allocation& a : app.planner.plan) {
        if (a.from != b) continue;
        ImGui::Separator();
        ImGui::TextColored(theme::vec(theme::RUST), "%d people to %s", a.people, pretty(app.planner.locs[a.to].name).c_str());
        ImGui::Text("Walk %d s, with queueing %d s", int(a.walk), int(a.total));
        ImGui::TextWrapped("Why: %s", pretty(a.note).c_str());
    }
}

void routesFrom(App& app, int from) {
    if (!ImGui::TreeNode("Best route to each shelter")) return;
    DynArray<double> dist;
    DynArray<int> parent, path;
    app.planner.graph.dijkstra(from, dist, parent);
    for (int i = 0; i < app.planner.locs.size(); i++) {
        if (!app.planner.isShelter(i) || dist[i] >= UNREACHABLE) continue;
        Graph::route(parent, i, path);
        std::string line;
        for (int k = 0; k < path.size(); k++) line += (k ? " > " : "") + app.planner.locs[path[k]].code;
        ImGui::TextColored(theme::vec(theme::BROWN), "%s (cost %d s)", pretty(app.planner.locs[i].name).c_str(), int(dist[i]));
        ImGui::TextWrapped("%s", line.c_str());
    }
    ImGui::TreePop();
}

void selectedRoad(App& app) {
    static const char* names[] = {"OPEN", "CONGESTED", "HAZARDOUS", "BLOCKED"};
    const Road& r = app.planner.graph.at(app.roadU, app.roadV);
    ImGui::SeparatorText("Selected path");
    ImGui::TextWrapped("%s  -  %s", pretty(app.planner.locs[app.roadU].name).c_str(), pretty(app.planner.locs[app.roadV].name).c_str());
    ImGui::Text("Walk %d s, %d people/min", r.cost, r.capacity);
    ImGui::Text("People routed over it: %d", r.load);
    ImGui::Text("Condition now: %s", statusName(app.planner.graph.effective(app.roadU, app.roadV)));
    int status = r.status;
    if (ImGui::Combo("Reported", &status, names, 4))
        app.done(app.planner.setRoad(app.roadU, app.roadV, Status(status)), "Path updated. Plan recalculated.");
}

void selectedPlace(App& app) {
    const int i = app.place;
    const Location& l = app.planner.locs[i];
    ImGui::SeparatorText("Selected place");
    ImGui::TextWrapped("%s (%s)", pretty(l.name).c_str(), l.code.c_str());
    ImGui::TextDisabled("%s, %d people", l.type.c_str(), l.population);
    ImGui::PushID("selected");
    if (app.planner.isShelter(i)) shelterControls(app, i);
    else {
        if (l.population > 0) buildingControls(app, i);
        routesFrom(app, i);
    }
    ImGui::PopID();
}
}

void drawDetails(App& app, ImVec2 corner, ImVec2 size) {
    ImGui::SetNextWindowPos(corner);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("##right", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (app.place != -1) selectedPlace(app);
    else if (app.roadU != -1) selectedRoad(app);
    unservedList(app);
    shelterGauges(app);
    ImGui::End();
}
