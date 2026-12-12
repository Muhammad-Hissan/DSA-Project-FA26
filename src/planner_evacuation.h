// planner_evacuation.h - hazards, shelter allocation, the evacuation plan and connectivity checks.
// Included only from the bottom of planner.h, which declares these methods.
#pragma once // include only once

inline void Planner::replan() { // rebuild hazards and the whole plan from the current facts, so neither can go out of date
    applyHazards(); // incidents decide which roads and shelters are dangerous
    plan.clear(); // forget old assignments
    unserved.clear(); // forget old failures
    for (int i = 0; i < locs.size(); i++) locs[i].occupancy = 0; // empty every shelter
    if (scope == NONE) return; // no evacuation ordered
    DynArray<bool> queued; // which buildings are already in the order list
    for (int i = 0; i < locs.size(); i++) queued.push(false); // none yet
    DynArray<int> order; // buildings in the order they get shelter space
    DynArray<int> urgent = activeByPriority(); // most urgent incidents first
    for (int k = 0; k < urgent.size(); k++) { // buildings under threat are served first
        const Incident& in = incidents[urgent[k]]; // the incident
        if (in.kind == "MEDICAL" || queued[in.loc]) continue; // a medical case does not empty a building
        markEvacuating(in.loc); // it stays on the list even after the incident closes
        queued[in.loc] = true; // add once
        order.push(in.loc); // in priority order
    } // end of incident buildings
    for (int k = 0; k < evacuated.size(); k++) // then everyone told to leave earlier and not yet given the all-clear
        if (!queued[evacuated[k]]) order.push(evacuated[k]); // in the order they were told
    for (int k = 0; k < order.size(); k++) allocate(order[k]); // greedy allocation in that order
    for (int i = 0; i < plan.size(); i++) timeAllocation(plan[i]); // queueing is known only once all loads are in
} // end of replan

inline void Planner::orderEvacuation(Scope wanted) { // stand down, evacuate incident buildings, or evacuate everyone
    remember(); // so it can be undone
    scope = wanted; // record the order
    for (int i = 0; i < locs.size(); i++) locs[i].evacuating = false; // start a fresh list
    evacuated.clear(); // empty it
    for (int i = 0; wanted == WHOLE_CAMPUS && i < locs.size(); i++) markEvacuating(i); // everyone, in id order
    replan(); // incident buildings are added inside
} // end of orderEvacuation

inline bool Planner::allClear(int b) { // one building's people may go back
    if (!isLoc(b) || !locs[b].evacuating) return false; // it was not evacuating
    for (int i = 0; i < incidents.size(); i++) // refuse while the danger is still there
        if (incidents[i].loc == b && incidents[i].kind != "MEDICAL" && active(incidents[i])) return false; // still unsafe
    remember(); // so it can be undone
    locs[b].evacuating = false; // clear the flag
    for (int k = 0; k < evacuated.size(); k++) if (evacuated[k] == b) { evacuated.removeAt(k); break; } // drop it from the list
    replan(); // free its shelter space
    return true; // success
} // end of allClear

inline void Planner::markEvacuating(int b) { // add a place to the evacuation list once
    if (locs[b].evacuating || locs[b].population == 0) return; // already there, or nobody to move
    locs[b].evacuating = true; // set the flag
    evacuated.push(b); // remember the order
} // end of markEvacuating

inline void Planner::applyHazards() { // derive dangers from the active incidents; nothing the operator set is overwritten
    graph.clearOverlays(); // start with no hazards and no crowds
    for (int i = 0; i < locs.size(); i++) locs[i].threatened = false; // start clean
    for (int i = 0; i < incidents.size(); i++) { // each incident
        const Incident& in = incidents[i]; // shorthand
        if (!active(in) || in.kind == "MEDICAL") continue; // closed or medical cases endanger no roads
        bool spreads = in.kind == "FIRE" || in.kind == "GAS_LEAK"; // smoke and gas reach neighbouring places
        if (isShelter(in.loc)) locs[in.loc].threatened = true; // emergency inside a shelter
        for (int v : graph.neighbours(in.loc)) { // neighbours of the scene
            graph.setHazard(in.loc, v, true); // the road past the scene is a last resort
            if (spreads && isShelter(v)) locs[v].threatened = true; // a shelter one road from fire or gas
        } // end of neighbours
    } // end of incidents
} // end of applyHazards

