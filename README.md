# Campus Emergency Evacuation & Rescue Resource Planner (CS221)

    make run     # terminal menu
    make test    # automatic checks
    make bench   # timing table
    make clean   # delete built files

## Where to look

| File | Job |
|---|---|
| `src/planner.h` | Start here: everything the planner stores and can do |
| `src/model.h` | Records, priority rule, which team handles what |
| `src/planner_evacuation.h` | Hazards, shelter allocation, connectivity |
| `src/planner_updates.h` | Dispatch, updates, incidents, undo |
| `src/planner_reports.h` | Reports |
| `src/planner_io.h` | Loading, saving, lookup by code |
| `src/graph.h` | Adjacency matrix and lists, BFS, DFS, Dijkstra |
| `src/ds.h` | Dynamic array, queue, stack, heap, AVL tree |
| `src/sort.h` | Merge sort, quick sort |
| `src/main.cpp` | Terminal menu |
| `src/ui.h` | Tokyo Night Storm colours and layout |
| `src/api.h` | JSON commands for the GUI (see `GUI_HANDOFF.md`) |
| `tests/test.cpp` | Scenario tests |

Colour needs a terminal with 24-bit colour. Set `NO_COLOR=1` to turn it off.
