// planner_io.h - reading the dataset, saving the situation, and finding a place by code or id.
// Included only from the bottom of planner.h, which declares these methods.
#pragma once // include only once

inline bool Planner::load(const string& file, string& error) { // read the dataset; used once on a fresh Planner
    std::ifstream in(file); // open the file
    if (!in) { error = "cannot open " + file; return false; } // missing file
    string line, section; // current line and current section name
    int left = 0, lineNo = 0, seenSections = 0; // rows still expected, line counter, one bit per section already read
    const string names[] = {"LOCATIONS", "ROADS", "SHELTERS", "TEAMS", "INCIDENTS", "STATE"}; // STATE exists only in saved files
    while (std::getline(in, line)) { // read line by line
        lineNo++; // for helpful error messages
        std::istringstream words(line); // split into words
        string first; // the first word
        if (!(words >> first) || first[0] == '#') continue; // skip blank lines and comments
        std::istringstream row(line); // fresh reader over the whole line
        bool ok = true; // becomes false if the row is invalid
        if (left == 0) { // we expect a section header such as "ROADS 133"
            row >> section >> left; // read name and row count
            int which = -1; // position of this name in the list
            for (int i = 0; i < 6; i++) if (section == names[i]) which = i; // look it up
            ok = !row.fail() && left >= 0 && which >= 0 && !(seenSections & (1 << which)); // known, counted, and not repeated
            ok = ok && (which == 0 ? left > 0 && left <= 5000 : (seenSections & 1) != 0); // locations must come first
            if (ok) { seenSections |= 1 << which; if (which == 0) graph.resize(left); } // mark it, and size the matrix
        } else { // a data row of the current section
            left--; // one fewer expected
            if (section == "LOCATIONS") ok = readLocation(row); // parse a place
            else if (section == "ROADS") ok = readRoad(row); // parse a road
            else if (section == "SHELTERS") ok = readShelter(row); // parse a shelter capacity
            else if (section == "TEAMS") ok = readTeam(row); // parse a team
            else if (section == "INCIDENTS") ok = readIncident(row); // parse an incident
            else ok = readState(row); // parse a saved setting
        } // end of row handling
        if (!ok) { error = "invalid data on line " + std::to_string(lineNo) + ": " + line; return false; } // refuse bad input
    } // end of file loop
    if (left != 0 || (seenSections & 31) != 31) { error = "file is incomplete"; return false; } // the first five sections are required
    for (int i = 0; i < locs.size(); i++) byCode.push(i); // collect every position
    mergeSort(byCode, [&](int x, int y) { return locs[x].code < locs[y].code; }); // sort by code so we can binary search
    source = file; // remember where the data came from
    rebuild(); // index and queue the incidents
    replan(); // apply hazards and any saved evacuation
    return true; // everything loaded
} // end of load

inline bool Planner::save(const string& file) const { // write the whole current situation in a form load() can read back
    if (file.empty() || file == source) return false; // never destroy the original dataset
    std::ofstream out(file); // create the file
    if (!out) return false; // the folder may not exist or be writable
    int roads = 0, shelters = 0; // row counts must be written before the rows
    for (int u = 0; u < graph.size(); u++) for (int v : graph.neighbours(u)) roads += v > u; // count each road once
    for (int i = 0; i < locs.size(); i++) shelters += isShelter(i); // count shelters
    out << "# saved by the evacuation planner\nLOCATIONS " << locs.size() << "\n"; // header
    for (int i = 0; i < locs.size(); i++) out << locs[i].id << " " << locs[i].code << " " << locs[i].name << " " << locs[i].type << " " << locs[i].population << "\n"; // places
    out << "ROADS " << roads << "\n"; // header
    for (int u = 0; u < graph.size(); u++) for (int v : graph.neighbours(u)) { // every road
        const Road& r = graph.at(u, v); // the cell
        if (v > u) out << u << " " << v << " " << r.cost << " " << r.capacity << " " << statusName(r.status) << "\n"; // written once
    } // end of roads
    out << "SHELTERS " << shelters << "\n"; // header
    for (int i = 0; i < locs.size(); i++) if (isShelter(i)) out << i << " " << locs[i].capacity << "\n"; // capacities
    out << "TEAMS " << teams.size() << "\n"; // header
    for (int i = 0; i < teams.size(); i++) out << teams[i].id << " " << teams[i].code << " " << teams[i].type << " " << teams[i].loc << "\n"; // teams
    out << "INCIDENTS " << incidents.size() << "\n"; // header
    for (int i = 0; i < incidents.size(); i++) { // every incident, closed ones too
        const Incident& n = incidents[i]; // shorthand
        out << n.id << " " << n.loc << " " << n.kind << " " << n.severity << " " << n.affected << " " << n.time << "\n"; // same layout as the dataset
    } // end of incidents
    std::ostringstream state; // settings the five dataset sections cannot express
    int rows = 0; // how many settings there are
    state << "SCOPE " << (int)scope << "\n"; rows++; // evacuation order in force
    for (int i = 0; i < evacuated.size(); i++) { state << "EVACUATE " << evacuated[i] << "\n"; rows++; } // in order
    for (int i = 0; i < locs.size(); i++) { // per-place settings
        if (!locs[i].safe) { state << "UNSAFE " << i << "\n"; rows++; } // declared unsafe
        if (locs[i].hold) { state << "HOLD " << i << "\n"; rows++; } // cancelled allocation
        if (locs[i].preferred != -1) { state << "PREFER " << i << " " << locs[i].preferred << "\n"; rows++; } // chosen shelter
    } // end of places
    for (int i = 0; i < incidents.size(); i++) { // incidents that are no longer pending
        if (incidents[i].state == DISPATCHED) { state << "JOB " << i << " " << incidents[i].team << "\n"; rows++; } // team at work
        else if (incidents[i].state != PENDING) { state << "CLOSED " << i << " " << (int)incidents[i].state << "\n"; rows++; } // finished
    } // end of incidents
    out << "STATE " << rows << "\n" << state.str(); // append the settings
    return out.good(); // false if the disk filled up
} // end of save

