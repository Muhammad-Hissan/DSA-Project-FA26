// Desktop window for the evacuation planner (Dear ImGui + GLFW + OpenGL).
// Usage: planner_gui [dataset.txt] [locations.csv]   (--shot file.tga [--demo] [--reports] saves one picture and exits)
// Opens the window (GLFW), draws it (ImGui + OpenGL), runs the main loop
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>
#define GL_SILENCE_DEPRECATION       // must come before the GLFW include
#include <GLFW/glfw3.h>              // GLFW: window + input
#include "app.h"                     // App: planner + selection
#include "imgui_impl_glfw.h"         // ImGui <-> GLFW
#include "imgui_impl_opengl3.h"      // ImGui <-> OpenGL
#include "theme.h"                   // colours
#include <vector>

#ifndef GL_BGR
#define GL_BGR 0x80E0                // pixel order blue-green-red (TGA needs it)
#endif

namespace fs = std::filesystem;

// Positions for the illustrated map: tilted, with crowded drawings nudged apart and trees in the gaps.
// Map positions only (no drawing)
static void layOut(App& app, double lat0, double lon0) {
    const int count = app.planner.locs.size();
    std::vector<Point> ground(count);
    std::unique_ptr<bool[]> movable(new bool[count]);
    for (int i = 0; i < count; i++) {
        ground[i] = toMetres(app.xy.lat[i], app.xy.lon[i], lat0, lon0);   // lat/lon -> metres from centre (flat-earth maths)
        movable[i] = app.planner.locs[i].type != "JUNCTION";              // junctions fixed so roads stay true
    }
    spreadApart(ground.data(), movable.get(), count, 22);                 // push apart pairs closer than 22 m
    Point low = ground[0], high = ground[0];                              // bounding box of the campus
    for (int i = 0; i < count; i++) {
        low = {std::min(low.x, ground[i].x), std::min(low.y, ground[i].y)};
        high = {std::max(high.x, ground[i].x), std::max(high.y, ground[i].y)};
        app.ground.push(ground[i]);
    }
    const Graph& g = app.planner.graph;
    unsigned seed = 11;                                                   // fixed seed -> same trees every run
    auto chance = [&]() { seed = seed * 1103515245u + 12345u; return float((seed >> 16) & 0x7fff) / 32767.0f; };   // own random generator (LCG), returns 0..1
    for (int clump = 0; clump < 210; clump++) {                           // 210 tree groups
        Point middle{low.x - 50 + chance() * (high.x - low.x + 100), low.y - 50 + chance() * (high.y - low.y + 100)};   // random spot, 50 m beyond the box
        for (int n = 1 + int(chance() * 3.5f); n > 0; n--) {              // 1-4 trees per group
            Point t{middle.x + (chance() - 0.5f) * 24, middle.y + (chance() - 0.5f) * 24};   // scatter within 24 m
            bool clear = true;
            for (int i = 0; i < count && clear; i++) clear = !movable[i] || std::hypot(t.x - ground[i].x, t.y - ground[i].y) > 36;   // > 36 m from buildings
            for (int u = 0; u < count && clear; u++)
                for (int v : g.neighbours(u))
                    if (segmentDistance(t, ground[u], ground[v]) < 17) { clear = false; break; }   // > 17 m from every road (point-to-segment distance)
            if (clear) app.groundTrees.push(t);
        }
    }
    applyView(app);                                                       // ground positions -> screen positions
}

// IMPORTANT: load dataset into the planner + coordinates for the map
bool loadApp(App& app, const std::string& dataset, const std::string& csv, std::string& error) {
    if (!app.planner.load(dataset, error)) return false;                  // planner parses the dataset
    app.xy.load(app.planner, csv);                                        // lat/lon from CSV, matched by location
    double lat0 = 0, lon0 = 0;
    int known = 0;
    for (int i = 0; i < app.planner.locs.size(); i++)
        if (app.xy.known[i]) { lat0 += app.xy.lat[i]; lon0 += app.xy.lon[i]; known++; }
    if (known != app.planner.locs.size()) { error = "every location needs a latitude and longitude in " + csv; return false; }   // validate: every place needs coordinates
    lat0 /= known;                                                        // centre = average of all places
    lon0 /= known;
    layOut(app, lat0, lon0);
    return true;
}

// Work from the project folder even when started from gui/ or by double-clicking.
// Find the folder with data/ so it runs from anywhere
static void goToProject(const char* program) {
    std::error_code ignored;                                              // non-throwing filesystem calls
    fs::path here = fs::absolute(program, ignored).parent_path();         // folder of the program
    for (const fs::path& folder : {fs::current_path(ignored), fs::current_path(ignored).parent_path(), here.parent_path(), here})   // candidates, in order
        if (fs::exists(folder / "data" / "campus_small.txt", ignored)) { fs::current_path(folder, ignored); return; }   // first with the data wins
}

// First font file that exists (Mac / Windows), else default font
static ImFont* loadFont(std::initializer_list<const char*> candidates) {
    for (const char* path : candidates)
        if (std::ifstream(path)) return ImGui::GetIO().Fonts->AddFontFromFileTTF(path);   // file opens = exists
    return nullptr;
}

