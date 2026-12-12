// api.h - GUI HOOK: the one place a graphical interface needs. Text commands go in, one line of JSON comes out.
// GUI developer: start "./planner --api" as a child process, write a command line, read one reply line. See GUI_HANDOFF.md.
// Do not copy any routing or allocation logic into the GUI; ask this layer, so the GUI and terminal always agree.
#pragma once // include only once
#include "planner.h" // all data and decisions come from the Planner

inline string jsonText(const string& s) { // turn any text into a safe JSON string
    string out = "\""; // opening quote
    for (char c : s) { // each character
        if (c == '"' || c == '\\') { out += '\\'; out += c; } // these two must be escaped
        else if (c == '\n') out += "\\n"; // a raw line break would split our one-line reply
        else if ((unsigned char)c < 32) out += ' '; // other control characters are not allowed in JSON
        else out += c; // ordinary character
    } // end of loop
    return out + "\""; // closing quote
} // end of quoted

struct Coordinates { // map positions, needed only for drawing, so they live here and not in the Planner
    DynArray<double> lat, lon; // one entry per location id
    DynArray<bool> known; // whether the file supplied that location
    void load(const Planner& p, const string& csv) { // read "id,code,name,type,population,lat,lon"
        lat.clear(); lon.clear(); known.clear(); // start fresh
        for (int i = 0; i < p.locs.size(); i++) { lat.push(0); lon.push(0); known.push(false); } // nothing known yet
        std::ifstream in(csv); // a missing file is not an error: positions are simply reported as null
        string line, cell[7]; // one row and its seven fields
        while (std::getline(in, line)) { // each row
            std::istringstream row(line); // split the row
            int n = 0; // fields read
            while (n < 7 && std::getline(row, cell[n], ',')) n++; // split at commas
            int at = n == 7 ? p.findCode(cell[1]) : -1; // match by code; the header row matches nothing
            if (at == -1) continue; // not one of our places
            std::istringstream numbers(cell[5] + " " + cell[6]); // latitude and longitude
            double a, b; // parsed values
            if (numbers >> a >> b) { lat[at] = a; lon[at] = b; known[at] = true; } // store only valid numbers
        } // end of rows
    } // end of load
}; // end of Coordinates

inline string stateJson(Planner& p, const Coordinates& xy) { // GUI HOOK: everything there is to show, as one JSON object
    std::ostringstream j; // the text being built
    j << std::fixed << std::setprecision(7); // enough decimals for map coordinates
    const char* sep = ""; // becomes "," after the first item of each list
    auto next = [&]() { j << sep; sep = ","; }; // writes the comma between list items
    auto list = [&](const char* name) { j << "],\"" << name << "\":["; sep = ""; }; // close one list and open the next
    DynArray<long> risk = p.riskScores(); // danger score per place
    j << "{\"scope\":" << (int)p.scope << ",\"locations\":["; // GUI HOOK: places (map markers, shelter gauges)
    for (int i = 0; i < p.locs.size(); i++) { // every place
        const Location& l = p.locs[i]; // shorthand
        next(); // comma
        j << "{\"id\":" << l.id << ",\"code\":" << jsonText(l.code) << ",\"name\":" << jsonText(l.name) << ",\"type\":" << jsonText(l.type) // identity
          << ",\"population\":" << l.population << ",\"capacity\":" << l.capacity << ",\"occupancy\":" << l.occupancy // numbers
          << ",\"usable\":" << (l.usable() ? "true" : "false") << ",\"evacuating\":" << (l.evacuating ? "true" : "false") // flags
          << ",\"hold\":" << (l.hold ? "true" : "false") << ",\"preferred\":" << l.preferred << ",\"risk\":" << risk[i]; // operator settings and danger
        if (xy.known[i]) j << ",\"lat\":" << xy.lat[i] << ",\"lon\":" << xy.lon[i] << "}"; // position
        else j << ",\"lat\":null,\"lon\":null}"; // no position available
    } // end of places
    list("roads"); // GUI HOOK: roads (map lines; colour by "effective", thickness by "load")
    for (int u = 0; u < p.graph.size(); u++) for (int v : p.graph.neighbours(u)) { // every road
        const Road& r = p.graph.at(u, v); // the cell
        if (v < u) continue; // already listed from the other end
        next(); // comma
        j << "{\"from\":" << u << ",\"to\":" << v << ",\"seconds\":" << r.cost << ",\"capacity\":" << r.capacity // facts
          << ",\"status\":" << jsonText(statusName(r.status)) << ",\"effective\":" << jsonText(statusName(p.graph.effective(u, v))) // reported and actual condition
          << ",\"load\":" << r.load << "}"; // people routed over it
    } // end of roads
    list("incidents"); // GUI HOOK: incidents (alert list)
    for (int i = 0; i < p.incidents.size(); i++) { // every record, closed ones too
        const Incident& n = p.incidents[i]; // shorthand
        const char* states[] = {"PENDING", "DISPATCHED", "DONE", "CANCELLED"}; // same order as the enum
        next(); // comma
        j << "{\"id\":" << n.id << ",\"location\":" << n.loc << ",\"kind\":" << jsonText(n.kind) << ",\"severity\":" << n.severity // facts
          << ",\"affected\":" << n.affected << ",\"time\":" << n.time << ",\"priority\":" << priorityKey(n) // urgency
          << ",\"state\":" << jsonText(states[n.state]) << ",\"team\":" << (n.team >= 0 ? jsonText(p.teams[n.team].code) : "null") << "}"; // progress
    } // end of incidents
    list("teams"); // GUI HOOK: rescue teams (resource panel)
    for (int i = 0; i < p.teams.size(); i++) { // every team
        const Team& t = p.teams[i]; // shorthand
        next(); // comma
        j << "{\"code\":" << jsonText(t.code) << ",\"type\":" << jsonText(t.type) << ",\"location\":" << t.loc // identity and place
          << ",\"incident\":" << (t.job >= 0 ? std::to_string(p.incidents[t.job].id) : "null") << "}"; // current job
    } // end of teams
    list("plan"); // GUI HOOK: evacuation assignments (animated routes)
    for (int i = 0; i < p.plan.size(); i++) { // every group
        const Allocation& a = p.plan[i]; // shorthand
        next(); // comma
        j << "{\"from\":" << a.from << ",\"to\":" << a.to << ",\"people\":" << a.people << ",\"walkSeconds\":" << (long)a.walk // who and how long
          << ",\"totalSeconds\":" << (long)a.total << ",\"reason\":" << jsonText(a.note) << ",\"path\":["; // explanation
        for (int k = 0; k < a.path.size(); k++) j << (k ? "," : "") << a.path[k]; // location ids in walking order
        j << "]}"; // end of this group
    } // end of plan
    list("unserved"); // GUI HOOK: people without a shelter (warning banner)
    for (int i = 0; i < p.unserved.size(); i++) { // every failure
        next(); // comma
        j << "{\"location\":" << p.unserved[i].loc << ",\"people\":" << p.unserved[i].people << ",\"reason\":" << jsonText(p.unserved[i].reason) << "}"; // details
    } // end of unserved
    j << "]}"; // close the last list and the object
    return j.str(); // the finished text
} // end of stateJson

