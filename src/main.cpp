// main.cpp - the terminal menu. It only reads input and calls the Planner; all decisions live in planner.h.
#include <cstdlib> // std::exit
#include "api.h" // GUI HOOK: JSON commands
#include "bench.h" // planner plus benchmark
#include "ui.h" // colours and layout

using std::cout; // shorter printing

static Planner p; // the one campus being managed (static so it lives for the whole program)

static string ask(const string& prompt) { // show a question and read one whole line
    cout << ui::paint(ui::CYAN, "❯ ", true) << ui::paint(ui::TEXT, prompt); // the question, with a prompt arrow
    string line; // the answer
    if (!std::getline(std::cin, line)) { cout << "\nInput closed, exiting.\n"; std::exit(0); } // avoid looping forever at end of input
    size_t a = line.find_first_not_of(" \t\r"), b = line.find_last_not_of(" \t\r"); // locate the real text
    return a == string::npos ? "" : line.substr(a, b - a + 1); // trim surrounding spaces
} // end of ask
static int askNumber(const string& prompt, int low, int high) { // keep asking until a number in range is typed
    while (true) { // loop until valid
        string s = ask(prompt); // read text
        if (!s.empty() && s.size() <= 7 && s.find_first_not_of("0123456789") == string::npos) { // digits only
            int v = std::stoi(s); // safe to convert now
            if (v >= low && v <= high) return v; // accept
        } // end of digit check
        cout << ui::paint(ui::RED, "✗ ") << "Please enter a number from " << low << " to " << high << ".\n"; // reject invalid input
    } // end of loop
} // end of askNumber
static int askPlace(const string& prompt) { // read a location code or id
    int at = p.findCode(ask(prompt + " (code or id): ")); // look it up
    if (at == -1) cout << ui::paint(ui::RED, "✗ Unknown location.") << "\n"; // tell the user
    return at; // -1 means give up on this command
} // end of askPlace
static void report(bool ok) { // uniform feedback after every update
    if (ok) cout << ui::paint(ui::GREEN, "✓ Done. Plan recalculated.", true) << "\n"; // success in green
    else cout << ui::paint(ui::RED, "✗ Rejected: invalid request, nothing changed.", true) << "\n"; // refusal in red
} // end of report
template <typename Write> // Write is any code that prints a plain report into a stream
static void show(Write write) { // capture a report, colour it, then print it
    std::ostringstream text; // collects the plain text
    write(text); // the Planner writes into it
    cout << ui::tint(text.str()); // coloured output
} // end of show

static void showRoute() { // reachable shelters and best route from one place
    int from = askPlace("Start"); // where from
    if (from == -1) return; // bad input
    DynArray<bool> seen; // visited marks
    DynArray<int> order, deep; // BFS and DFS orders
    for (int i = 0; i < p.graph.size(); i++) seen.push(false); // reset
    p.graph.bfs(from, seen, order); // breadth first
    for (int i = 0; i < p.graph.size(); i++) seen[i] = false; // reset again
    p.graph.dfs(from, seen, deep); // depth first
    cout << ui::section("Reachability") << "BFS reaches " << order.size() << " places, DFS reaches " << deep.size() << " (they must agree).\nFirst ten BFS:"; // cross-check
    for (int i = 0; i < order.size() && i < 10; i++) cout << " " << p.locs[order[i]].code; // sample order
    cout << "\nFirst ten DFS:"; // label
    for (int i = 0; i < deep.size() && i < 10; i++) cout << " " << p.locs[deep[i]].code; // sample order
    cout << "\n"; // end the line
    DynArray<double> dist; // distances
    DynArray<int> parent, path; // links and route
    p.graph.dijkstra(from, dist, parent); // cheapest routes
    int count = 0; // reachable shelters
    cout << ui::section("Routes to shelters"); // heading
    for (int i = 0; i < p.locs.size(); i++) { // each shelter
        if (!p.isShelter(i) || dist[i] >= UNREACHABLE) continue; // not a shelter or no route
        count++; // found one
        Graph::route(parent, i, path); // rebuild
        cout << ui::paint(ui::GREEN, p.locs[i].name, true) << (p.locs[i].usable() ? "" : ui::paint(ui::RED, " [UNSAFE]")) << ", cost " << (int)dist[i] << " s: "; // summary
        for (int k = 0; k < path.size(); k++) cout << p.locs[path[k]].code << (k + 1 < path.size() ? ui::paint(ui::CYAN, " > ") : "\n"); // route
    } // end of shelter loop
    if (count == 0) cout << ui::paint(ui::RED, "No shelter is reachable from here: every route is blocked.") << "\n"; // explain failure
} // end of showRoute