// Writes the window to an uncompressed TGA file (rows bottom-up, as OpenGL returns them).
// Screenshot helper (only for --shot)
static bool saveShot(GLFWwindow* window, const std::string& file) {
    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    std::vector<unsigned char> pixels(size_t(w) * h * 3);                 // 3 bytes per pixel
    glPixelStorei(GL_PACK_ALIGNMENT, 1);                                  // no padding between rows
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());    // copy screen to memory (rows come bottom-up)
    unsigned char header[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // TGA header: type 2 = uncompressed colour
                                (unsigned char)(w & 255), (unsigned char)(w >> 8), (unsigned char)(h & 255), (unsigned char)(h >> 8), 24, 0};   // width, height (2 bytes each), 24 bits per pixel
    std::ofstream out(file, std::ios::binary);
    out.write((const char*)header, sizeof header);
    out.write((const char*)pixels.data(), pixels.size());
    return out.good();
}

// IMPORTANT: one whole screen, called every loop
static void frame(App& app) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float top = 48, side = 272, bottom = 70;                        // bar and panel sizes
    drawTopBar(app, ImVec2(screen.x, top));                                                    // top: buttons
    drawIncidents(app, ImVec2(0, top), ImVec2(side, screen.y - top));                          // left: incidents
    drawDetails(app, ImVec2(screen.x - side, top), ImVec2(side, screen.y - top));              // right: shelters, selection
    drawMap(app, ImVec2(side, top), ImVec2(screen.x - 2 * side, screen.y - top - bottom));     // middle: map gets the leftover space
    drawMessage(app, ImVec2(side, screen.y - bottom), ImVec2(screen.x - 2 * side, bottom));    // bottom: message
    drawReports(app);                                                                          // reports window (only if open)
}

int main(int argc, char** argv) {
    std::string shot, files[2];
    bool demo = false, reports = false, tilted = false;
    for (int i = 1, n = 0; i < argc; i++) {                               // command-line options
        std::string word = argv[i];
        if (word == "--shot" && i + 1 < argc) shot = fs::absolute(argv[++i]).string();   // takes the next word as the file name
        else if (word == "--demo") demo = true;
        else if (word == "--reports") reports = true;
        else if (word == "--tilted") tilted = true;
        else if (n < 2) files[n++] = fs::absolute(word).string();         // any other word = file: dataset, then CSV
    }
    goToProject(argv[0]);

    App app;
    std::string error;
    if (!loadApp(app, files[0].empty() ? "data/campus_small.txt" : files[0],
                 files[1].empty() ? "data/campus_small_locations.csv" : files[1], error)) {   // default files if none given
        std::fprintf(stderr, "Load failed: %s\n", error.c_str());
        return 1;
    }

    // --- GLFW: create the window ---
    if (!glfwInit()) { std::fprintf(stderr, "Could not start the window system.\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);                        // ask for OpenGL 3.2 core
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);                  // required on macOS
    GLFWwindow* window = glfwCreateWindow(1440, 900, "Campus Evacuation Planner", nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "Could not open a window (OpenGL 3.2 is needed).\n"); glfwTerminate(); return 1; }
    glfwSetWindowSizeLimits(window, 1100, 640, GLFW_DONT_CARE, GLFW_DONT_CARE);   // minimum size so panels fit
    glfwMakeContextCurrent(window);                                       // OpenGL draws into this window
    glfwSwapInterval(1);                                                  // vsync: one swap per screen refresh

    // --- ImGui: set up ---
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;                                 // don't save layout to a file
    theme::apply();                                                       // our colours
    ImGui::GetStyle().FontSizeBase = 14.0f;
    loadFont({"/System/Library/Fonts/SFNS.ttf", "C:/Windows/Fonts/segoeui.ttf"});   // main font
    app.mono = loadFont({"/System/Library/Fonts/SFNSMono.ttf", "C:/Windows/Fonts/consola.ttf"});   // fixed-width, for reports
    ImGui_ImplGlfw_InitForOpenGL(window, true);                           // true = ImGui installs GLFW input callbacks
    ImGui_ImplOpenGL3_Init("#version 150");                               // shader version matching OpenGL 3.2

    if (demo) {                                                           // --demo: ready-made situation
        std::ostringstream said;
        app.planner.orderEvacuation(WHOLE_CAMPUS);
        app.planner.dispatch(said);                                       // sends a team to the most urgent incident
        app.select(app.planner.findCode("FME"));
        app.done(true, said.str());
    }

    app.showReports = reports;
    if (tilted) { app.tilted = true; applyView(app); }
    int drawn = 0, result = 0;                                            // frames drawn (screenshot); exit code

    // IMPORTANT: main loop, one pass = one frame
    while (!glfwWindowShouldClose(window)) {
        if (shot.empty()) glfwWaitEventsTimeout(0.25);                    // sleep until an event (max 0.25 s) = low CPU use
        else glfwPollEvents();                                            // screenshot mode: never wait
        ImGui_ImplOpenGL3_NewFrame();                                     // 1. start frame
        ImGui_ImplGlfw_NewFrame();                                        //    (passes in mouse, keys, window size)
        ImGui::NewFrame();
        frame(app);                                                       // 2. describe the screen
        ImGui::Render();                                                  // 3. build draw commands
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);                           // pixels, not points (differs on Retina)
        glViewport(0, 0, w, h);
        glClearColor(0.96f, 0.96f, 0.96f, 1);                             // light grey background
        glClear(GL_COLOR_BUFFER_BIT);                                     // 4. wipe old frame
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());           // 5. draw new frame
        if (!shot.empty() && ++drawn == 10) { result = saveShot(window, shot) ? 0 : 1; break; }   // let 10 frames settle, then save and stop
        glfwSwapBuffers(window);                                          // 6. show it (double buffering)
    }

    // --- clean-up, reverse order of set-up ---
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;                                                        // 0 = success
}
