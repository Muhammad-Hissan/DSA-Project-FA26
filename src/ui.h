// ui.h - how the terminal looks: the Tokyo Night Storm colours, boxes, bars and the menu. No decisions are made here.
#pragma once // include only once
#include <cstdlib> // std::getenv and std::atoi
#ifdef _WIN32 // Windows needs to be asked before it understands colour codes
#define WIN32_LEAN_AND_MEAN // include only the basic Windows declarations
#define NOMINMAX // stop Windows from redefining min and max
#include <windows.h> // console settings
#include <io.h> // _isatty
#else // Linux and macOS
#include <unistd.h> // isatty
#endif // end of platform choice
#include "planner.h" // the data shown in the status panel

namespace ui { // keeps short names such as "red" from clashing with anything else

inline bool colour = false; // stays false for pipes and files, so saved output contains no strange codes

inline void start() { // call once: decide whether to use colour
#ifdef _WIN32 // Windows version
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE); // the console
    DWORD mode = 0; // its current settings
    bool ready = _isatty(_fileno(stdout)) && GetConsoleMode(out, &mode) && SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING); // switch on colour codes
    SetConsoleOutputCP(CP_UTF8); // so that box-drawing characters display correctly
#else // Linux and macOS version
    bool ready = isatty(STDOUT_FILENO); // true only when a person is looking at a terminal
#endif // end of platform choice
    colour = ready && !std::getenv("NO_COLOR"); // NO_COLOR is the common way users opt out
} // end of start

// The Tokyo Night Storm palette, as red;green;blue values.
const char* const TEXT = "192;202;245"; // normal foreground  #c0caf5
const char* const DIM = "86;95;137"; // comments and borders  #565f89
const char* const RED = "247;118;142"; // danger              #f7768e
const char* const ORANGE = "255;158;100"; // hazard          #ff9e64
const char* const YELLOW = "224;175;104"; // waiting         #e0af68
const char* const GREEN = "158;206;106"; // good             #9ece6a
const char* const CYAN = "125;207;255"; // routes and input  #7dcfff
const char* const BLUE = "122;162;247"; // headings          #7aa2f7
const char* const PURPLE = "187;154;247"; // titles and keys #bb9af7

inline string paint(const char* rgb, const string& text, bool bold = false) { // wrap text in a colour
    if (!colour) return text; // plain mode
    return string("\x1b[") + (bold ? "1;" : "") + "38;2;" + rgb + "m" + text + "\x1b[0m"; // 24-bit colour code, then reset
} // end of paint
inline string repeat(const string& piece, int times) { // draw lines and bars from one character
    string out; // result
    for (int i = 0; i < times; i++) out += piece; // add it again and again
    return out; // the finished run
} // end of repeat
inline string pad(const string& text, int width) { // fill with spaces to a fixed width (text must be plain ASCII)
    return (int)text.size() < width ? text + string(width - text.size(), ' ') : text; // never cuts text
} // end of pad

const int WIDTH = 76; // inner width of boxes, chosen to fit an 80-column terminal

inline string edge(const string& left, const string& right) { return paint(DIM, left + repeat("─", WIDTH) + right) + "\n"; } // top, middle or bottom border
inline string row(const string& styled, int visible) { // one line inside a box; "visible" is its length without colour codes
    return paint(DIM, "│") + styled + string(visible < WIDTH ? WIDTH - visible : 0, ' ') + paint(DIM, "│") + "\n"; // pad to the right border
} // end of row
inline string section(const string& title) { // a heading above a report
    int rest = WIDTH - (int)title.size() - 2; // how much line is left after the title
    return "\n" + paint(DIM, "── ") + paint(BLUE, title, true) + " " + paint(DIM, repeat("─", rest > 0 ? rest : 0)) + "\n"; // title set into a rule
} // end of section
inline string bar(double percent) { // a 20-cell gauge that turns yellow, then red, as a shelter fills
    int filled = (int)(percent / 5.0 + 0.5); // one cell per 5 percent
    if (filled > 20) filled = 20; // never longer than the gauge
    const char* shade = percent >= 99.9 ? RED : percent >= 75 ? YELLOW : GREEN; // colour by how full
    return paint(shade, repeat("█", filled)) + paint(DIM, repeat("░", 20 - filled)); // full cells then empty cells
} // end of bar

