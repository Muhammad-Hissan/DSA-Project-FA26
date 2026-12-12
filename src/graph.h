// graph.h - the campus as a weighted undirected graph.
// The adjacency MATRIX holds each road's data (instant lookup of any pair). A neighbour LIST per place sits beside it,
// so that searches visit only real roads instead of scanning a whole row of mostly empty cells.
#pragma once // include only once
#include "ds.h" // Queue for BFS, Stack for route rebuilding, heap for Dijkstra

enum Status : unsigned char { OPEN, CONGESTED, HAZARDOUS, BLOCKED }; // the four road conditions named in the brief
inline const char* statusName(Status s) { // text form of a status, for printing
    const char* names[] = {"OPEN", "CONGESTED", "HAZARDOUS", "BLOCKED"}; // same order as the enum
    return names[s]; // the enum value is the index
} // end of statusName
inline double statusFactor(Status s) { // how much worse a road becomes; these are our documented assumptions
    if (s == CONGESTED) return 2.0; // crowds roughly halve walking speed, so travel time doubles
    if (s == HAZARDOUS) return 5.0; // used only when the safe detour is more than five times longer
    return 1.0; // open road: normal walking time (blocked roads are skipped entirely)
} // end of statusFactor

struct Road { // one cell of the matrix; small fields are grouped so a cell stays at 16 bytes
    bool exists = false; // is there a road between these two places at all?
    bool hazard = false; // set automatically while an emergency is next to this road
    Status status = OPEN; // condition reported by the operator
    int cost = 0; // walking time in seconds when open
    int capacity = 0; // people per minute it can carry
    int load = 0; // people already routed over this road by the current plan
}; // end of Road

const int CROWD_WINDOW_MIN = 5; // assumption: an evacuating crowd passes along a road within about five minutes
inline double crowdFactor(int load, int capacity) { // how much a crowd slows a road (Bureau of Public Roads formula)
    double ratio = (double)load / ((double)capacity * CROWD_WINDOW_MIN); // demand compared with what fits through in the window
    return 1.0 + 0.15 * ratio * ratio * ratio * ratio; // almost no effect below capacity, grows steeply above it
} // end of crowdFactor

const double UNREACHABLE = 1e18; // a distance larger than any real route, meaning "no route"

class Graph { // V places; matrix cell [u][v] describes the road between u and v
    int n = 0; // number of places (vertices)
    Road* m = nullptr; // V*V cells stored as one long row-by-row array
    DynArray<int>* next = nullptr; // for each place, the places it has a road to, in ascending order
public: // usable from outside
    Graph() {} // empty until resize is called
    Graph(const Graph&) = delete; // the matrix is large and never needs copying
    ~Graph() { delete[] m; delete[] next; } // free the matrix and the lists
    void resize(int vertices) { // create an empty campus with the given number of places: O(V^2)
        delete[] m; // drop any previous campus
        n = vertices; // remember V
        m = new Road[(long)n * n]; // every pair of places gets a cell
        delete[] next; // drop any previous lists
        next = new DynArray<int>[n]; // one empty list per place
    } // end of resize
    int size() const { return n; } // number of places
    Road& at(int u, int v) { return m[(long)u * n + v]; } // row u, column v: O(1) lookup, the matrix's strength
    const Road& at(int u, int v) const { return m[(long)u * n + v]; } // read-only version
    const DynArray<int>& neighbours(int u) const { return next[u]; } // the places one road away from u
    void addRoad(int u, int v, int cost, int capacity, Status s) { // roads are two-way
        if (!at(u, v).exists) { link(u, v); link(v, u); } // list each end under the other, once
        at(u, v) = Road{true, false, s, cost, capacity, 0}; // direction u to v
        at(v, u) = at(u, v); // and the same road from v to u
    } // end of addRoad
    void setStatus(int u, int v, Status s) { at(u, v).status = s; at(v, u).status = s; } // keep both halves consistent
    Status effective(int u, int v) const { // the worse of what the operator reported and what incidents imply
        const Road& r = at(u, v); // the road
        return r.hazard && r.status < HAZARDOUS ? HAZARDOUS : r.status; // the enum is ordered from best to worst
    } // end of effective
    double weight(int u, int v) const { // the number Dijkstra minimises: time, plus penalties for danger and crowds
        const Road& r = at(u, v); // the road
        return r.cost * statusFactor(effective(u, v)) * crowdFactor(r.load, r.capacity); // base time scaled by both
    } // end of weight
    double walkSeconds(int u, int v) const { // real walking time: a hazard is dangerous but does not slow anyone
        return at(u, v).status == CONGESTED ? at(u, v).cost * statusFactor(CONGESTED) : at(u, v).cost; // only congestion slows
    } // end of walkSeconds
    void setHazard(int u, int v, bool h) { at(u, v).hazard = h; at(v, u).hazard = h; } // keep both halves consistent
    void addLoad(int u, int v, int people) { at(u, v).load += people; at(v, u).load += people; } // both halves again
    bool usable(int u, int v) const { return at(u, v).exists && at(u, v).status != BLOCKED; } // can people walk it?

