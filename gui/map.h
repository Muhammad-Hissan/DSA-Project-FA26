// Shared by the three map files.
#pragma once
#include <vector>
#include "app.h"
#include "theme.h"

inline ImVec2 screenOf(const App& app, Point ground) { Point p = app.view.toScreen(ground); return ImVec2(p.x, p.y); }
inline ImVec2 px(const App& app, int id) { return screenOf(app, app.at[id]); }
// Drawing size in pixels per "drawing metre": follows the zoom but never shrinks to nothing.
inline float inkScale(const App& app) { return std::max(app.view.scale, 0.75f); }

void drawPaths(const App& app, ImDrawList* d);
void drawRoutes(const App& app, ImDrawList* d);
void drawScenery(const App& app, ImDrawList* d);
void drawMarkers(const App& app, ImDrawList* d, std::vector<Area>& taken);
