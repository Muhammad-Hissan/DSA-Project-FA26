// Everything the window shows. All decisions still come from the Planner; this only holds what is selected.
#pragma once
#include <memory>
#include <string>
#include "api.h"   // Planner and the Coordinates reader
#include "bench.h"
#include "geometry.h"
#include "imgui.h"

// The dataset stores names with underscores; show them with spaces.
inline std::string pretty(std::string name) {
    for (char& c : name) if (c == '_') c = ' ';
    return name;
}

struct App {
    Planner planner;
    Coordinates xy;
    DynArray<Point> ground;      // position of each location in metres, north up
    DynArray<Point> groundTrees;
    DynArray<Point> at;          // the same positions as the current view draws them
    bool tilted = false;         // flat plan by default; true draws the angled view
    Point low{0, 0}, high{1, 1}; // box around the campus
    DynArray<Point> trees;       // scenery only

    View view;
    bool fit = true;             // refit the map on the next frame
    int place = -1;              // selected location
    int roadU = -1, roadV = -1;  // selected road

    bool showReports = false, showCritical = false;
    int revision = 0;            // bumps after every change so cached results are rebuilt
    DynArray<Task> critical;
    int criticalAt = -1;

    std::string message = "Click a place or a path on the map to see its details.";
    bool failed = false;
    ImFont* mono = nullptr;

    // New incident form
    int kind = 0, severity = 3, affected = 20;
    char saveName[128] = "saved_state.txt";
    int capacity = 0, capacityFor = -1;

    // Report the outcome of an operator action.
    void done(bool ok, const std::string& good, const std::string& bad = "Rejected: nothing changed.") {
        failed = !ok;
        message = ok ? good : bad;
        if (ok) revision++;
    }
    void select(int location) { place = location; roadU = roadV = -1; }
};

// How a ground point is drawn in the current view.
inline Point project(const App& app, Point p) { return app.tilted ? isometric(p) : p; }

// Redo the drawn positions after loading or after switching views.
inline void applyView(App& app) {
    app.at.clear();
    app.trees.clear();
    for (int i = 0; i < app.ground.size(); i++) {
        Point p = project(app, app.ground[i]);
        app.at.push(p);
        app.low = i ? Point{std::min(app.low.x, p.x), std::min(app.low.y, p.y)} : p;
        app.high = i ? Point{std::max(app.high.x, p.x), std::max(app.high.y, p.y)} : p;
    }
    for (const Point& t : app.groundTrees) app.trees.push(project(app, t));
    app.fit = true;
}

bool loadApp(App& app, const std::string& dataset, const std::string& csv, std::string& error);
void drawMap(App& app, ImVec2 corner, ImVec2 size);
void drawTopBar(App& app, ImVec2 size);
void drawIncidents(App& app, ImVec2 corner, ImVec2 size);
void drawDetails(App& app, ImVec2 corner, ImVec2 size);
void drawMessage(App& app, ImVec2 corner, ImVec2 size);
void drawReports(App& app);
