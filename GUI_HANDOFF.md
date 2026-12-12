# GUI handoff

The C++ program holds all data and makes all decisions. The GUI only sends commands and draws the replies.
Search the code for `GUI HOOK` to find every connection point. The main file is `src/api.h`.

## Start it

    make
    ./planner --api [dataset.txt] [locations.csv]

Run it from the project folder so the default files in `data/` are found. Keep the process running:
write one command line to its standard input, then read exactly one JSON line from its standard output.
Changes live in that process until you send `save <file>`.

## Commands

| Command | Meaning |
|---|---|
| `state` | Return everything, change nothing |
| `evacuate 0\|1\|2` | Stand down, incident buildings, whole campus |
| `dispatch` | Send a team to the most urgent incident |
| `complete <incidentId>` / `cancel <incidentId>` | Close an incident |
| `register <place> <KIND> <severity 1-5> <affected>` | KIND: FIRE, GAS_LEAK, MEDICAL, STRUCTURAL, WEATHER |
| `road <place> <place> <STATUS>` | OPEN, CONGESTED, HAZARDOUS, BLOCKED |
| `capacity <shelter> <number>` | Change shelter size |
| `safe <shelter> 0\|1` | Mark unsafe or safe |
| `hold <building> 0\|1` | Cancel or restore its allocation |
| `prefer <building> <shelter\|auto>` | Choose its shelter |
| `allclear <building>` | Let its people return |
| `undo` | Reverse the last change |
| `critical` | Also return roads that would strand people if blocked |
| `save <file>` | Save the current situation |
| `quit` | Exit |

A `<place>` is a code such as `H9` or a numeric id.

## Reply

    {"ok": true, "message": "...", "state": { ... }}

`ok` is false when a request is refused. `message` is text for the operator and may be empty on success.
`critical` adds `"critical": [{from, to, stranded}]`.

| `state` field | Contents | Typical use |
|---|---|---|
| `scope` | 0 none, 1 incident buildings, 2 whole campus | Mode indicator |
| `locations` | id, code, name, type, population, capacity, occupancy, usable, evacuating, hold, preferred, risk, lat, lon | Map markers, shelter gauges |
| `roads` | from, to, seconds, capacity, status, effective, load | Map lines: colour by `effective`, width by `load` |
| `incidents` | id, location, kind, severity, affected, time, priority, state, team | Alert list |
| `teams` | code, type, location, incident | Resource panel |
| `plan` | from, to, people, walkSeconds, totalSeconds, reason, path | Route drawing |
| `unserved` | location, people, reason | Warning banner |

`from`, `to`, `location` and `path` entries are location ids. `lat` and `lon` can be null.

## Rules for the GUI

- Do not recompute routes, allocations or priorities. Ask the program.
- Redraw from the `state` in each reply instead of keeping your own copy of the data.
- The program has no network server. A browser GUI needs a small local bridge that runs it as a child process.
- A background picture of the campus is at `docs/report/giki_campus_map.png`. It is not georeferenced,
  so draw from `lat`/`lon` (a web map library, or a simple projection) rather than lining dots up on the picture.
