// Desktop window for the evacuation planner (Dear ImGui + GLFW + OpenGL).
// Usage: planner_gui [dataset.txt] [locations.csv]   (--shot file.tga [--demo] [--reports] saves one picture and exits)
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>
#define GL_SILENCE_DEPRECATION
#include <GLFW/glfw3.h>
#include "app.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "theme.h"
#include <vector>

#ifndef GL_BGR
#define GL_BGR 0x80E0
#endif

namespace fs = std::filesystem;

// Positions for the illustrated map: tilted, with crowded drawings nudged apart and trees in the gaps.
static void layOut(App& app, double lat0, double lon0) {
    const int count = app.planner.locs.size();
    std::vector<Point> ground(count);
    std::unique_ptr<bool[]> movable(new bool[count]);
    for (int i = 0; i < count; i++) {
        ground[i] = toMetres(app.xy.lat[i], app.xy.lon[i], lat0, lon0);
        movable[i] = app.planner.locs[i].type != "JUNCTION";
    }
    spreadApart(ground.data(), movable.get(), count, 22);    // only nudge drawings that truly collide
    Point low = ground[0], high = ground[0];
    for (int i = 0; i < count; i++) {
        low = {std::min(low.x, ground[i].x), std::min(low.y, ground[i].y)};
        high = {std::max(high.x, ground[i].x), std::max(high.y, ground[i].y)};
        app.ground.push(ground[i]);
    }
    const Graph& g = app.planner.graph;
    unsigned seed = 11;    // fixed, so the picture is the same every run
    auto chance = [&]() { seed = seed * 1103515245u + 12345u; return float((seed >> 16) & 0x7fff) / 32767.0f; };
    for (int clump = 0; clump < 210; clump++) {
        Point middle{low.x - 50 + chance() * (high.x - low.x + 100), low.y - 50 + chance() * (high.y - low.y + 100)};
        for (int n = 1 + int(chance() * 3.5f); n > 0; n--) {
            Point t{middle.x + (chance() - 0.5f) * 24, middle.y + (chance() - 0.5f) * 24};
            bool clear = true;
            for (int i = 0; i < count && clear; i++) clear = !movable[i] || std::hypot(t.x - ground[i].x, t.y - ground[i].y) > 36;
            for (int u = 0; u < count && clear; u++)
                for (int v : g.neighbours(u))
                    if (segmentDistance(t, ground[u], ground[v]) < 17) { clear = false; break; }
            if (clear) app.groundTrees.push(t);
        }
    }
    applyView(app);
}

bool loadApp(App& app, const std::string& dataset, const std::string& csv, std::string& error) {
    if (!app.planner.load(dataset, error)) return false;
    app.xy.load(app.planner, csv);
    double lat0 = 0, lon0 = 0;
    int known = 0;
    for (int i = 0; i < app.planner.locs.size(); i++)
        if (app.xy.known[i]) { lat0 += app.xy.lat[i]; lon0 += app.xy.lon[i]; known++; }
    if (known != app.planner.locs.size()) { error = "every location needs a latitude and longitude in " + csv; return false; }
    lat0 /= known;
    lon0 /= known;
    layOut(app, lat0, lon0);
    return true;
}

// Work from the project folder even when started from gui/ or by double-clicking.
static void goToProject(const char* program) {
    std::error_code ignored;
    fs::path here = fs::absolute(program, ignored).parent_path();
    for (const fs::path& folder : {fs::current_path(ignored), fs::current_path(ignored).parent_path(), here.parent_path(), here})
        if (fs::exists(folder / "data" / "campus_small.txt", ignored)) { fs::current_path(folder, ignored); return; }
}

static ImFont* loadFont(std::initializer_list<const char*> candidates) {
    for (const char* path : candidates)
        if (std::ifstream(path)) return ImGui::GetIO().Fonts->AddFontFromFileTTF(path);
    return nullptr;
}

// Writes the window to an uncompressed TGA file (rows bottom-up, as OpenGL returns them).
static bool saveShot(GLFWwindow* window, const std::string& file) {
    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    std::vector<unsigned char> pixels(size_t(w) * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());
    unsigned char header[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                (unsigned char)(w & 255), (unsigned char)(w >> 8), (unsigned char)(h & 255), (unsigned char)(h >> 8), 24, 0};
    std::ofstream out(file, std::ios::binary);
    out.write((const char*)header, sizeof header);
    out.write((const char*)pixels.data(), pixels.size());
    return out.good();
}

static void frame(App& app) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float top = 48, side = 272, bottom = 70;
    drawTopBar(app, ImVec2(screen.x, top));
    drawIncidents(app, ImVec2(0, top), ImVec2(side, screen.y - top));
    drawDetails(app, ImVec2(screen.x - side, top), ImVec2(side, screen.y - top));
    drawMap(app, ImVec2(side, top), ImVec2(screen.x - 2 * side, screen.y - top - bottom));
    drawMessage(app, ImVec2(side, screen.y - bottom), ImVec2(screen.x - 2 * side, bottom));
    drawReports(app);
}

int main(int argc, char** argv) {
    std::string shot, files[2];
    bool demo = false, reports = false, tilted = false;
    for (int i = 1, n = 0; i < argc; i++) {
        std::string word = argv[i];
        if (word == "--shot" && i + 1 < argc) shot = fs::absolute(argv[++i]).string();
        else if (word == "--demo") demo = true;
        else if (word == "--reports") reports = true;
        else if (word == "--tilted") tilted = true;
        else if (n < 2) files[n++] = fs::absolute(word).string();
    }
    goToProject(argv[0]);

    App app;
    std::string error;
    if (!loadApp(app, files[0].empty() ? "data/campus_small.txt" : files[0],
                 files[1].empty() ? "data/campus_small_locations.csv" : files[1], error)) {
        std::fprintf(stderr, "Load failed: %s\n", error.c_str());
        return 1;
    }
    if (!glfwInit()) { std::fprintf(stderr, "Could not start the window system.\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    GLFWwindow* window = glfwCreateWindow(1440, 900, "Campus Evacuation Planner", nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "Could not open a window (OpenGL 3.2 is needed).\n"); glfwTerminate(); return 1; }
    glfwSetWindowSizeLimits(window, 1100, 640, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    theme::apply();
    ImGui::GetStyle().FontSizeBase = 14.0f;
    loadFont({"/System/Library/Fonts/SFNS.ttf", "C:/Windows/Fonts/segoeui.ttf"});
    app.mono = loadFont({"/System/Library/Fonts/SFNSMono.ttf", "C:/Windows/Fonts/consola.ttf"});
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");

    if (demo) {
        std::ostringstream said;
        app.planner.orderEvacuation(WHOLE_CAMPUS);
        app.planner.dispatch(said);
        app.select(app.planner.findCode("FME"));
        app.done(true, said.str());
    }

    app.showReports = reports;
    if (tilted) { app.tilted = true; applyView(app); }
    int drawn = 0, result = 0;
    while (!glfwWindowShouldClose(window)) {
        if (shot.empty()) glfwWaitEventsTimeout(0.25);   // idle gently when nothing is happening
        else glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        frame(app);
        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.96f, 0.96f, 0.96f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!shot.empty() && ++drawn == 10) { result = saveShot(window, shot) ? 0 : 1; break; }
        glfwSwapBuffers(window);
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