static void drawTree(const AVL& t) { // print a tree sideways: the root is at the left margin
    DynArray<Task> nodes; // key = depth, id = node ID
    t.shape(nodes); // collect from largest to smallest
    for (int i = 0; i < nodes.size(); i++) cout << string(4 * nodes[i].key + 2, ' ') << nodes[i].id << "\n"; // indent by depth
} // end of drawTree
static void showRotations(AVL& t) { // report and then forget the rotations of the last step
    for (int i = 0; i < t.log.size(); i++) cout << "  rotate " << t.log[i].kind << " at " << t.log[i].key << "\n"; // each one
    t.log.clear(); // ready for the next step
} // end of showRotations
static void avlDemo() { // step-by-step evidence of balancing
    AVL demo; // a separate tree, so the real indexes are untouched
    demo.logging = true; // record every rotation
    for (int key : {10, 20, 30, 40, 50, 25}) { // this order triggers single and double rotations
        cout << "insert " << key << "\n"; // what happens
        demo.insert(key, key); // do it
        showRotations(demo); // what the tree did about it
    } // end of inserts
    drawTree(demo); // the balanced result
    for (int key : {10, 20, 25}) { // removing every small ID leaves the right side too tall
        cout << "delete " << key << "\n"; // what happens
        demo.erase(key); // do it
        showRotations(demo); // rebalancing after deletion
    } // end of deletes
    drawTree(demo); // the final tree
} // end of avlDemo
static void reportsMenu() { // one screen with every report
    cout << ui::section("Evacuation assignments"); show([](ostream& o) { p.reportPlan(o); p.reportClearance(o); }); // report 1
    cout << ui::section("Unserved people"); show([](ostream& o) { p.reportUnserved(o); }); // report 2
    cout << ui::section("Shelter utilisation (merge sort)"); show([](ostream& o) { p.reportShelters(o); }); // report 3
    cout << ui::section("Resources"); show([](ostream& o) { p.reportTeams(o); }); // report 4
    cout << ui::section("Bottlenecks (quick sort)"); show([](ostream& o) { p.reportBottlenecks(o); }); // report 5
    cout << ui::section("Single points of failure"); show([](ostream& o) { p.reportCritical(o); }); // report 6
    cout << ui::section("High-risk zones (quick sort)"); show([](ostream& o) { p.reportRisk(o); }); // report 7
    cout << ui::section("Disconnected locations"); show([](ostream& o) { p.reportDisconnected(o); }); // report 8
} // end of reportsMenu

