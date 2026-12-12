// model.h - the records the planner works with, and the rules that rank and match them.
#pragma once // include only once
#include <string> // names and messages
#include "graph.h" // campus network and our data structures

using std::string; // saves writing std::string everywhere

const int VEHICLE_SPEED_FACTOR = 3; // assumption: rescue vehicles move three times faster than walking

struct Location { // one place on campus
    int id = 0; // unique number, also its row in the matrix
    string code, name, type; // short code, full name, and BUILDING / SHELTER / JUNCTION / GATE
    int population = 0; // people who would need evacuating from here
    int capacity = 0, occupancy = 0; // shelter only: space available and space used
    bool safe = true; // shelter only: false if the operator declared it unsafe
    bool threatened = false; // shelter only: set automatically while an emergency is beside it
    bool evacuating = false; // true from the evacuation order until the all-clear
    bool hold = false; // true when the operator cancelled this building's allocation
    int preferred = -1; // shelter the operator chose for this building, or -1 for automatic
    bool usable() const { return safe && !threatened; } // may evacuees be sent here?
}; // end of Location
enum IncidentState { PENDING, DISPATCHED, DONE, CANCELLED }; // life cycle of an incident
struct Incident { // one emergency report
    int id = 0, loc = 0, severity = 1, affected = 0, time = 0; // identity, place, seriousness 1-5, people, minute received
    string kind; // FIRE, GAS_LEAK, MEDICAL, STRUCTURAL or WEATHER
    IncidentState state = PENDING; // where it is in its life cycle
    int team = -1; // position of the assigned team, or -1
}; // end of Incident
struct Team { // one rescue resource
    int id = 0, loc = 0; // identity and current place
    string code, type; // short name and AMBULANCE / FIRE / SECURITY
    int job = -1; // position of the incident it is handling, or -1 when free (this prevents double assignment)
}; // end of Team
struct Allocation { // one group of people sent to one shelter
    int from = 0, to = 0, people = 0; // building, shelter and group size
    double walk = 0; // real walking seconds along the route
    double total = 0; // walking plus queueing at the busiest road on the route
    DynArray<int> path; // the places walked through, in order
    string note; // why this shelter was chosen
}; // end of Allocation
struct Unserved { int loc = 0, people = 0; string reason; }; // people we could not place, and why
enum Scope { NONE, INCIDENTS_ONLY, WHOLE_CAMPUS }; // who is being evacuated
struct RoadState { int u, v; Status status; }; // one road's operator-reported condition
struct Snapshot { // everything an operator can change; the plan, heap and index are rebuilt from it
    DynArray<RoadState> roads; // road conditions
    DynArray<Location> locs; // shelter settings, holds, preferences and evacuation flags
    DynArray<Incident> incidents; // incident records
    DynArray<Team> teams; // team positions and jobs
    DynArray<int> evacuated; // order in which buildings were told to leave
    Scope scope = NONE; // which evacuation order is in force
}; // end of Snapshot

inline bool validKind(const string& k) { // reject unknown incident types
    return k == "FIRE" || k == "GAS_LEAK" || k == "MEDICAL" || k == "STRUCTURAL" || k == "WEATHER"; // the allowed five
} // end of validKind
inline bool canHandle(const string& team, const string& kind) { // which team type is qualified for which incident
    if (kind == "MEDICAL") return team == "AMBULANCE"; // only medics treat casualties
    if (kind == "FIRE" || kind == "GAS_LEAK") return team == "FIRE"; // needs breathing gear and fire equipment
    if (kind == "STRUCTURAL") return team == "FIRE" || team == "SECURITY"; // rescue, or cordoning off
    return team == "SECURITY" || team == "FIRE"; // weather: crowd guidance or clearing damage
} // end of canHandle
inline long priorityKey(const Incident& i) { // our priority rule
    int people = i.affected > 400 ? 400 : i.affected; // cap, so a crowd never outranks one extra severity level
    return 1000L * i.severity + 2L * people - 10L * i.time; // severity first, then people, and older reports gain ground
} // end of priorityKey