inline void Planner::timeAllocation(Allocation& a) const { // real walking time plus the wait at the most crowded road
    double queue = 0; // longest wait on the route
    a.walk = 0; // start the sum
    for (int k = 0; k + 1 < a.path.size(); k++) { // each road walked
        const Road& r = graph.at(a.path[k], a.path[k + 1]); // the road
        a.walk += graph.walkSeconds(a.path[k], a.path[k + 1]); // time on foot
        double wait = 60.0 * r.load / r.capacity; // seconds for everyone using it to get through
        if (wait > queue) queue = wait; // the narrowest point decides
    } // end of roads
    a.total = a.walk + queue; // simple, slightly pessimistic estimate
} // end of timeAllocation

inline DynArray<int> Planner::activeByPriority() const { // positions of active incidents, most urgent first
    DynArray<int> order; // result
    for (int i = 0; i < incidents.size(); i++) // all records
        if (active(incidents[i])) order.push(i); // only active ones
    mergeSort(order, [&](int x, int y) { return priorityKey(incidents[x]) > priorityKey(incidents[y]); }); // by priority key
    return order; // hand back the list
} // end of activeByPriority

inline void Planner::allocate(int b) { // place the people of one building into shelters
    int people = locs[b].population; // how many need a place
    if (people == 0) return; // nothing to do
    if (locs[b].hold) { unserved.push({b, people, "allocation cancelled by operator"}); return; } // respect the hold
    DynArray<double> dist; // distances from this building
    DynArray<int> parent; // route links
    graph.dijkstra(b, dist, parent); // cheapest routes under current road conditions
    DynArray<int> shelters; // candidate shelters
    for (int i = 0; i < locs.size(); i++) if (isShelter(i)) shelters.push(i); // all of them
    int pref = locs[b].preferred; // operator's choice, if any
    mergeSort(shelters, [&](int x, int y) { // order candidates
        if ((x == pref) != (y == pref)) return x == pref; // the preferred shelter goes first
        return dist[x] < dist[y]; // otherwise nearest first
    }); // end of ordering rule
    string skipped; // why earlier candidates were rejected
    for (int k = 0; k < shelters.size() && people > 0; k++) { // try candidates until everyone is placed
        Location& s = locs[shelters[k]]; // candidate
        if (dist[shelters[k]] >= UNREACHABLE) { skipped += s.name + " unreachable; "; continue; } // no route
        if (!s.usable()) { skipped += s.name + " unsafe; "; continue; } // threatened
        int space = s.capacity - s.occupancy; // room left
        if (space <= 0) { skipped += s.name + " full; "; continue; } // no room
        Allocation a; // new assignment
        a.from = b; // origin
        a.to = shelters[k]; // destination
        a.people = people < space ? people : space; // never exceed the remaining room
        Graph::route(parent, shelters[k], a.path); // rebuild the route with a stack
        a.note = (shelters[k] == pref ? "operator's choice" : "quickest usable shelter") + (skipped.empty() ? string() : " (passed over: " + skipped + ")"); // explain
        for (int i = 0; i + 1 < a.path.size(); i++) graph.addLoad(a.path[i], a.path[i + 1], a.people); // later groups feel this crowd
        plan.push(a); // record it
        s.occupancy += a.people; // take the space
        people -= a.people; // fewer left to place
        if (people > 0) skipped += s.name + " filled up; "; // explains the split
    } // end of candidate loop
    if (people > 0) unserved.push({b, people, "no feasible shelter: " + (skipped.empty() ? string("none defined") : skipped)}); // say why
} // end of allocate

inline DynArray<bool> Planner::reachableFromShelters() const { // which places can reach at least one safe shelter
    DynArray<bool> seen; // visited marks
    DynArray<int> order; // visiting order (not needed here)
    for (int i = 0; i < graph.size(); i++) seen.push(false); // nothing visited
    for (int i = 0; i < locs.size(); i++) if (isShelter(i) && locs[i].usable()) graph.bfs(i, seen, order); // shared marks: O(V + E) total
    return seen; // true means connected
} // end of reachableFromShelters

inline int Planner::strandedIfBlocked(int u, int v, const DynArray<bool>& before) { // what-if test for a single road
    Status old = graph.at(u, v).status; // remember the current state
    graph.setStatus(u, v, BLOCKED); // pretend it is blocked
    DynArray<bool> after = reachableFromShelters(); // connectivity then
    graph.setStatus(u, v, old); // restore the truth
    int people = 0; // people newly cut off
    for (int i = 0; i < locs.size(); i++) if (before[i] && !after[i]) people += locs[i].population; // count them
    return people; // the road's criticality
} // end of strandedIfBlocked