inline int Planner::findCode(const string& text) const { // let the user type either a code (H9) or an id (1)
    int lo = 0, hi = byCode.size() - 1; // binary search over the code-sorted list: O(log V)
    while (lo <= hi) { // while some candidates remain
        int mid = lo + (hi - lo) / 2; // look at the middle one
        const string& code = locs[byCode[mid]].code; // its code
        if (code == text) return byCode[mid]; // found
        if (code < text) lo = mid + 1; else hi = mid - 1; // discard the half that cannot contain it
    } // end of search
    if (text.empty() || text.size() > 6 || text.find_first_not_of("0123456789") != string::npos) return -1; // not a number either
    return locIndex.find(std::stoi(text)); // AVL search by id: O(log V)
} // end of findCode

inline bool Planner::readState(std::istringstream& row) { // one saved setting, such as "HOLD 12"
    string what; // setting name
    int a = -1, b = -1; // its numbers
    row >> what >> a; // every setting has at least one number
    if (row.fail()) return false; // malformed
    row >> b; // some have a second
    if (what == "SCOPE" && a >= NONE && a <= WHOLE_CAMPUS) scope = (Scope)a; // evacuation order
    else if (what == "EVACUATE" && isLoc(a)) markEvacuating(a); // list entry
    else if (what == "UNSAFE" && isShelter(a)) locs[a].safe = false; // unsafe shelter
    else if (what == "HOLD" && isLoc(a)) locs[a].hold = true; // held building
    else if (what == "PREFER" && isLoc(a) && isShelter(b)) locs[a].preferred = b; // chosen shelter
    else if (what == "JOB" && a >= 0 && a < incidents.size() && b >= 0 && b < teams.size() && teams[b].job == -1) { // team at work
        incidents[a].state = DISPATCHED; incidents[a].team = b; teams[b].job = a; // link both ways
    } else if (what == "CLOSED" && a >= 0 && a < incidents.size() && (b == DONE || b == CANCELLED)) incidents[a].state = (IncidentState)b; // finished
    else return false; // unknown or inconsistent
    return true; // accepted
} // end of readState

inline bool Planner::readLocation(std::istringstream& row) { // "id code name type population"
    Location l; // new record
    row >> l.id >> l.code >> l.name >> l.type >> l.population; // read the fields (the limit below keeps road loads within int)
    if (row.fail() || l.id != locs.size() || l.id >= graph.size() || l.population < 0 || l.population > 100000) return false; // ids must run 0,1,2,...
    if (l.type != "BUILDING" && l.type != "SHELTER" && l.type != "JUNCTION" && l.type != "GATE") return false; // unknown type
    for (int i = 0; i < locs.size(); i++) if (locs[i].code == l.code) return false; // codes must be unique
    locs.push(l); // store
    locIndex.insert(l.id, l.id); // index by id (sequential ids force rotations)
    return true; // accepted
} // end of readLocation

inline bool Planner::readRoad(std::istringstream& row) { // "from to cost capacity status"
    int u, v, cost, cap; // numbers
    string s; // status word
    row >> u >> v >> cost >> cap >> s; // read them
    if (row.fail() || !isLoc(u) || !isLoc(v) || u == v || cost <= 0 || cap <= 0 || graph.at(u, v).exists) return false; // validate
    for (int k = 0; k < 4; k++) // match the status word
        if (s == statusName((Status)k)) { graph.addRoad(u, v, cost, cap, (Status)k); return true; } // add the road
    return false; // unknown status
} // end of readRoad

inline bool Planner::readShelter(std::istringstream& row) { // "locationId capacity"
    int id, cap; // numbers
    row >> id >> cap; // read them
    if (row.fail() || !isShelter(id) || cap < 0) return false; // must refer to a shelter
    locs[id].capacity = cap; // store
    return true; // accepted
} // end of readShelter

inline bool Planner::readTeam(std::istringstream& row) { // "id code type locationId"
    Team t; // new record
    row >> t.id >> t.code >> t.type >> t.loc; // read the fields
    if (row.fail() || !isLoc(t.loc) || (t.type != "AMBULANCE" && t.type != "FIRE" && t.type != "SECURITY")) return false; // validate
    for (int i = 0; i < teams.size(); i++) if (teams[i].id == t.id) return false; // ids must be unique
    teams.push(t); // store
    return true; // accepted
} // end of readTeam

inline bool Planner::readIncident(std::istringstream& row) { // "id locationId kind severity affected time"
    Incident in; // new record
    row >> in.id >> in.loc >> in.kind >> in.severity >> in.affected >> in.time; // read the fields
    if (row.fail() || in.id < 0 || !isLoc(in.loc) || !validKind(in.kind)) return false; // identity checks
    if (in.severity < 1 || in.severity > 5 || in.affected < 0 || in.time < 0) return false; // range checks
    for (int i = 0; i < incidents.size(); i++) if (incidents[i].id == in.id) return false; // ids must be unique
    incidents.push(in); // store; load() indexes and queues afterwards
    return true; // accepted
} // end of readIncident