    void clearOverlays() { // forget hazards and crowds before the plan is rebuilt: O(V + E)
        for (int u = 0; u < n; u++) // every place
            for (int v : next[u]) { at(u, v).hazard = false; at(u, v).load = 0; } // every road leaving it
    } // end of clearOverlays

    void bfs(int start, DynArray<bool>& seen, DynArray<int>& order) const { // level-by-level search: O(V + E)
        Queue<int> q; // places discovered but not yet expanded
        if (seen[start]) return; // already covered by an earlier search
        seen[start] = true; // mark on discovery so nothing is queued twice
        q.push(start); // begin here
        while (!q.empty()) { // until no discovered place is left
            int u = q.pop(); // oldest discovery first
            order.push(u); // record the visiting order for display
            for (int v : next[u]) // only real neighbours
                if (usable(u, v) && !seen[v]) { seen[v] = true; q.push(v); } // new neighbour joins the queue
        } // end of search
    } // end of bfs
    void dfs(int u, DynArray<bool>& seen, DynArray<int>& order) const { // go as deep as possible first: O(V + E)
        seen[u] = true; // never visit twice
        order.push(u); // record visiting order
        for (int v : next[u]) // only real neighbours
            if (usable(u, v) && !seen[v]) dfs(v, seen, order); // recursion keeps track of the way back for us
    } // end of dfs
    void dijkstra(int src, DynArray<double>& dist, DynArray<int>& parent) const { // cheapest route to every place: O((V + E) log V)
        DynArray<bool> done; // places whose best distance is final
        dist.clear(); // remove old results
        parent.clear(); // remove old results
        for (int i = 0; i < n; i++) { dist.push(UNREACHABLE); parent.push(-1); done.push(false); } // nothing known yet
        dist[src] = 0; // we are already at the start
        MaxHeap open; // candidates; storing the NEGATED distance makes our max-heap give the closest first
        open.insert({0, src}); // begin at the start
        while (!open.empty()) { // while some candidate remains
            int u = open.extractMax().id; // closest candidate (ties go to the lower id)
            if (done[u]) continue; // an older, longer entry for a place already finished
            done[u] = true; // costs are never negative, so this distance cannot improve
            for (int v : next[u]) { // try to improve each neighbour through u
                if (!usable(u, v) || done[v]) continue; // blocked road, or already final
                double through = dist[u] + weight(u, v); // cost of going via u
                if (through < dist[v]) { dist[v] = through; parent[v] = u; open.insert({-through, v}); } // shorter: remember and queue
            } // end of neighbour loop
        } // end of search
    } // end of dijkstra
    static void route(const DynArray<int>& parent, int target, DynArray<int>& out) { // turn parent links into a route
        Stack<int> back; // parents give the route backwards, and a stack reverses it
        for (int v = target; v != -1; v = parent[v]) back.push(v); // walk from destination to start
        out.clear(); // remove any old route
        while (!back.empty()) out.push(back.pop()); // popping yields start-to-destination order
    } // end of route
private: // helper for building the lists
    void link(int u, int v) { // insert v into u's list, keeping it sorted so that results are predictable
        next[u].push(v); // put it at the end
        for (int i = next[u].size() - 1; i > 0 && next[u][i - 1] > next[u][i]; i--) { // slide it left past bigger ids
            int t = next[u][i]; next[u][i] = next[u][i - 1]; next[u][i - 1] = t; // one swap
        } // end of sliding
    } // end of link
}; // end of Graph
