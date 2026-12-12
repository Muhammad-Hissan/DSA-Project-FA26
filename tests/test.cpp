// test.cpp - automatic checks, one group for each test scenario required by the brief.
#include "../src/api.h" // the code under test, including the GUI hook

static int failures = 0; // number of failed checks
#define CHECK(x) do { if (!(x)) { std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; failures++; } } while (0) // report a false condition

static bool consistent(const Planner& p) { // invariants that must hold after every operation
    for (int i = 0; i < p.locs.size(); i++) if (p.locs[i].occupancy > p.locs[i].capacity && p.isShelter(i)) return false; // no over-filling
    for (int i = 0; i < p.teams.size(); i++) // no double assignment
        if (p.teams[i].job != -1 && p.incidents[p.teams[i].job].team != i) return false; // links must agree both ways
    return true; // all good
} // end of consistent

static void writeFile(const char* name, const std::string& text) { std::ofstream(name) << text; } // make a small test file

static void phaseTwo() { // exact answers on a tiny campus, then the Phase 2 behaviours
    // Tiny campus: A(0) - B(1) - S(3) costs 10+10, A(0) - C(2) - S(3) costs 15+15.
    const std::string base = "LOCATIONS 4\n0 A A BUILDING 50\n1 B B JUNCTION 0\n2 C C JUNCTION 0\n3 S S SHELTER 0\n" // places
        "ROADS 4\n0 1 10 120 OPEN\n1 3 10 120 OPEN\n0 2 15 120 OPEN\n2 3 15 120 OPEN\nSHELTERS 1\n3 100\nTEAMS 1\n0 F FIRE 3\n"; // roads and resources
    writeFile("t_tiny.txt", base + "INCIDENTS 0\n"); // valid file
    Planner p; // fresh campus
    std::string error; // load message
    std::ostringstream sink; // swallow printed text
    CHECK(p.load("t_tiny.txt", error)); // loads
    p.orderEvacuation(WHOLE_CAMPUS); // move the 50 people
    CHECK(p.plan.size() == 1 && p.plan[0].path.size() == 3 && p.plan[0].path[1] == 1); // exact shortest route A-B-S
    CHECK(p.plan.size() == 1 && p.plan[0].walk == 20); // exact time
    int id = p.registerIncident(1, "STRUCTURAL", 4, 0); // collapse risk on the short route
    CHECK(p.plan.size() == 1 && p.plan[0].path[1] == 2 && p.plan[0].walk == 30); // evacuees take the safe detour
    CHECK(p.locs[3].usable()); // a structural problem does not spread to the shelter
    CHECK(p.cancel(id)); // false alarm
    int gas = p.registerIncident(1, "GAS_LEAK", 4, 0); // gas one road from the shelter
    CHECK(!p.locs[3].usable() && p.plan.size() == 0 && p.unserved.size() == 1); // shelter closed, and the reason is reported
    CHECK(p.cancel(gas)); // cleared
    CHECK(p.locs[3].usable()); // open again once the danger has passed
    int fire = p.registerIncident(0, "FIRE", 5, 50); // fire in the building itself
    p.orderEvacuation(INCIDENTS_ONLY); // evacuate threatened buildings
    CHECK(p.dispatch(sink) && p.complete(fire)); // put it out
    CHECK(p.locs[3].occupancy == 50); // evacuees stay sheltered
    CHECK(p.undo(sink) && p.incidents[p.incidents.size() - 1].state == DISPATCHED); // completion can be undone
    CHECK(p.incidentIndex.find(fire) != -1); // and the index agrees
    CHECK(!p.allClear(0)); // no all-clear while the fire is active
    CHECK(p.complete(fire) && p.allClear(0)); // afterwards it is allowed
    CHECK(p.locs[3].occupancy == 0); // and they have gone back
    CHECK(p.findCode("C") == 2 && p.findCode("S") == 3 && p.findCode("Z") == -1); // binary search, hit and miss
    CHECK(!p.save("t_tiny.txt")); // the loaded file is protected
    CHECK(p.setHold(0, true) && p.setRoad(0, 1, CONGESTED) && p.save("t_saved.txt")); // save a changed situation
    Planner q; // another campus
    CHECK(q.load("t_saved.txt", error)); // reload it
    CHECK(q.locs[0].hold && q.graph.at(0, 1).status == CONGESTED && q.incidents.size() == p.incidents.size()); // same facts
    CHECK(q.teams[0].loc == p.teams[0].loc && q.waiting.size() == p.waiting.size()); // same resources and queue
    writeFile("t_bad.txt", base + "ROADS 0\n"); // repeated section, no incidents
    Planner bad; // fresh campus
    CHECK(!bad.load("t_bad.txt", error)); // must be refused
    AVL tree; // rotation evidence
    tree.logging = true; // record steps
    for (int k = 1; k <= 3; k++) tree.insert(k, k); // ascending IDs force one rotation
    CHECK(tree.log.size() == 1 && tree.log[0].key == 1 && tree.height() == 2); // exactly one, at node 1
    Coordinates xy; // map positions for the GUI hook
    xy.load(q, "no_such_file.csv"); // missing positions must be tolerated
    CHECK(apiCommand(q, xy, "state").find("\"ok\":true") == 1); // a valid command succeeds
    CHECK(apiCommand(q, xy, "capacity S -5").find("\"ok\":false") == 1); // an invalid one is refused
    CHECK(apiCommand(q, xy, "nonsense").find("\"ok\":false") == 1); // so is an unknown one
    CHECK(apiCommand(q, xy, "state").find('\n') == string::npos); // every reply is a single line
    std::remove("t_tiny.txt"); std::remove("t_saved.txt"); std::remove("t_bad.txt"); // tidy up
} // end of phaseTwo

