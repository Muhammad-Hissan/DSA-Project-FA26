# Safe zones and map clean-up (Dec 2026)

## How the safe zones were chosen

Each candidate was checked on Google satellite imagery. A safe zone had to be:

- **open-air**, with no roof overhead, so nothing can fall on people in an earthquake (Topi is in an active seismic area) and smoke cannot trap them in a fire;
- **away from building walls and not under heavy tree cover**, so falling debris and branches are less of a risk;
- **not needed by emergency services**: the helipad and the main gate stay clear;
- **spread across campus**, so every building has one within a short walk on the traced paths.

Capacity = estimated usable open area × 0.7 / 1.5 m² per person (same rule as before). The areas are measured from imagery; replace them with drawn polygons when you can.

| ID | Safe zone | Where | Usable area (m²) | Capacity | Mainly serves |
|---:|---|---|---:|---:|---|
| 12 | Main Ground | Cricket/football ground (was "Sports Ground") | 12,000 | 5,600 | Reserve: takes the overflow when the nearer zones are full |
| 13 | Tennis Courts | Open hard courts east of the Main Ground | 1,800 | 840 | Administration Block; overflow from the academic core |
| 6 | Basketball Court | Open courts beside the Sports Complex | 1,800 | 840 | Hostels 1, 2, 9, 10, Gym, Sports Complex, Student Mosque |
| 110 | Central Plaza | Paved plaza and parking west of GIKI Cafe | 2,000 | 933 | FBS, FCSE / FEE, FME, AHA Auditorium, ACB Entrance 1, GIKI Cafe; also the Central Mess and Hostels 3–6, 8, 11, 12 |
| 111 | Library Forecourt | Forecourt and parking south of the Central Library | 1,500 | 700 | Central Library, ACB Entrance 2, FMCE; overflow from Central Plaza |
| 112 | Brabers Yard | Open yard south of Brabers Building | 1,200 | 560 | Brabers, Incubation Center, Girls Hostel 13, Medical Center, Raju Hotel, Ayan Gardens |
| 113 | School Ground | Playground between GIKI Secondary School and the College | 1,500 | 700 | GIKI School / College, Tuck Mosque, HBL Branch, Parents Lodge |

**No longer safe zones:**

- **Sports Complex (5):** an indoor building (sports halls and squash courts), so it is now a building to evacuate, with 40 people.
- **GIKI Helipad (108):** it should stay clear for an air ambulance, and it is uphill and about 4 minutes past the last junction. It is kept as a location with 0 people.

### Effect on walking times (1.3 m/s on the traced paths)

| | Old (5 zones) | New (7 zones) |
|---|---:|---:|
| Average walk to the nearest zone (population-weighted) | 293 s | 126 s |
| Buildings more than 5 min from a zone | 19 | 1 |
| With capacity limits: average / worst walk | 360 s / 709 s | 142 s / 360 s |
| Total capacity / population | 8,025 / 3,625 | 10,173 / 3,665 |

Central Plaza is the nearest zone for about 1,950 people (the academic core, the Central Mess and Hostels 3–6, 8, 11 and 12), against a capacity of 933. The overflow goes to the Library Forecourt, Tennis Courts and Main Ground. The western hostels (3–6) are about 5 minutes from any zone because there is no open ground inside the hostel cluster.

## New paths (check on the ground)

- **Main Ground: J8 → Main Ground (67 m).** The ground's north edge is open to Hostel Rd at J8. Check that there is a gap in the boundary there.
- **School Ground: GIKI School / College → School Ground (88 m).** Runs along the south side of the school building.
- **Brabers Yard: Brabers Yard → J56 (16 m).**
- **Split paths:** Library → J23 now passes through the Library Forecourt, and J20 → GIKI Cafe passes through Central Plaza.

## Renamed places

Location IDs are unchanged. `tools/kml_to_dataset.py` maps the old names (`PREVIOUS_NAME`), so renamed places keep their IDs.

Hostel 09 → Hostel 9; H2–H12 → Hostel 2 … Hostel 12; Basket Ball Court → Basketball Court; Sports Ground → Main Ground; Tennis Court → Tennis Courts; GYM → Gym; Mosque → Student Mosque; Mess Entrancel 3 → Mess Entrance 3; FCSE/FEE → FCSE / FEE; Library → Central Library; HBL → HBL Branch; Raju → Raju Hotel; Ayan Gardens/HotnSpicy → Ayan Gardens / Hot n Spicy; Admin Block → Administration Block; GIKI cafe → GIKI Cafe; Giki Helipad → GIKI Helipad. The duplicate markers are now J74 (second J12) and J75 (second J69). Stray spaces were also removed (for example "Campus Main  Gate").

New codes: Sports Complex `S_CMPLX` → `SPCMPLX`; GIKI Helipad `S_HELI` → `HELI`; the new zones are `S_PLAZA`, `S_LIBFC`, `S_BYARD` and `S_SCHGND`.

## Path labels fixed

Every path is now named "A | B" after the two markers it actually connects. These were wrong before:

| Old label | Correct label |
|---|---|
| J4 \| J23 | J8 \| J24 |
| J26 \| J27 | J26 \| J64 |
| J27 \| Campus Main Gate | J26 \| Campus Main Gate |
| J28 | J26 \| J27 |
| J28 \| J29 | J27 \| J29 |
| J58 | J59 \| J60 |
| Mess Entrance 2 \| J2 | Mess Entrance 2 \| J10 |

The roads CSV typo "Brabers Building | J35" is gone; the path is "Brabers Building | J55".
