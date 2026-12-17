// Top bar and message strip (bottom).
#include <sstream>
#include "app.h"
#include "theme.h"

namespace {
const ImGuiWindowFlags FIXED = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus;

void orderButton(App& app, const char* label, Scope scope) {
    bool current = app.planner.scope == scope;
    if (current) ImGui::PushStyleColor(ImGuiCol_Button, theme::vec(theme::BROWN));
    if (current) ImGui::PushStyleColor(ImGuiCol_Text, theme::vec(theme::PAPER));
    if (ImGui::Button(label)) {
        app.planner.orderEvacuation(scope);
        app.done(true, "Evacuation order updated: " + std::to_string(app.planner.plan.size()) + " groups assigned.");
    }
    if (current) ImGui::PopStyleColor(2);
    ImGui::SameLine();
}
}

void drawTopBar(App& app, ImVec2 size) {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("##top", nullptr, FIXED | ImGuiWindowFlags_NoScrollbar);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(theme::vec(theme::RUST), "CAMPUS EVACUATION PLANNER");
    ImGui::SameLine(0, 24);
    ImGui::TextDisabled("Evacuate:");
    ImGui::SameLine();
    orderButton(app, "Nobody", NONE);
    orderButton(app, "Incident buildings", INCIDENTS_ONLY);
    orderButton(app, "Whole campus", WHOLE_CAMPUS);
    ImGui::SameLine(0, 24);
    if (ImGui::Button("Undo")) {
        std::ostringstream said;
        bool ok = app.planner.undo(said);
        app.capacityFor = -1;
        app.done(ok, said.str(), said.str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Reports")) app.showReports = !app.showReports;
    ImGui::SameLine();
    if (ImGui::Button("Save")) ImGui::OpenPopup("save");
    if (ImGui::BeginPopup("save")) {
        ImGui::InputText("File", app.saveName, sizeof app.saveName);
        if (ImGui::Button("Save situation")) {
            app.done(app.planner.save(app.saveName), std::string("Saved to ") + app.saveName,
                     "Could not save (the original dataset is never overwritten).");
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Fit map")) app.fit = true;
    ImGui::SameLine();
    ImGui::Checkbox("Weak paths", &app.showCritical);
    ImGui::SameLine();
    if (ImGui::Checkbox("Tilted view", &app.tilted)) applyView(app);
    ImGui::End();
}

void drawMessage(App& app, ImVec2 corner, ImVec2 size) {
    ImGui::SetNextWindowPos(corner);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("##message", nullptr, FIXED);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::vec(app.failed ? theme::RUST : theme::BROWN));
    ImGui::TextWrapped("%s", app.message.c_str());
    ImGui::PopStyleColor();
    ImGui::End();
}
