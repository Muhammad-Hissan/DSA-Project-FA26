// The one place colours are defined: the warm site-analysis palette.
#pragma once
#include "imgui.h"

namespace theme {
const ImU32 PAPER = IM_COL32(0xF5, 0xF5, 0xF5, 255);
const ImU32 MINT = IM_COL32(0xC3, 0xDD, 0xDA, 255);
const ImU32 ORANGE = IM_COL32(0xE9, 0x76, 0x30, 255);
const ImU32 AMBER = IM_COL32(0xF0, 0xA7, 0x42, 255);
const ImU32 RUST = IM_COL32(0xBE, 0x5E, 0x3A, 255);
const ImU32 BROWN = IM_COL32(0x60, 0x3B, 0x30, 255);   // ink: text and outlines
// Tints mixed from the six above.
const ImU32 INK_SOFT = IM_COL32(0x80, 0x60, 0x56, 255);
const ImU32 INK_FAINT = IM_COL32(0x60, 0x3B, 0x30, 70);
const ImU32 PANEL = IM_COL32(0xFC, 0xFB, 0xFA, 255);
const ImU32 MINT_PALE = IM_COL32(0xE0, 0xED, 0xEB, 255);
const ImU32 SHADE = IM_COL32(0xE4, 0xD9, 0xD3, 255);    // shaded wall

inline ImVec4 vec(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

inline void apply() {
    ImGuiStyle& s = ImGui::GetStyle();
    ImGui::StyleColorsLight();
    s.WindowRounding = 0; s.FrameRounding = 6; s.GrabRounding = 6; s.PopupRounding = 8; s.TabRounding = 6;
    s.WindowPadding = ImVec2(14, 12); s.ItemSpacing = ImVec2(8, 7); s.FramePadding = ImVec2(9, 5);
    s.WindowBorderSize = 1; s.FrameBorderSize = 1;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = vec(BROWN); c[ImGuiCol_TextDisabled] = vec(INK_SOFT);
    c[ImGuiCol_WindowBg] = c[ImGuiCol_PopupBg] = vec(PANEL); c[ImGuiCol_Border] = vec(IM_COL32(0x60, 0x3B, 0x30, 60));
    c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = c[ImGuiCol_Header] = c[ImGuiCol_Tab] = vec(MINT_PALE);
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_TabHovered] = vec(MINT);
    c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_TabSelected] = vec(MINT);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = vec(MINT);
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = vec(RUST);
    c[ImGuiCol_Separator] = vec(INK_FAINT);
    c[ImGuiCol_ScrollbarBg] = vec(PANEL); c[ImGuiCol_ScrollbarGrab] = vec(SHADE);
    c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = vec(INK_SOFT);
    c[ImGuiCol_TextSelectedBg] = vec(IM_COL32(0xF0, 0xA7, 0x42, 110));
    c[ImGuiCol_NavCursor] = vec(RUST);
}
}
