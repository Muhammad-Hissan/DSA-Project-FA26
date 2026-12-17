// Left panel: report form, rescue teams and the incident cards, most urgent first.
#include <cstdio>
#include <sstream>
#include "app.h"
#include "text.h"
#include "theme.h"

namespace {
const float PAD = 10, BADGE = 30, ACTION = 30;

// Severity as a number on a coloured disc, so it never depends on colour alone.
void badge(ImDrawList* d, ImVec2 centre, int severity) {
    ImU32 fill = severity >= 4 ? theme::RUST : severity == 3 ? theme::ORANGE : theme::AMBER;
    char number[4];
    std::snprintf(number, sizeof number, "%d", severity);
    ImVec2 size = ImGui::CalcTextSize(number);
    d->AddCircleFilled(centre, BADGE / 2, fill);
    d->AddText(ImVec2(centre.x - size.x / 2, centre.y - size.y / 2), severity >= 4 ? theme::PAPER : theme::BROWN, number);
}

// The whole card selects the incident. Its buttons appear once selected, or while a team is out.
void incidentCard(App& app, int index) {
    const Incident in = app.planner.incidents[index];   // copy: the buttons below change the list
    ImGui::PushID(in.id);
    const bool selected = app.place == in.loc, sent = in.state == DISPATCHED;
    const std::string place = pretty(app.planner.locs[in.loc].name);
    const std::string about = sentence(in.kind) + ", " + std::to_string(in.affected) + " affected";
    const std::string state = sent ? std::string(app.planner.teams[in.team].code.c_str()) + " on the way" : "Waiting for a team";

    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x, left = PAD * 2 + BADGE, wrap = width - left - PAD;
    const float line = ImGui::GetTextLineHeight();
    const float placeHeight = ImGui::CalcTextSize(place.c_str(), nullptr, false, wrap).y;
    const float height = PAD * 2 + placeHeight + 2 * (line + 4) + (selected || sent ? ACTION + 6 : 0);

    ImGui::SetNextItemAllowOverlap();
    if (ImGui::InvisibleButton("card", ImVec2(width, height))) app.select(in.loc);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 end(start.x + width, start.y + height);
    d->AddRectFilled(start, end, selected ? theme::MINT : hovered ? theme::MINT_PALE : theme::PAPER, 8);
    d->AddRect(start, end, selected ? theme::BROWN : theme::INK_FAINT, 8, 0, selected ? 1.5f : 1.0f);
    badge(d, ImVec2(start.x + PAD + BADGE / 2, start.y + PAD + BADGE / 2), in.severity);

    float y = start.y + PAD;
    d->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(start.x + left, y), theme::BROWN, place.c_str(), nullptr, wrap);
    y += placeHeight + 4;
    d->AddText(ImVec2(start.x + left, y), selected ? theme::BROWN : theme::INK_SOFT, about.c_str());
    y += line + 4;
    d->AddText(ImVec2(start.x + left, y), sent ? theme::BROWN : theme::INK_SOFT, state.c_str());

    if (selected || sent) {
        ImGui::SetCursorScreenPos(ImVec2(start.x + left, y + line + 6));
        const float half = (wrap - ImGui::GetStyle().ItemSpacing.x) / 2;    // two buttons fit side by side
        if (sent) {
            if (ImGui::Button("Complete", ImVec2(half, ACTION)))
                app.done(app.planner.complete(in.id), "Incident " + std::to_string(in.id) + " completed.");
            ImGui::SameLine();
        }
        if (ImGui::Button("Cancel", ImVec2(half, ACTION)))
            app.done(app.planner.cancel(in.id), "Incident " + std::to_string(in.id) + " cancelled.");
        ImGui::SetCursorScreenPos(ImVec2(start.x, end.y));
        ImGui::Dummy(ImVec2(width, 0));
    }
    ImGui::PopID();
}

void incidentForm(App& app) {
    static const char* kinds[] = {"FIRE", "GAS_LEAK", "MEDICAL", "STRUCTURAL", "WEATHER"};
    if (app.place == -1) { ImGui::TextDisabled("Click a place on the map first."); return; }
    ImGui::TextWrapped("At %s", pretty(app.planner.locs[app.place].name).c_str());
    ImGui::PushItemWidth(-80);
    if (ImGui::BeginCombo("Type", sentence(kinds[app.kind]).c_str())) {
        for (int i = 0; i < 5; i++)
            if (ImGui::Selectable(sentence(kinds[i]).c_str(), app.kind == i)) app.kind = i;
        ImGui::EndCombo();
    }
    ImGui::SliderInt("Severity", &app.severity, 1, 5);
    ImGui::InputInt("Affected", &app.affected);
    ImGui::PopItemWidth();
    if (ImGui::Button("Register incident", ImVec2(-1, 34))) {
        int id = app.planner.registerIncident(app.place, kinds[app.kind], app.severity, app.affected);
        app.done(id != -1, "Registered incident #" + std::to_string(id) + ".", "Rejected: check the number affected.");
    }
}

void teamList(App& app) {
    for (const Team& t : app.planner.teams) {
        ImGui::Text("%s", t.code.c_str());
        ImGui::SameLine(70);
        ImGui::TextDisabled("%s", t.job == -1 ? "Free" : "Busy");
        ImGui::SameLine(120);
        ImGui::TextWrapped("%s", pretty(app.planner.locs[t.loc].name).c_str());
    }
}

// The one filled button in the panel.
void dispatchButton(App& app) {
    ImGui::PushStyleColor(ImGuiCol_Button, theme::vec(theme::BROWN));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::vec(theme::INK_SOFT));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::vec(theme::RUST));
    ImGui::PushStyleColor(ImGuiCol_Text, theme::vec(theme::PAPER));
    if (ImGui::Button("Send a team to the most urgent", ImVec2(-1, 38))) {
        std::ostringstream said;
        bool ok = app.planner.dispatch(said);
        app.done(ok, said.str(), said.str());
    }
    ImGui::PopStyleColor(4);
}
}

void drawIncidents(App& app, ImVec2 corner, ImVec2 size) {
    ImGui::SetNextWindowPos(corner);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("##left", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (ImGui::CollapsingHeader("Report a new incident")) incidentForm(app);
    if (ImGui::CollapsingHeader("Rescue teams")) teamList(app);
    DynArray<int> order;
    for (int i = 0; i < app.planner.incidents.size(); i++) {
        IncidentState s = app.planner.incidents[i].state;
        if (s == PENDING || s == DISPATCHED) order.push(i);
    }
    mergeSort(order, [&](int x, int y) { return priorityKey(app.planner.incidents[x]) > priorityKey(app.planner.incidents[y]); });
    ImGui::Spacing();
    dispatchButton(app);
    ImGui::Spacing();
    ImGui::Text("%d open incidents", order.size());
    ImGui::TextDisabled("Most urgent first. Number = severity.");
    if (order.size() == 0) ImGui::TextWrapped("All clear. Report a new incident above.");
    for (int i : order) incidentCard(app, i);
    ImGui::End();
}
