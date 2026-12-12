// planner_updates.h - everything that changes the situation: dispatch, road and shelter updates, incidents and undo.
// Included only from the bottom of planner.h, which declares these methods.
#pragma once // include only once

inline bool Planner::dispatch(ostream& out) { // send a team to the most urgent incident that can be served
    DynArray<Task> skipped; // tasks that cannot be served right now
    bool sent = false; // did we dispatch anything?
    while (!waiting.empty() && !sent) { // try tasks from most to least urgent
        Task task = waiting.extractMax(); // O(log n)
        int at = incidentIndex.find(task.id); // AVL lookup of the incident
        Incident& in = incidents[at]; // the record
        DynArray<double> dist; // distances from the incident
        DynArray<int> parent; // route links
        graph.dijkstra(in.loc, dist, parent); // one run serves all teams because roads are two-way
        int best = -1; // nearest qualified free team
        for (int t = 0; t < teams.size(); t++) { // examine every team
            if (teams[t].job != -1 || !canHandle(teams[t].type, in.kind)) continue; // busy or unqualified
            if (dist[teams[t].loc] >= UNREACHABLE) continue; // cannot get there
            if (best == -1 || dist[teams[t].loc] < dist[teams[best].loc]) best = t; // closer than the current best
        } // end of team search
        if (best == -1) { // nobody can take it
            out << "Incident " << in.id << " (" << in.kind << " at " << locs[in.loc].name << ") waits: no free, qualified, reachable team.\n"; // explain
            skipped.push(task); // keep it for later
            continue; // do not let it block less urgent tasks
        } // end of failure case
        remember(); // save the state before changing it
        teams[best].job = at; // mark the team busy
        in.team = best; // link the incident to it
        in.state = DISPATCHED; // update its state
        DynArray<int> path; // route the team will take
        Graph::route(parent, teams[best].loc, path); // this runs from the incident to the team
        out << teams[best].code << " dispatched to incident " << in.id << " (" << in.kind << ", severity " << in.severity << ", key " << (long)task.key << ")\n  route: "; // summary
        for (int i = path.size() - 1; i >= 0; i--) out << locs[path[i]].code << (i ? " > " : ""); // print it team-first
        double seconds = 0; // real travel time, without danger penalties
        for (int i = 0; i + 1 < path.size(); i++) seconds += graph.walkSeconds(path[i], path[i + 1]); // add each road
        out << "\n  ETA " << (int)(seconds / VEHICLE_SPEED_FACTOR) << " s\n"; // vehicle travel time
        sent = true; // done
    } // end of task loop
    for (int i = 0; i < skipped.size(); i++) waiting.insert(skipped[i]); // put unserved tasks back
    if (!sent && skipped.size() == 0) out << "No incidents are waiting.\n"; // nothing to do
    return sent; // tell the caller what happened
} // end of dispatch

inline bool Planner::setRoad(int u, int v, Status s) { // block, unblock or mark a road
    if (!isLoc(u) || !isLoc(v) || !graph.at(u, v).exists) return false; // no such road
    remember(); // save the state before changing it
    graph.setStatus(u, v, s); // apply
    replan(); // routes may have changed
    return true; // success
} // end of setRoad

inline bool Planner::setCapacity(int s, int capacity) { // change how many a shelter holds
    if (!isShelter(s) || capacity < 0 || capacity > 1000000) return false; // invalid request
    remember(); // save first
    locs[s].capacity = capacity; // apply
    replan(); // overflow is moved automatically, so occupancy never exceeds capacity
    return true; // success
} // end of setCapacity

inline bool Planner::setSafe(int s, bool safe) { // declare a shelter unsafe or safe again
    if (!isShelter(s)) return false; // only shelters
    remember(); // save first
    locs[s].safe = safe; // apply
    replan(); // move people if needed
    return true; // success
} // end of setSafe

inline bool Planner::setHold(int b, bool hold) { // cancel (hold) or restore a building's allocation
    if (!isLoc(b) || locs[b].population == 0) return false; // nobody there to allocate
    remember(); // save first
    locs[b].hold = hold; // apply
    replan(); // free or retake shelter space
    return true; // success
} // end of setHold