static void searchCheck() { // Dijkstra must agree with a much simpler method on many random campuses
    unsigned seed = 7; // repeatable
    auto random = [&](int limit) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % limit); }; // small generator
    for (int trial = 0; trial < 200; trial++) { // many shapes, including disconnected ones
        int n = 2 + random(30); // number of places
        Graph g; // the campus
        g.resize(n); // empty
        for (int i = 0; i < n * 2; i++) { // random roads
            int u = random(n), v = random(n); // two ends
            if (u != v) g.addRoad(u, v, 1 + random(20), 100, random(10) ? OPEN : BLOCKED); // some are blocked
        } // end of roads
        DynArray<double> dist, slow; // results of both methods
        DynArray<int> parent; // route links
        g.dijkstra(0, dist, parent); // the fast method
        for (int i = 0; i < n; i++) slow.push(i ? UNREACHABLE : 0); // Bellman-Ford starting values
        for (int round = 1; round < n; round++) // relax every road V-1 times
            for (int u = 0; u < n; u++) for (int v = 0; v < n; v++) // every matrix cell
                if (g.usable(u, v) && slow[u] + g.weight(u, v) < slow[v]) slow[v] = slow[u] + g.weight(u, v); // improve
        for (int i = 0; i < n; i++) CHECK(dist[i] == slow[i]); // the two must agree exactly
    } // end of trials
} // end of searchCheck

int main() { // run every scenario
    Planner p; // fresh campus
    std::string error; // load message
    std::ostringstream sink; // swallow printed text
    CHECK(p.load("data/campus_small.txt", error)); // the dataset must load
    if (failures) { std::cout << error << "\n"; return 1; } // nothing else can run without data
    p.orderEvacuation(WHOLE_CAMPUS); // evacuate everyone
    CHECK(p.unserved.size() == 0); // capacity exceeds population, so all fit
    CHECK(consistent(p)); // invariants

    // Scenario 1: blocked shortest route
    Allocation first = p.plan[0]; // any assignment
    CHECK(p.setRoad(first.path[0], first.path[1], BLOCKED)); // block its first road
    for (int i = 0; i < p.plan.size(); i++) // inspect the new plan
        for (int k = 0; k + 1 < p.plan[i].path.size(); k++) // every road used
            CHECK(p.graph.at(p.plan[i].path[k], p.plan[i].path[k + 1]).status != BLOCKED); // none may be blocked
    CHECK(p.undo(sink)); // restore it
    CHECK(p.graph.at(first.path[0], first.path[1]).status == OPEN); // really restored

    // Scenario 2: full or unsafe nearest shelter
    int plaza = p.findCode("S_PLAZA"); // the busiest shelter
    CHECK(p.setSafe(plaza, false)); // make it unsafe
    CHECK(p.locs[plaza].occupancy == 0); // nobody sent there
    CHECK(p.setCapacity(p.findCode("S_GRND"), 0)); // and make the reserve full
    CHECK(consistent(p)); // still no over-filling
    CHECK(p.undo(sink) && p.undo(sink)); // restore both

    // Scenario 3: multiple incidents with different priorities
    CHECK(p.waiting.size() == 12); // all pending
    CHECK(p.dispatch(sink)); // send the first team
    CHECK(p.incidents[0].state == DISPATCHED); // incident 0 (severity 5, 300 people) is the most urgent

    // Scenario 4: insufficient rescue resources
    for (int i = 0; i < 20; i++) p.dispatch(sink); // far more requests than teams
    CHECK(p.waiting.size() >= 6); // only six teams, so at least six incidents wait
    CHECK(consistent(p)); // nobody double-booked
    CHECK(p.complete(0)); // one job finishes
    CHECK(!p.complete(0)); // and cannot finish twice

    // Scenario 5: disconnected location
    int heli = p.findCode("HELI"), j38 = p.findCode("J38"); // the helipad hangs on a single road
    CHECK(p.setRoad(heli, j38, BLOCKED)); // cut it off
    int id = p.registerIncident(heli, "FIRE", 5, 10); // emergency out of reach
    CHECK(id != -1); // accepted as a report
    std::ostringstream text; // capture the explanation
    p.dispatch(text); // try to serve it
    CHECK(text.str().find("waits") != std::string::npos); // it must say why it cannot
    CHECK(p.cancel(id)); // withdraw it

    // Scenario 6: change while running, plus invalid input
    CHECK(!p.setRoad(0, 0, BLOCKED)); // no such road
    CHECK(!p.setCapacity(0, 10)); // not a shelter
    CHECK(!p.setCapacity(plaza, -1)); // negative capacity
    CHECK(p.registerIncident(9999, "FIRE", 3, 1) == -1); // unknown place
    CHECK(p.registerIncident(0, "FLOOD", 3, 1) == -1); // unknown type
    CHECK(p.setCapacity(plaza, 100)); // shrink while occupied
    CHECK(p.locs[plaza].occupancy <= 100); // overflow moved away
    CHECK(consistent(p)); // final invariant check

    phaseTwo(); // checks for the Phase 2 fixes
    searchCheck(); // shortest paths against a brute-force method
    std::cout << (failures ? "TESTS FAILED\n" : "All tests passed.\n"); // verdict
    return failures ? 1 : 0; // non-zero tells make something broke
} // end of main
