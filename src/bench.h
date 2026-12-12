// bench.h - measures running time on generated campuses of growing size, for the complexity analysis.
#pragma once // include only once
#include <chrono> // precise timer
#include "planner.h" // brings in every structure we measure

template <typename Work> // Work is any piece of code we want to time
double timeMs(Work work, int repeats) { // average milliseconds per run
    auto start = std::chrono::steady_clock::now(); // steady_clock never jumps, so it is safe for timing
    for (int i = 0; i < repeats; i++) work(); // repeat to smooth out noise
    std::chrono::duration<double, std::milli> total = std::chrono::steady_clock::now() - start; // elapsed time
    return total.count() / repeats; // average
} // end of timeMs

inline unsigned nextRandom(unsigned& seed) { // tiny repeatable random generator, so results can be reproduced
    seed = seed * 1103515245u + 12345u; // standard linear congruential step
    return (seed >> 16) & 0x7fff; // the upper bits are the most random
} // end of nextRandom

inline void benchmark(ostream& out) { // prints one table row per size
    int sizes[] = {100, 500, 1000, 2000}; // four sizes show the growth trend
    out << "Average milliseconds (V places, E about 2V roads)\n" // title
        << "     V      BFS      DFS Dijkstra     Heap      AVL   Merge    Quick\n"; // column names
    for (int n : sizes) { // each size
        unsigned seed = 42; // same data every run
        Graph g; // test campus
        g.resize(n); // V places
        for (int i = 1; i < n; i++) g.addRoad(i, i - 1, 10 + nextRandom(seed) % 90, 120, OPEN); // a chain keeps it connected
        for (int i = 0; i < n; i++) { // extra shortcuts
            int v = nextRandom(seed) % n; // random other end
            if (v != i) g.addRoad(i, v, 10 + nextRandom(seed) % 90, 120, OPEN); // no road from a place to itself
        } // end of shortcuts
        DynArray<bool> seen; // visited marks
        DynArray<int> order, parent, values; // search output, route links and numbers to sort
        DynArray<double> dist; // distances
        for (int i = 0; i < n; i++) { seen.push(false); values.push(nextRandom(seed)); } // prepare inputs
        auto reset = [&]() { for (int i = 0; i < n; i++) seen[i] = false; order.clear(); }; // fresh state before a search
        auto less = [](int a, int b) { return a < b; }; // ascending order
        double bfs = timeMs([&]() { reset(); g.bfs(0, seen, order); }, 5); // time BFS
        double dfs = timeMs([&]() { reset(); g.dfs(0, seen, order); }, 5); // time DFS
        double dij = timeMs([&]() { g.dijkstra(0, dist, parent); }, 5); // time Dijkstra
        double heap = timeMs([&]() { MaxHeap h; for (int i = 0; i < n; i++) h.insert({(double)values[i], i}); while (!h.empty()) h.extractMax(); }, 20); // n inserts and n extracts
        double avl = timeMs([&]() { AVL t; for (int i = 0; i < n; i++) t.insert(i, i); for (int i = 0; i < n; i++) t.find(i); for (int i = 0; i < n; i++) t.erase(i); }, 20); // n of each operation
        double merge = timeMs([&]() { DynArray<int> c = values; mergeSort(c, less); }, 20); // sort a fresh copy each time
        double quick = timeMs([&]() { DynArray<int> c = values; quickSort(c, less); }, 20); // same input for fairness
        out << std::setw(6) << n << std::fixed << std::setprecision(3) << std::setw(9) << bfs << std::setw(9) << dfs << std::setw(9) << dij // first columns
            << std::setw(9) << heap << std::setw(9) << avl << std::setw(8) << merge << std::setw(9) << quick << "\n"; // remaining columns
    } // end of sizes
} // end of benchmark