int main(int argc, char** argv) { // program entry point
    if (argc > 1 && string(argv[1]) == "--bench") { benchmark(cout); return 0; } // timing mode needs no dataset
    bool api = argc > 1 && string(argv[1]) == "--api"; // GUI HOOK: machine-readable mode
    int first = api ? 2 : 1; // position of the optional dataset argument
    string file = argc > first ? argv[first] : "data/campus_small.txt"; // dataset path can be overridden
    string error; // load failure message
    if (!p.load(file, error)) { // stop on bad data
        if (api) cout << "{\"ok\":false,\"message\":" << jsonText("Load failed: " + error) << "}\n"; // GUI-readable failure
        else cout << "Load failed: " << error << "\n"; // human-readable failure
        return 1; // non-zero exit
    } // end of load check
    if (api) { // GUI HOOK: one command per input line, one JSON reply per line, until "quit" or end of input
        Coordinates xy; // map positions
        xy.load(p, argc > 3 ? argv[3] : "data/campus_small_locations.csv"); // optional third argument overrides the file
        string line; // next command
        while (std::getline(std::cin, line) && line != "quit") cout << apiCommand(p, xy, line) << std::endl; // endl flushes so the GUI is not kept waiting
        return 0; // session over
    } // end of API mode
    ui::start(); // decide about colour
    cout << ui::banner() << ui::paint(ui::GREEN, "✓ ") << "Loaded " << p.locs.size() << " locations, " << p.teams.size() << " teams, " << p.incidents.size() << " incidents.\n"; // summary
    while (true) { // main menu loop
        cout << ui::menu(p); // status panel and choices
        int choice = askNumber("Choice: ", 0, 18); // validated choice
        if (choice == 0) return 0; // leave
        if (choice == 1) showRoute(); // routes
        else if (choice == 2) { // evacuation order
            p.orderEvacuation((Scope)askNumber("0 stand down, 1 incident buildings, 2 whole campus: ", 0, 2)); // who
            cout << ui::paint(ui::GREEN, "✓ ") << p.plan.size() << " assignments made.\n"; // result
            show([](ostream& o) { p.reportClearance(o); p.reportUnserved(o); }); // time needed, and problems
        } else if (choice == 3) reportsMenu(); // reports
        else if (choice == 4) { cout << ui::section("Incidents by priority"); show([](ostream& o) { p.reportIncidents(o); }); } // ranked incidents
        else if (choice == 5) show([](ostream& o) { p.dispatch(o); }); // dispatch
        else if (choice == 6) report(p.complete(askNumber("Incident id: ", 0, 1000000))); // finish a task
        else if (choice == 7) { // new incident
            int at = askPlace("Where"); // location
            if (at == -1) continue; // bad input
            string kind = ask("FIRE, GAS_LEAK, MEDICAL, STRUCTURAL or WEATHER: "); // type
            int sev = askNumber("Severity 1-5: ", 1, 5); // seriousness
            int people = askNumber("People affected: ", 0, 100000); // size
            int id = p.registerIncident(at, kind, sev, people); // store it
            if (id == -1) cout << "Rejected: unknown incident type.\n"; else cout << "Registered incident #" << id << ".\n"; // result
        } else if (choice == 8) report(p.cancel(askNumber("Incident id: ", 0, 1000000))); // cancel
        else if (choice == 9) { // road status
            int u = askPlace("First end"); // one end
            int v = u == -1 ? -1 : askPlace("Second end"); // other end
            if (v == -1) continue; // bad input
            int s = askNumber("0 OPEN, 1 CONGESTED, 2 HAZARDOUS, 3 BLOCKED: ", 0, 3); // condition
            report(p.setRoad(u, v, (Status)s)); // apply
        } else if (choice == 10) { // capacity
            int s = askPlace("Shelter"); // which
            if (s == -1) continue; // bad input
            report(p.setCapacity(s, askNumber("New capacity: ", 0, 1000000))); // apply
        } else if (choice == 11) { // safety
            int s = askPlace("Shelter"); // which
            if (s == -1) continue; // bad input
            report(p.setSafe(s, askNumber("1 safe, 0 unsafe: ", 0, 1) == 1)); // apply
        } else if (choice == 12) { // cancel or restore
            int b = askPlace("Building"); // which
            if (b == -1) continue; // bad input
            report(p.setHold(b, askNumber("1 cancel allocation, 0 restore: ", 0, 1) == 1)); // apply
        } else if (choice == 13) { // revise
            int b = askPlace("Building"); // which
            if (b == -1) continue; // bad input
            string s = ask("Shelter code or id (blank = automatic): "); // destination
            int at = s.empty() ? -1 : p.findCode(s); // look it up
            if (!s.empty() && at == -1) cout << "Unknown location.\n"; else report(p.setPreferred(b, at)); // apply
        } else if (choice == 14) show([](ostream& o) { p.undo(o); }); // undo
        else if (choice == 15) { // AVL evidence
            DynArray<int> keys; // sorted ids
            p.incidentIndex.keys(keys); // in-order traversal
            cout << "Location index: " << p.locIndex.size() << " keys, height " << p.locIndex.height() << ", rotations " << p.locIndex.rotations << "\n"; // balance evidence
            cout << "Active incident index: " << keys.size() << " keys, height " << p.incidentIndex.height() << ", rotations " << p.incidentIndex.rotations << "\nIn order:"; // second tree
            for (int i = 0; i < keys.size(); i++) cout << " " << keys[i]; // ascending ids
            cout << "\n"; // end line
            avlDemo(); // show the rotations one by one
        } else if (choice == 16) benchmark(cout); // timing table
        else if (choice == 17) { // all-clear
            int b = askPlace("Building"); // which
            if (b != -1) report(p.allClear(b)); // refused while its incident is active
        } else { // choice 18
            string file = ask("Save to file (blank = saved_state.txt): "); // destination
            if (file.empty()) file = "saved_state.txt"; // default name
            if (p.save(file)) cout << "Saved. Reload with: ./planner " << file << "\n"; // how to use it
            else cout << "Could not save (the original dataset is never overwritten).\n"; // failure
        } // end of choices
    } // end of menu loop
} // end of main
