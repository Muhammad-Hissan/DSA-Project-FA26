// planner.h - the Planner class: what it stores and what it can do. Read this first.
// The method bodies are grouped by job in the four files included at the bottom.
#pragma once // include only once
#include <fstream> // reading the dataset file
#include <iomanip> // lining up report columns
#include <iostream> // printing
#include <sstream> // splitting a line into words
#include <string> // names and messages
#include "model.h" // records and rules
#include "sort.h" // our sorting algorithms

using std::ostream; // output is passed in so tests can capture it

// GUI HOOK: a GUI should not call this class directly from another language; use the JSON commands in api.h.
// A C++ GUI may read graph, locs, incidents, teams, plan and unserved, and must change them only through the methods.
class Planner { // owns all records and keeps them consistent
public: // the menu and tests read these directly, which keeps the code short
    Graph graph; // roads
    DynArray<Location> locs; // all places; position equals id
    DynArray<Incident> incidents; // every incident ever registered (history is never erased)
    DynArray<Team> teams; // rescue resources
    DynArray<Allocation> plan; // current evacuation assignments
    DynArray<Unserved> unserved; // current people without a shelter
    AVL locIndex; // location id -> position in locs
    AVL incidentIndex; // ACTIVE incident id -> position in incidents
    MaxHeap waiting; // pending incidents ordered by urgency
    Stack<Snapshot> history; // undo stack: the state as it was before each change
    DynArray<int> evacuated; // buildings told to leave, in the order they were told
    string source; // the file that was loaded, so that saving never overwrites it
    Scope scope = NONE; // nothing is evacuated until the operator says so

    bool load(const string& file, string& error); // read the dataset; used once on a fresh Planner [planner_io.h]

    bool save(const string& file) const; // write the whole current situation in a form load() can read back [planner_io.h]

    int findCode(const string& text) const; // let the user type either a code (H9) or an id (1) [planner_io.h]

    // ---------- evacuation ----------
    void replan(); // rebuild hazards and the whole plan from the current facts, so neither can go out of date [planner_evacuation.h]
    void orderEvacuation(Scope wanted); // stand down, evacuate incident buildings, or evacuate everyone [planner_evacuation.h]
    bool allClear(int b); // one building's people may go back [planner_evacuation.h]

    // ---------- dispatch ----------
    bool dispatch(ostream& out); // send a team to the most urgent incident that can be served [planner_updates.h]

    // ---------- updates (each returns false and changes nothing if the request is invalid) ----------
    bool setRoad(int u, int v, Status s); // block, unblock or mark a road [planner_updates.h]
    bool setCapacity(int s, int capacity); // change how many a shelter holds [planner_updates.h]
    bool setSafe(int s, bool safe); // declare a shelter unsafe or safe again [planner_updates.h]
    bool setHold(int b, bool hold); // cancel (hold) or restore a building's allocation [planner_updates.h]
    bool setPreferred(int b, int s); // revise an allocation by choosing the shelter (-1 = automatic) [planner_updates.h]
    int registerIncident(int loc, const string& kind, int severity, int affected); // new report; returns its id or -1 [planner_updates.h]
    bool complete(int id); // a dispatched team has finished [planner_updates.h]
    bool cancel(int id); // false alarm or duplicate report [planner_updates.h]
    bool undo(ostream& out); // reverse the most recent change of any kind [planner_updates.h]

    // ---------- reports ----------
    void reportPlan(ostream& out) const; // who goes where [planner_reports.h]
    void reportClearance(ostream& out) const; // how long until the last group is in [planner_reports.h]
    DynArray<Task> criticalRoads(); // GUI HOOK: single points of failure; key = people stranded, id = u * size + v [planner_reports.h]
    void reportCritical(ostream& out); // single points of failure, whether or not anyone is walking on them now [planner_reports.h]
    void reportUnserved(ostream& out) const; // who could not be placed [planner_reports.h]
    void reportShelters(ostream& out) const; // utilisation, fullest first (merge sort) [planner_reports.h]
    void reportTeams(ostream& out) const; // where every resource is [planner_reports.h]
    void reportIncidents(ostream& out) const; // active incidents, most urgent first [planner_reports.h]
    DynArray<long> riskScores() const; // GUI HOOK: danger score per place = sum of severity x people affected [planner_reports.h]
    void reportRisk(ostream& out) const; // places ranked by danger (quick sort) [planner_reports.h]
    void reportBottlenecks(ostream& out); // the busiest roads in the current plan, and what depends on them [planner_reports.h]
    void reportDisconnected(ostream& out) const; // places with no route to any safe shelter [planner_reports.h]

    bool isLoc(int i) const { return i >= 0 && i < locs.size(); } // is this a real place?
    bool isShelter(int i) const { return isLoc(i) && locs[i].type == "SHELTER"; } // is it a shelter?
    double used(int s) const { return locs[s].capacity ? 100.0 * locs[s].occupancy / locs[s].capacity : 0; } // percent full

private: // helpers that other code must not call
    DynArray<int> byCode; // location positions sorted by code, for binary search
    static bool active(const Incident& i) { return i.state == PENDING || i.state == DISPATCHED; } // still happening?
    void markEvacuating(int b); // add a place to the evacuation list once [planner_evacuation.h]
    void applyHazards(); // derive dangers from the active incidents; nothing the operator set is overwritten [planner_evacuation.h]
    void timeAllocation(Allocation& a) const; // real walking time plus the wait at the most crowded road [planner_evacuation.h]
    void remember(); // push the current state before changing it: O(V + E + records) [planner_updates.h]
    void rebuild(); // make the index and queue agree with the incident records [planner_updates.h]
    bool readState(std::istringstream& row); // one saved setting, such as "HOLD 12" [planner_io.h]
    DynArray<int> activeByPriority() const; // positions of active incidents, most urgent first [planner_evacuation.h]
    void allocate(int b); // place the people of one building into shelters [planner_evacuation.h]
    DynArray<bool> reachableFromShelters() const; // which places can reach at least one safe shelter [planner_evacuation.h]
    int strandedIfBlocked(int u, int v, const DynArray<bool>& before); // what-if test for a single road [planner_evacuation.h]
    bool readLocation(std::istringstream& row); // "id code name type population" [planner_io.h]
    bool readRoad(std::istringstream& row); // "from to cost capacity status" [planner_io.h]
    bool readShelter(std::istringstream& row); // "locationId capacity" [planner_io.h]
    bool readTeam(std::istringstream& row); // "id code type locationId" [planner_io.h]
    bool readIncident(std::istringstream& row); // "id locationId kind severity affected time" [planner_io.h]
}; // end of Planner

#include "planner_io.h" // method bodies
#include "planner_evacuation.h" // method bodies
#include "planner_updates.h" // method bodies
#include "planner_reports.h" // method bodies
