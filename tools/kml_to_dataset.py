"""Convert the GIKI Google Earth KML into campus_small.txt (CS221 evacuation planner format).

Usage: python3 kml_to_dataset.py giki.kml outdir

Rules (write these into the report as assumptions):
  - Markers are building entrances, junctions, shelters or gates; paths run marker to marker.
  - A path end attaches to the nearest marker within SNAP_M metres, otherwise the script stops.
  - Path length = sum of haversine distances along the drawn line (metres).
  - baseCost = walking time in seconds = length / 1.3 m/s (Helbing et al.: mean desired speed ~1.34 m/s).
  - Road capacity = width (m) x 40 people/min/m (Fruin LOS C design flow). No widths were drawn,
    so every path uses DEFAULT_WIDTH_M.
  - Shelter capacity = usable area x 0.7 / 1.5 m^2 per person. No areas were drawn yet, so the
    areas below are rough satellite estimates to be replaced with drawn polygons.
  - Shelters (safe zones) are open-air spaces only, checked on satellite imagery (Dec 2026):
    no indoor halls (earthquake/fire risk), nothing under heavy tree cover, and the helipad is
    kept clear for air ambulances. See docs/safe_zones.md.
  - Populations are estimates for a weekday-afternoon scenario; change them in POP below.
"""
import sys, os, math, re, csv, xml.etree.ElementTree as ET  # standard tools: arguments, folders, maths, patterns, CSV files, and an XML reader (KML is XML)
from collections import Counter  # Counter tallies how often each item appears

NS = {"k": "http://www.opengis.net/kml/2.2"}  # the XML namespace every KML tag belongs to
SNAP_M = 25.0  # a path end may be at most this many metres from a marker
WALK = 1.3  # assumed walking speed in metres per second
DEFAULT_WIDTH_M = 3.0  # no widths were drawn, so assume 3 m for every path
FLOW = 40  # people per minute per metre of width

# Places treated as shelters (open-air safe zones), with an estimated usable open area in m^2
# measured on satellite imagery (replace with drawn polygons).
SHELTER_AREA = {  # name of each safe zone -> usable open area in square metres
    "Main Ground": 12000,        # cricket/football ground, primary assembly area
    "Tennis Courts": 1800,  # open hard courts
    "Basketball Court": 1800,  # open courts beside the Sports Complex
    "Central Plaza": 2000,       # paved plaza/parking west of GIKI Cafe (academic core)
    "Library Forecourt": 1500,   # forecourt/parking south of Central Library
    "Brabers Yard": 1200,        # open yard south of Brabers Building (north-east)
    "School Ground": 1500,       # playground between GIKI Secondary School and College (east)
}  # end of shelter areas
GATES = {"Campus Main Gate"}  # markers that are campus gates
# Duplicate marker names in the KML: the second occurrence gets a new name.
# (The KML now names them J74 and J75 itself, so this no longer triggers.)
RENAME_SECOND = {"J12": "J74", "J69": "J75"}  # old duplicate name -> replacement name
# Places renamed in the KML (Dec 2026). Used so renamed places keep their old IDs.
PREVIOUS_NAME = {  # old spelling -> current spelling
    "Hostel 09": "Hostel 9", "H2": "Hostel 2", "H3": "Hostel 3", "H4": "Hostel 4", "H5": "Hostel 5",  # renamed hostels
    "H6": "Hostel 6", "H8": "Hostel 8", "H11": "Hostel 11", "H12": "Hostel 12",  # more renamed hostels
    "Basket Ball Court": "Basketball Court", "Sports Ground": "Main Ground", "Tennis Court": "Tennis Courts",  # renamed sports areas
    "GYM": "Gym", "Mosque": "Student Mosque", "Mess Entrancel 3": "Mess Entrance 3",  # renamed gym, mosque and mess entrance
    "FCSE/FEE": "FCSE / FEE", "Library": "Central Library", "HBL": "HBL Branch", "Raju": "Raju Hotel",  # renamed academic and service places
    "Ayan Gardens/HotnSpicy": "Ayan Gardens / Hot n Spicy", "Admin Block": "Administration Block",  # renamed food outlets and admin block
    "GIKI cafe": "GIKI Cafe", "Giki Helipad": "GIKI Helipad",  # renamed cafe and helipad
}  # end of renames