inline string apiCommand(Planner& p, const Coordinates& xy, const string& line) { // GUI HOOK: run one command, return one JSON line
    std::istringstream in(line); // split the command into words
    string cmd, a, b, extra; // command name and up to two text arguments
    in >> cmd; // the name
    std::ostringstream said; // messages produced by the planner
    bool ok = false; // did the command succeed?
    int n = 0, m = 0; // numeric arguments
    auto place = [&](const string& t) { return p.findCode(t); }; // code or id to position, -1 if unknown
    if (cmd == "state") ok = true; // just return the data
    else if (cmd == "evacuate" && in >> n && n >= NONE && n <= WHOLE_CAMPUS) { p.orderEvacuation((Scope)n); ok = true; } // 0, 1 or 2
    else if (cmd == "dispatch") ok = p.dispatch(said); // next most urgent incident
    else if (cmd == "complete" && in >> n) ok = p.complete(n); // incident id
    else if (cmd == "cancel" && in >> n) ok = p.cancel(n); // incident id
    else if (cmd == "register" && in >> a >> b >> n >> m) ok = p.registerIncident(place(a), b, n, m) != -1; // place kind severity affected
    else if (cmd == "road" && in >> a >> b >> extra) { // two places and a status word
        for (int s = OPEN; s <= BLOCKED; s++) if (extra == statusName((Status)s)) ok = p.setRoad(place(a), place(b), (Status)s); // match the word
    } // end of road
    else if (cmd == "capacity" && in >> a >> n) ok = p.setCapacity(place(a), n); // shelter and new size
    else if (cmd == "safe" && in >> a >> n && (n == 0 || n == 1)) ok = p.setSafe(place(a), n); // 1 safe, 0 unsafe
    else if (cmd == "hold" && in >> a >> n && (n == 0 || n == 1)) ok = p.setHold(place(a), n); // 1 cancel, 0 restore
    else if (cmd == "prefer" && in >> a >> b) ok = (b == "auto" || place(b) != -1) && p.setPreferred(place(a), b == "auto" ? -1 : place(b)); // choose a shelter
    else if (cmd == "allclear" && in >> a) ok = p.allClear(place(a)); // building
    else if (cmd == "undo") ok = p.undo(said); // reverse the last change
    else if (cmd == "save" && in >> a) ok = p.save(a); // file name
    std::ostringstream extraData; // optional additional field
    if (cmd == "critical") { // GUI HOOK: roads whose blocking would strand people (slower, so only on request)
        DynArray<Task> weak = p.criticalRoads(); // worst first
        int size = p.graph.size(); // to decode the cell number
        extraData << ",\"critical\":["; // open the list
        for (int i = 0; i < weak.size(); i++) extraData << (i ? "," : "") << "{\"from\":" << weak[i].id / size << ",\"to\":" << weak[i].id % size << ",\"stranded\":" << (int)weak[i].key << "}"; // one road
        extraData << "]"; // close it
        ok = true; // success
    } // end of critical
    string message = said.str(); // what the planner wanted to tell the operator
    if (!ok && message.empty()) message = "Rejected: unknown command or invalid request."; // always explain a failure
    return string("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":" + jsonText(message) + extraData.str() + ",\"state\":" + stateJson(p, xy) + "}"; // one line
} // end of apiCommand
