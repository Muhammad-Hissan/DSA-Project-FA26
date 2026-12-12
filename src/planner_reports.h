// planner_reports.h - every report, plus the ranked data the GUI asks for.
// Included only from the bottom of planner.h, which declares these methods.
#pragma once // include only once

inline void Planner::reportPlan(ostream& out) const { // who goes where
    if (scope == NONE) out << "No evacuation has been ordered.\n"; // explain an empty report
    for (int i = 0; i < plan.size(); i++) { // each assignment
        const Allocation& a = plan[i]; // shorthand
        out << locs[a.from].name << " -> " << locs[a.to].name << " : " << a.people << " people, walk " << (int)a.walk << " s, with queueing " << (int)a.total << " s\n  route: "; // summary
        for (int k = 0; k < a.path.size(); k++) out << locs[a.path[k]].code << (k + 1 < a.path.size() ? " > " : ""); // the route
        out << "\n  why: " << a.note << "\n"; // the decision explained
    } // end of loop
} // end of reportPlan

inline void Planner::reportClearance(ostream& out) const { // how long until the last group is in
    double worst = 0; // longest time seen
    for (int i = 0; i < plan.size(); i++) if (plan[i].total > worst) worst = plan[i].total; // take the maximum
    if (plan.size()) out << "Estimated time to clear: " << (int)worst << " s\n"; // only when someone is moving
} // end of reportClearance

inline DynArray<Task> Planner::criticalRoads() { // GUI HOOK: single points of failure; key = people stranded, id = u * size + v
    DynArray<Task> weak; // result
    int n = graph.size(); // number of places
    DynArray<bool> before = reachableFromShelters(); // connectivity as it is now, computed once
    for (int u = 0; u < n; u++) for (int v : graph.neighbours(u)) { // every road
        if (v < u || !graph.usable(u, v)) continue; // seen from the other end, or already blocked
        int people = strandedIfBlocked(u, v, before); // what-if test
        if (people > 0) weak.push({(double)people, u * n + v}); // keep the dangerous ones
    } // end of roads
    mergeSort(weak, [](const Task& a, const Task& b) { return a.key > b.key; }); // worst first
    return weak; // hand back the list
} // end of criticalRoads

inline void Planner::reportCritical(ostream& out) { // single points of failure, whether or not anyone is walking on them now
    DynArray<Task> weak = criticalRoads(); // worst first
    int n = graph.size(); // to decode the cell number
    out << weak.size() << " roads would strand people if blocked.\n"; // total
    for (int i = 0; i < weak.size() && i < 10; i++) // show the worst ten
        out << "  " << locs[weak[i].id / n].code << " - " << locs[weak[i].id % n].code << ": " << (int)weak[i].key << " people\n"; // one line each
} // end of reportCritical

inline void Planner::reportUnserved(ostream& out) const { // who could not be placed
    if (unserved.size() == 0) out << "Nobody is unserved.\n"; // good news
    for (int i = 0; i < unserved.size(); i++) // each failure
        out << locs[unserved[i].loc].name << ": " << unserved[i].people << " unserved - " << unserved[i].reason << "\n"; // with reason
} // end of reportUnserved

inline void Planner::reportShelters(ostream& out) const { // utilisation, fullest first (merge sort)
    DynArray<int> s; // shelter positions
    for (int i = 0; i < locs.size(); i++) if (isShelter(i)) s.push(i); // collect them
    mergeSort(s, [&](int x, int y) { return used(x) > used(y); }); // the lambda is the ordering rule
    for (int i = 0; i < s.size(); i++) { // print each
        const Location& l = locs[s[i]]; // shorthand
        out << std::left << std::setw(22) << l.name << std::right << std::setw(6) << l.occupancy << " / " << std::setw(6) << l.capacity // numbers
            << std::setw(7) << std::fixed << std::setprecision(1) << used(s[i]) << "%" << (l.usable() ? "" : "  UNSAFE") << "\n"; // percentage and flag
    } // end of loop
} // end of reportShelters