# Population estimates (weekday afternoon). Anything not listed gets DEFAULT_POP.
DEFAULT_POP = 30  # population for any building not listed below
POP = {  # building name -> estimated people on a weekday afternoon
    "hostel": 80,                   # most residents out at class; ~180 at night
    "Girls Hostel 13": 80,  # the girls' hostel matches the hostel figure
    "FBS": 250, "FCSE / FEE": 300, "FME": 250, "FMCE": 250,  # large faculty buildings
    "ACB Entrance 1 / Faculty Cafe": 150, "ACB Entrance 2": 150,  # academic block entrances
    "AHA Auditorium": 200, "Central Library": 120, "GIKI School / College": 300,  # auditorium, library and school
    "Administration Block": 80, "GIKI Medical Center": 30, "Incubation Center": 40,  # admin, medical and incubation
    "LOGIK": 40, "Brabers Building": 60, "Gym": 40, "Student Mosque": 30, "Tuck Mosque": 30,  # smaller academic, sports and prayer buildings
    "Mess Entrance 1": 50, "Mess Entrance 2": 50, "Mess Entrance 3": 50, "Mess Entrance 4": 50,  # the four mess entrances
    "GIKI Cafe": 40, "HBL Branch": 15, "HVAC Plant": 5, "Parents Lodge": 20,  # cafe, bank, plant and lodge
    "Campus General Store": 20, "Raju Hotel": 20, "Ayan Gardens / Hot n Spicy": 25,  # shop and food outlets
    "Sports Complex": 40,           # indoor; evacuated like any building
    "GIKI Helipad": 0,              # kept clear for air ambulance; nobody to evacuate
}  # end of population table


def hav(a, b):  # distance in metres between two (latitude, longitude) points on a sphere
    R = 6371000.0  # radius of the Earth in metres
    la1, lo1, la2, lo2 = map(math.radians, (a[0], a[1], b[0], b[1]))  # trigonometry needs radians, not degrees
    d = math.sin((la2 - la1) / 2) ** 2 + math.cos(la1) * math.cos(la2) * math.sin((lo2 - lo1) / 2) ** 2  # haversine formula: the squared half-chord between the points
    return 2 * R * math.asin(math.sqrt(d))  # turn that into distance along the surface


def clean(name):  # tidy a marker name typed by hand
    return re.sub(r"\s+", " ", name).strip()  # collapse repeated spaces and trim the ends


def kind(name):  # decide what sort of place a marker is from its name
    if name in SHELTER_AREA: return "SHELTER"  # listed safe zones are shelters
    if name in GATES: return "GATE"  # listed gates are gates
    if re.fullmatch(r"J\d+", name): return "JUNCTION"  # J followed by digits is a path junction
    return "BUILDING"  # everything else is a building to evacuate


def is_hostel(name):  # hostels share one population figure
    return bool(re.fullmatch(r"H\d+", name) or name.startswith("Hostel"))  # true for H7-style or 'Hostel ...' names


def code_for(name):  # make the short code the user types in the planner
    if re.fullmatch(r"[HJ]\d+", name): return name  # H and J names are already short
    m = re.fullmatch(r"Hostel 0?(\d+)", name)  # recognise 'Hostel 09' or 'Hostel 9'
    if m: return "H" + m.group(1)  # shorten it to H9
    fixed = {"Girls Hostel 13": "GH13", "Campus Main Gate": "GATE1", "Main Ground": "S_GRND",  # hand-picked codes for hostels, gates and safe zones
             "Sports Complex": "SPCMPLX", "Basketball Court": "S_BBALL", "Tennis Courts": "S_TENNIS",  # sports places
             "Central Plaza": "S_PLAZA", "Library Forecourt": "S_LIBFC", "Brabers Yard": "S_BYARD",  # new safe zones
             "School Ground": "S_SCHGND",  # school safe zone
             "GIKI Helipad": "HELI", "Mess Entrance 3": "MESS3", "Mess Entrance 1": "MESS1",  # helipad and mess entrances
             "Mess Entrance 2": "MESS2", "Mess Entrance 4": "MESS4", "ACB Entrance 1 / Faculty Cafe": "ACB1",  # more entrances
             "ACB Entrance 2": "ACB2", "GIKI School / College": "SCHOOL", "GIKI Medical Center": "MED",  # school and medical centre
             "AHA Auditorium": "AHA", "Ayan Gardens / Hot n Spicy": "AYAN", "Campus General Store": "STORE",  # auditorium, food and store
             "Incubation Center": "INCUB", "Parents Lodge": "PLODGE", "Administration Block": "ADMIN",  # incubation, lodge and admin
             "HVAC Plant": "HVAC", "Tuck Mosque": "TMOSQ", "Student Mosque": "MOSQ", "GIKI Cafe": "CAFE",  # plant, mosques and cafe
             "FCSE / FEE": "FCSE_FEE", "Central Library": "LIB", "Brabers Building": "BRABERS",  # faculty, library and Brabers
             "HBL Branch": "HBL", "Raju Hotel": "RAJU", "Gym": "GYM"}  # bank, hotel and gym
    return fixed.get(name, re.sub(r"[^A-Za-z0-9]", "", name).upper()[:8])  # otherwise use the first eight letters and digits of the name