inline bool Planner::setPreferred(int b, int s) { // revise an allocation by choosing the shelter (-1 = automatic)
    if (!isLoc(b) || locs[b].population == 0 || (s != -1 && !isShelter(s))) return false; // invalid request
    remember(); // save first
    locs[b].preferred = s; // apply
    replan(); // rebuild with the preference
    return true; // success
} // end of setPreferred

inline int Planner::registerIncident(int loc, const string& kind, int severity, int affected) { // new report; returns its id or -1
    if (!isLoc(loc) || !validKind(kind) || severity < 1 || severity > 5 || affected < 0 || affected > 100000) return -1; // reject
    int id = 0, clock = 0; // next free id and latest time seen
    for (int i = 0; i < incidents.size(); i++) { // look at all records
        if (incidents[i].id >= id) id = incidents[i].id + 1; // ids are never reused
        if (incidents[i].time > clock) clock = incidents[i].time; // simulated clock
    } // end of scan
    remember(); // save first
    Incident in{id, loc, severity, affected, clock + 1, kind, PENDING, -1}; // the new record
    incidents.push(in); // store it
    incidentIndex.insert(id, incidents.size() - 1); // index it
    waiting.insert({(double)priorityKey(in), id}); // queue it
    replan(); // the new threat changes hazards and who is served first
    return id; // tell the operator the id
} // end of registerIncident

inline bool Planner::complete(int id) { // a dispatched team has finished
    int at = incidentIndex.find(id); // AVL search
    if (at == -1 || incidents[at].state != DISPATCHED) return false; // only dispatched incidents can finish
    remember(); // save first
    Team& team = teams[incidents[at].team]; // the team involved
    team.loc = incidents[at].loc; // it is now at the scene
    team.job = -1; // and free again
    incidents[at].state = DONE; // close the incident
    incidentIndex.erase(id); // AVL deletion: no longer active
    replan(); // the hazard is gone, but evacuees stay until the all-clear
    return true; // success
} // end of complete

inline bool Planner::cancel(int id) { // false alarm or duplicate report
    int at = incidentIndex.find(id); // AVL search
    if (at == -1) return false; // unknown or already closed
    remember(); // save first
    if (incidents[at].state == DISPATCHED) teams[incidents[at].team].job = -1; // release the team
    else waiting.remove(id); // or take it out of the queue
    incidents[at].state = CANCELLED; // keep the record for history
    incidentIndex.erase(id); // remove from the active index
    replan(); // update hazards and evacuation
    return true; // success
} // end of cancel

inline bool Planner::undo(ostream& out) { // reverse the most recent change of any kind
    if (history.empty()) { out << "Nothing to undo.\n"; return false; } // empty stack
    Snapshot old = history.pop(); // newest change first (LIFO)
    for (int i = 0; i < incidents.size(); i++) incidentIndex.erase(incidents[i].id); // empty the index of current ids
    for (int i = 0; i < old.roads.size(); i++) graph.setStatus(old.roads[i].u, old.roads[i].v, old.roads[i].status); // restore roads
    locs = old.locs; // restore places
    incidents = old.incidents; // restore incidents
    teams = old.teams; // restore teams
    evacuated = old.evacuated; // restore the evacuation list
    scope = old.scope; // restore the order
    rebuild(); // recreate the index and the priority queue
    replan(); // recreate hazards and the plan
    out << "Last change undone.\n"; // confirm
    return true; // success
} // end of undo

inline void Planner::remember() { // push the current state before changing it: O(V + E + records)
    Snapshot s; // the copy
    for (int u = 0; u < graph.size(); u++) for (int v : graph.neighbours(u)) // every road
        if (v > u) s.roads.push({u, v, graph.at(u, v).status}); // its condition, stored once
    s.locs = locs; // places
    s.incidents = incidents; // incidents
    s.teams = teams; // teams
    s.evacuated = evacuated; // evacuation list
    s.scope = scope; // order in force
    history.push(s); // onto the stack
} // end of remember

inline void Planner::rebuild() { // make the index and queue agree with the incident records
    waiting.clear(); // empty the queue
    for (int i = 0; i < incidents.size(); i++) { // each record
        if (active(incidents[i])) incidentIndex.insert(incidents[i].id, i); // active ones are indexed
        else incidentIndex.erase(incidents[i].id); // closed ones are not
        if (incidents[i].state == PENDING) waiting.insert({(double)priorityKey(incidents[i]), incidents[i].id}); // pending ones are queued
    } // end of records
} // end of rebuild
