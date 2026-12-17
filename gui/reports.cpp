// The Reports window: the Planner's own text reports, one per tab, plus the tree figures and benchmark.
#include <sstream>
#include "app.h"

namespace {
const int TABS = 8;
const char* const NAMES[TABS] = {"Assignments", "Incidents", "Shelters", "Teams", "Bottlenecks", "Weak paths", "Risk", "Cut off"};

std::string build(App& app, int tab) {
    Planner& p = app.planner;
    std::ostringstream o;
    switch (tab) {
        case 0: p.reportPlan(o); p.reportClearance(o); p.reportUnserved(o); break;
        case 1: p.reportIncidents(o); break;
        case 2: p.reportShelters(o); break;
        case 3: p.reportTeams(o); break;
        case 4: p.reportBottlenecks(o); break;
        case 5: p.reportCritical(o); break;
        case 6: p.reportRisk(o); break;
        default: p.reportDisconnected(o); break;
    }
    return o.str();
}

void monoText(App& app, const std::string& text) {
    ImGui::BeginChild("text", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    if (app.mono) ImGui::PushFont(app.mono, 0.0f);
    ImGui::TextUnformatted(text.c_str());
    if (app.mono) ImGui::PopFont();
    ImGui::EndChild();
}
}

void drawReports(App& app) {
    if (!app.showReports) return;
    static std::string cache, timings;
    static int cachedTab = -1, cachedRevision = -1;
    ImGui::SetNextWindowSize(ImVec2(720, 480), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x / 2 - 360, 90), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Reports", &app.showReports, ImGuiWindowFlags_NoCollapse) && ImGui::BeginTabBar("reports")) {
        for (int tab = 0; tab < TABS; tab++) {
            if (!ImGui::BeginTabItem(NAMES[tab])) continue;
            if (tab != cachedTab || app.revision != cachedRevision) {
                cache = build(app, tab);
                cachedTab = tab;
                cachedRevision = app.revision;
            }
            monoText(app, cache);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Data structures")) {
            const Planner& p = app.planner;
            ImGui::Text("Location index (AVL): %d keys, height %d, rotations %d", p.locIndex.size(), p.locIndex.height(), p.locIndex.rotations);
            ImGui::Text("Active incident index: %d keys, height %d, rotations %d", p.incidentIndex.size(), p.incidentIndex.height(), p.incidentIndex.rotations);
            if (ImGui::Button("Run benchmark")) { std::ostringstream o; benchmark(o); timings = o.str(); }
            monoText(app, timings);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}