def main(kml, out):  # read the KML, build the campus, write the three data files
    root = ET.parse(kml).getroot()  # parse the XML tree
    pts, lines, seen = [], [], Counter()  # point markers, drawn paths, and a count of each name
    for pm in root.iter("{http://www.opengis.net/kml/2.2}Placemark"):  # every placemark is either a marker or a path
        name = clean(pm.find("k:name", NS).text or "")  # its cleaned name
        p = pm.find(".//k:Point/k:coordinates", NS)  # coordinates if it is a single point
        l = pm.find(".//k:LineString/k:coordinates", NS)  # coordinates if it is a line
        if p is not None:  # it is a marker
            seen[name] += 1  # count this name
            if seen[name] == 2 and name in RENAME_SECOND:  # a second marker with a known duplicate name...
                name = RENAME_SECOND[name]  # ...gets the replacement name
            lo, la = map(float, p.text.strip().split(",")[:2])  # KML stores longitude first
            pts.append({"name": name, "lat": la, "lon": lo})  # remember the marker
        elif l is not None:  # it is a drawn path
            c = [(float(x.split(",")[1]), float(x.split(",")[0])) for x in l.text.split()]  # list of (latitude, longitude) points along it
            lines.append((name, c))  # remember the path

    def snap(c, label):  # find the marker at one end of a path
        i = min(range(len(pts)), key=lambda k: hav(c, (pts[k]["lat"], pts[k]["lon"])))  # index of the closest marker
        d = hav(c, (pts[i]["lat"], pts[i]["lon"]))  # how far away it is
        if d > SNAP_M:  # too far means the path was drawn badly
            sys.exit(f"Path '{label}' ends {d:.0f} m from the nearest marker ({pts[i]['name']}). Fix it in Google Earth.")  # stop and say what to fix
        return i  # the marker this end belongs to

    edges, mislabel = [], []  # roads built so far, and paths whose label disagrees with their ends
    for label, c in lines:  # turn every path into a road
        a, b = snap(c[0], label), snap(c[-1], label)  # markers at both ends
        if a == b: sys.exit(f"Path '{label}' starts and ends at the same marker.")  # a road must join two different places
        L = sum(hav(c[k], c[k + 1]) for k in range(len(c) - 1))  # length = sum of the straight pieces
        ends = {pts[a]["name"], pts[b]["name"]}  # names the path really connects
        written = {clean(x) for x in label.split("|")}  # names written in the path label 'A | B'
        if len(written) != 2 or not all(any(w.lower().replace(" ", "") in e.lower().replace(" ", "") or  # check that each written name resembles one of the real ends
                                             e.lower().replace(" ", "") in w.lower().replace(" ", "") or  # matching ignores spaces and capitals, in either direction
                                             (w.startswith("H") and w[1:].isdigit() and e.endswith(w[1:].zfill(2)) or e.endswith(" " + w[1:]))  # also accept H-number shorthand (and a matching name ending)
                                             for e in ends) for w in written):  # apply the test to every end and every written name
            mislabel.append((label, pts[a]["name"], pts[b]["name"]))  # note the mismatch for the person to fix
        edges.append({"a": a, "b": b, "len": L, "label": label, "pts": c})  # store the road

    deg = Counter()  # how many roads touch each marker
    for e in edges: deg[e["a"]] += 1; deg[e["b"]] += 1  # count both ends
    isolated = [p["name"] for i, p in enumerate(pts) if deg[i] == 0]  # markers with no road are useless to routing
    keep = [i for i in range(len(pts)) if deg[i] > 0]  # keep only connected markers
    # Keep IDs stable across re-runs: places already in the previous locations CSV keep their
    # old ID, new places are added after them. (Tests and notes refer to IDs.)
    prev_csv = os.path.join(out, "campus_small_locations.csv")  # the file written by the previous run
    if os.path.exists(prev_csv):  # only if there was one
        with open(prev_csv, newline="") as f:  # open it
            old_id = {PREVIOUS_NAME.get(r["name"], r["name"]): int(r["id"]) for r in csv.DictReader(f)}  # previous name -> previous ID
        known = sorted([i for i in keep if pts[i]["name"] in old_id], key=lambda i: old_id[pts[i]["name"]])  # known places, in their old order
        keep = known + [i for i in keep if pts[i]["name"] not in old_id]  # then the new places
        gone = sorted(set(old_id) - {pts[i]["name"] for i in keep})  # places that have disappeared
        if gone:  # if any did...
            print("WARNING: these places were in the old dataset but are gone now:", gone)  # ...warn, because tests may refer to them
    newid = {old: k for k, old in enumerate(keep)}  # old marker index -> final ID (0, 1, 2, ...)
    nodes = [pts[i] for i in keep]  # markers in ID order
    for k, p in enumerate(nodes):  # fill in each place's details
        p["id"] = k  # its ID
        p["type"] = kind(p["name"])  # building, shelter, junction or gate
        p["code"] = code_for(p["name"])  # short code
        if p["type"] == "BUILDING":  # only buildings hold people
            p["pop"] = POP["hostel"] if is_hostel(p["name"]) else POP.get(p["name"], DEFAULT_POP)  # hostels share a figure; others come from the table
            if p["name"] in POP: p["pop"] = POP[p["name"]]  # an exact name in the table overrides (e.g. Girls Hostel 13)
        else:  # everything else...
            p["pop"] = 0  # ...has nobody to evacuate
    dupcodes = [c for c, n in Counter(p["code"] for p in nodes).items() if n > 1]  # codes must be unique so users can type them
    assert not dupcodes, dupcodes  # stop if two places share one
    for e in edges: e["a"], e["b"] = newid[e["a"]], newid[e["b"]]  # point each road at the final IDs

    shelters = [p for p in nodes if p["type"] == "SHELTER"]  # the safe zones
    for s in shelters:  # each one
        s["cap"] = int(SHELTER_AREA[s["name"]] * 0.7 / 1.5)  # capacity = 70% of the area at 1.5 m2 per person

    # Sample teams and incidents (adjust freely).
    by = {p["name"]: p["id"] for p in nodes}  # name -> ID, so the rows below can use names
    teams = [(0, "AMB1", "AMBULANCE", by["GIKI Medical Center"]), (1, "AMB2", "AMBULANCE", by["GIKI Medical Center"]),  # sample teams: (id, code, type, start)
             (2, "FIRE1", "FIRE", by["HVAC Plant"]), (3, "FIRE2", "FIRE", by["Administration Block"]),  # fire teams
             (4, "SEC1", "SECURITY", by["Campus Main Gate"]), (5, "SEC2", "SECURITY", by["Hostel 10"])]  # security teams; end of list
    incidents = [  # sample incidents: (id, place, kind, severity, affected, minute)
        (0, by["FCSE / FEE"], "FIRE", 5, 300, 0), (1, by["Mess Entrance 1"], "GAS_LEAK", 4, 200, 2),  # fire and gas leak
        (2, by["Hostel 9"], "MEDICAL", 2, 1, 3), (3, by["FMCE"], "GAS_LEAK", 5, 250, 5),  # medical and gas leak
        (4, by["Central Library"], "STRUCTURAL", 3, 120, 6), (5, by["Hostel 11"], "FIRE", 4, 80, 8),  # structural and fire
        (6, by["AHA Auditorium"], "MEDICAL", 3, 5, 9), (7, by["Girls Hostel 13"], "WEATHER", 2, 80, 10),  # medical and weather
        (8, by["GIKI School / College"], "STRUCTURAL", 4, 300, 11), (9, by["Hostel 4"], "MEDICAL", 3, 2, 12),  # structural and medical
        (10, by["FBS"], "FIRE", 4, 250, 12), (11, by["Parents Lodge"], "WEATHER", 1, 20, 15)]  # fire and weather; end of list

    os.makedirs(out, exist_ok=True)  # create the output folder if needed
    tot_pop = sum(p["pop"] for p in nodes)  # total population
    with open(os.path.join(out, "campus_small.txt"), "w") as f:  # write the dataset the C++ program loads
        f.write("# GIKI campus evacuation dataset, traced in Google Earth (Nov 2026) and converted by kml_to_dataset.py\n")  # header comment
        f.write(f"# {len(nodes)} locations, {len(edges)} roads, {len(shelters)} shelters, {len(teams)} teams, {len(incidents)} incidents\n")  # row counts
        f.write("# baseCost = walking seconds at 1.3 m/s; road capacity = 3 m x 40 people/min/m (assumed width)\n")  # state the road assumptions
        f.write("# shelter capacity = estimated usable area x 0.7 / 1.5 m2 per person; populations = weekday-afternoon estimates\n")  # state the capacity assumptions
        f.write("# shelters = open-air safe zones checked on satellite imagery (Dec 2026), see docs/safe_zones.md\n")  # state the safe-zone rule
        f.write("# TEAMS and INCIDENTS rows are sample data\n\n")  # mark the sample rows
        f.write(f"LOCATIONS {len(nodes)}\n# id code name type population\n")  # locations section header
        for p in nodes:  # one row per place
            f.write(f"{p['id']} {p['code']} {p['name'].replace(' / ', '/').replace(' ', '_')} {p['type']} {p['pop']}\n")  # underscores keep a name as a single word
        f.write(f"\nROADS {len(edges)}\n# from to baseCost(s) capacity(people/min) status  (lengths in campus_small_roads.csv)\n")  # roads section header
        for e in edges:  # one row per road
            f.write(f"{e['a']} {e['b']} {max(1, round(e['len'] / WALK))} {int(DEFAULT_WIDTH_M * FLOW)} OPEN\n")  # IDs, walking seconds (at least 1), capacity, status
        f.write(f"\nSHELTERS {len(shelters)}\n# locationId capacity\n")  # shelters section header
        for s in shelters: f.write(f"{s['id']} {s['cap']}\n")  # ID and capacity
        f.write(f"\nTEAMS {len(teams)}\n# id code type locationId\n")  # teams section header
        for t in teams: f.write(" ".join(map(str, t)) + "\n")  # one row per team
        f.write(f"\nINCIDENTS {len(incidents)}\n# id locationId kind severity affected timeReceived\n")  # incidents section header
        for i in incidents: f.write(" ".join(map(str, i)) + "\n")  # one row per incident

    with open(os.path.join(out, "campus_small_roads.csv"), "w", newline="") as f:  # a spreadsheet-friendly copy of the roads
        w = csv.writer(f); w.writerow(["from_id", "to_id", "from_code", "to_code", "length_m", "cost_s", "capacity", "status", "drawn_as"])  # column names
        for e in edges:  # each road
            w.writerow([e["a"], e["b"], nodes[e["a"]]["code"], nodes[e["b"]]["code"], round(e["len"], 1),  # IDs, codes and length
                        max(1, round(e["len"] / WALK)), int(DEFAULT_WIDTH_M * FLOW), "OPEN", e["label"]])  # cost, capacity, status and the original label

    with open(os.path.join(out, "campus_small_locations.csv"), "w", newline="") as f:  # a spreadsheet-friendly copy of the places
        w = csv.writer(f); w.writerow(["id", "code", "name", "type", "population", "lat", "lon"])  # column names
        for p in nodes: w.writerow([p["id"], p["code"], p["name"], p["type"], p["pop"], f"{p['lat']:.7f}", f"{p['lon']:.7f}"])  # one row per place with coordinates

    return nodes, edges, shelters, isolated, mislabel, tot_pop  # hand back the results for the summary


if __name__ == "__main__":  # run only when started as a script, not when imported
    nodes, edges, shelters, isolated, mislabel, tot = main(sys.argv[1], sys.argv[2])  # arguments: the KML file and the output folder
    print(len(nodes), "locations", len(edges), "roads", len(shelters), "shelters; total pop", tot,  # print totals
          "shelter cap", sum(s["cap"] for s in shelters))  # total shelter space
    print("isolated (dropped):", isolated)  # markers that had no path
    print("labels not matching geometry:")  # heading for label problems
    for m in mislabel: print("  ", m)  # list them