inline void replaceAll(string& line, const string& word, const char* rgb) { // colour every occurrence of a keyword
    const string styled = paint(rgb, word, true); // the coloured form
    for (size_t at = line.find(word); at != string::npos; at = line.find(word, at + styled.size())) line.replace(at, word.size(), styled); // swap each one
} // end of replaceAll
inline string tint(const string& report) { // colour the Planner's plain-text reports without changing what they say
    std::istringstream in(report); // read it line by line
    string line, out; // current line and the result
    while (std::getline(in, line)) { // each line
        if (line.rfind("  why:", 0) == 0) line = paint(DIM, line); // explanations are quieter
        else if (line.rfind("  route:", 0) == 0) { // routes
            replaceAll(line, " > ", CYAN); // highlight the arrows
            replaceAll(line, "route:", DIM); // quieten the label
        } else { // everything else
            const size_t percent = line.find('%'); // shelter lines carry a percentage
            double value = -1; // none yet
            if (percent != string::npos) value = std::atof(line.c_str() + line.find_last_of(' ', percent)); // the number before the sign
            replaceAll(line, "UNSAFE", RED); // closed shelter
            replaceAll(line, "BLOCKED", RED); // closed road
            replaceAll(line, "HAZARDOUS", ORANGE); // dangerous road
            replaceAll(line, "CONGESTED", YELLOW); // slow road
            replaceAll(line, "OPEN", GREEN); // normal road
            replaceAll(line, "PENDING", YELLOW); // waiting incident
            replaceAll(line, "DISPATCHED", BLUE); // incident being handled
            replaceAll(line, "FREE", GREEN); // available team
            replaceAll(line, "unserved", RED); // people without a shelter
            replaceAll(line, "is cut off", RED); // unreachable place
            replaceAll(line, "waits", YELLOW); // no team available
            replaceAll(line, " -> ", PURPLE); // from building to shelter
            if (value >= 0) line += "  " + bar(value); // add the gauge
        } // end of choice
        out += line + "\n"; // keep the line
    } // end of loop
    return out; // the coloured report
} // end of tint

inline string banner() { // shown once when the program starts
    const string title = "CAMPUS EMERGENCY EVACUATION & RESCUE PLANNER"; // main title
    const string sub = "CS221 Data Structures & Algorithms  -  GIKI campus"; // subtitle
    int a = (WIDTH - (int)title.size()) / 2, b = (WIDTH - (int)sub.size()) / 2; // margins that centre each line
    return "\n" + edge("╭", "╮") + row(string(a, ' ') + paint(PURPLE, title, true), a + (int)title.size()) // top and title
         + row(string(b, ' ') + paint(DIM, sub), b + (int)sub.size()) + edge("╰", "╯"); // subtitle and bottom
} // end of banner

inline string dashboard(const Planner& p) { // live summary shown above the menu
    int active = 0, freeTeams = 0, sheltered = 0, missing = 0; // the four figures
    for (int i = 0; i < p.incidents.size(); i++) active += p.incidents[i].state == PENDING || p.incidents[i].state == DISPATCHED; // open incidents
    for (int i = 0; i < p.teams.size(); i++) freeTeams += p.teams[i].job == -1; // available teams
    for (int i = 0; i < p.locs.size(); i++) sheltered += p.locs[i].occupancy; // people in shelters
    for (int i = 0; i < p.unserved.size(); i++) missing += p.unserved[i].people; // people without one
    const char* modes[] = {"STANDING BY", "INCIDENT BUILDINGS", "WHOLE CAMPUS"}; // same order as the Scope enum
    string out, line; // coloured text, and its plain copy used to measure the width
    auto add = [&](const string& label, const string& value, const char* rgb) { // append one "label value" pair
        out += "  " + paint(DIM, label) + " " + paint(rgb, value, true); // coloured
        line += "  " + label + " " + value; // plain
    }; // end of add
    add("MODE", modes[p.scope], p.scope == NONE ? GREEN : RED); // evacuation order
    add("INCIDENTS", std::to_string(active), active ? YELLOW : GREEN); // how many are open
    add("TEAMS FREE", std::to_string(freeTeams) + "/" + std::to_string(p.teams.size()), freeTeams ? GREEN : RED); // resources
    add("SHELTERED", std::to_string(sheltered), CYAN); // progress
    if (missing) add("UNSERVED", std::to_string(missing), RED); // only shown when it matters
    return row(out, (int)line.size()); // placed inside the menu box
} // end of dashboard

inline string menu(const Planner& p) { // the whole menu screen
    const char* heads[] = {"VIEW", "RESPOND", "CONTROL"}; // column titles
    const char* items[3][7] = { // numbers match the choices handled in main.cpp
        {" 1 Routes from a place", " 3 All reports", " 4 Incident queue", "15 AVL tree demo", "16 Benchmark", "18 Save situation", " 0 Exit"}, // looking
        {" 2 Order evacuation", " 5 Dispatch next", " 6 Complete incident", " 7 Register incident", " 8 Cancel incident", "17 All-clear", ""}, // acting
        {" 9 Road status", "10 Shelter capacity", "11 Shelter safety", "12 Cancel / restore", "13 Choose shelter", "14 Undo", ""}}; // changing
    const int column = 25; // width of each column
    string out = "\n" + edge("╭", "╮") + dashboard(p) + edge("├", "┤"); // status panel
    string head; // the titles row
    for (int c = 0; c < 3; c++) head += paint(BLUE, pad(string("  ") + heads[c], column), true); // three headings
    out += row(head, 3 * column); // add it
    for (int r = 0; r < 7; r++) { // each menu line
        string line; // its coloured text
        for (int c = 0; c < 3; c++) { // each column
            const string item = pad(string(" ") + items[c][r], column); // fixed width
            line += paint(PURPLE, item.substr(0, 3), true) + paint(TEXT, item.substr(3)); // number in purple, label in white
        } // end of columns
        out += row(line, 3 * column); // add the line
    } // end of rows
    return out + edge("╰", "╯"); // close the box
} // end of menu

} // end of namespace ui