inline void Planner::reportTeams(ostream& out) const { // where every resource is
    for (int i = 0; i < teams.size(); i++) { // each team
        out << teams[i].code << " (" << teams[i].type << ") at " << locs[teams[i].loc].name << " - "; // identity and place
        if (teams[i].job == -1) out << "FREE\n"; // available
        else out << "on incident " << incidents[teams[i].job].id << "\n"; // busy
    } // end of loop
} // end of reportTeams

inline void Planner::reportIncidents(ostream& out) const { // active incidents, most urgent first
    DynArray<int> order = activeByPriority(); // merge-sorted
    if (order.size() == 0) out << "No active incidents.\n"; // empty case
    for (int k = 0; k < order.size(); k++) { // each incident
        const Incident& i = incidents[order[k]]; // shorthand
        out << "#" << i.id << " " << i.kind << " at " << locs[i.loc].name << " sev " << i.severity << " affected " << i.affected // facts
            << " t=" << i.time << " key " << priorityKey(i) << (i.state == PENDING ? " PENDING" : " DISPATCHED") << "\n"; // priority and state
    } // end of loop
} // end of reportIncidents

inline DynArray<long> Planner::riskScores() const { // GUI HOOK: danger score per place = sum of severity x people affected
    DynArray<long> risk; // one score per place
    for (int i = 0; i < locs.size(); i++) risk.push(0); // start at zero
    for (int i = 0; i < incidents.size(); i++) // add every active incident
        if (active(incidents[i])) risk[incidents[i].loc] += (long)incidents[i].severity * incidents[i].affected; // severity x people
    return risk; // indexed by location position
} // end of riskScores

inline void Planner::reportRisk(ostream& out) const { // places ranked by danger (quick sort)
    DynArray<long> risk = riskScores(); // one score per place
    DynArray<int> zones; // places with any risk
    for (int i = 0; i < locs.size(); i++) if (risk[i] > 0) zones.push(i); // collect them
    quickSort(zones, [&](int x, int y) { return risk[x] > risk[y]; }); // highest first
    if (zones.size() == 0) out << "No high-risk zones.\n"; // empty case
    for (int i = 0; i < zones.size(); i++) out << i + 1 << ". " << locs[zones[i]].name << " (risk " << risk[zones[i]] << ")\n"; // ranking
} // end of reportRisk

inline void Planner::reportBottlenecks(ostream& out) { // the busiest roads in the current plan, and what depends on them
    int n = graph.size(); // number of places
    DynArray<int> roads; // roads that carry anyone, each stored as its cell number u * n + v
    for (int u = 0; u < n; u++) for (int v : graph.neighbours(u)) // every road
        if (v > u && graph.at(u, v).load > 0) roads.push(u * n + v); // the plan already counted the people on it
    auto crowd = [&](int cell) { return graph.at(cell / n, cell % n).load; }; // people on the road in this cell
    quickSort(roads, [&](int x, int y) { return crowd(x) > crowd(y); }); // busiest first
    if (roads.size() == 0) out << "No traffic: order an evacuation first.\n"; // empty case
    for (int i = 0; i < roads.size() && i < 10; i++) { // the top ten
        int u = roads[i] / n, v = roads[i] % n; // recover the ends from the cell number
        const Road& r = graph.at(u, v); // the road
        out << locs[u].code << " - " << locs[v].code << ": " << r.load << " people, " << std::fixed << std::setprecision(1) // load
            << (double)r.load / r.capacity << " min to clear, " << statusName(graph.effective(u, v)) << ", blocking it strands " << strandedIfBlocked(u, v, reachableFromShelters()) << "\n"; // impact
    } // end of loop
} // end of reportBottlenecks

inline void Planner::reportDisconnected(ostream& out) const { // places with no route to any safe shelter
    DynArray<bool> seen = reachableFromShelters(); // BFS from the safe shelters
    int count = 0; // how many are cut off
    for (int i = 0; i < locs.size(); i++) // check each place
        if (!seen[i]) { out << locs[i].name << " (" << locs[i].population << " people) is cut off\n"; count++; } // report it
    if (count == 0) out << "Every location can reach a safe shelter.\n"; // all connected
} // end of reportDisconnected
