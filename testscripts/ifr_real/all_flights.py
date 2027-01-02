#!/usr/bin/env python3
"""Fly every known flight and compare what ATC says with the accepted reference.

A rule written for one flight changed others unseen: FL220 five minutes late out
of Turin (0.9.2). Here any changed clearance, on any flight, stops the package
until it is read and accepted. (user, 2027-01-02) [C. P. Potter]

  all_flights.py            compare; exit 1 when a flight changed
  all_flights.py --accept   write the reference, AFTER reading the differences
  all_flights.py --out F    write the flights of ATC_REPL to F, compare nothing
"""
import concurrent.futures as cf
import contextlib
import difflib
import glob
import io
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sid_minima_flight as sid  # noqa: E402

REF = os.path.join(HERE, "reference_flights.txt")
REPL = os.path.abspath(os.environ.get("ATC_REPL", sid.REPO + "/build/atc_ifr_repl"))
FIXED = {"ATC_SEED": "1", "XP_ATC_HOLD_PCT": "0", "ATC_REPL": REPL}
# airport: lat, lon, elevation, first radar frequency
FIELDS = {
    "LIMF": (45.2026, 7.6494, 989, "129.275"), "LFLP": (45.929, 6.099, 1521, "121.205"),
    "LFMN": (43.665, 7.215, 12, "120.160"), "LSZH": (47.4581, 8.5481, 1416, "125.955"),
    "LSGG": (46.2381, 6.1089, 1411, "119.530"), "LOWI": (47.2602, 11.344, 1907, "128.975"),
    "LFLL": (45.7256, 5.0811, 821, "120.230"), "LFLB": (45.6381, 5.88, 779, "121.205"),
    "LSZS": (46.5341, 9.8841, 5600, "135.325"), "LIMC": (45.6306, 8.7281, 768, "126.750"),
    "LEBL": (41.2971, 2.0785, 12, "119.100"), "LFML": (43.4393, 5.2214, 74, "119.500"),
    "EDDM": (48.3538, 11.7861, 1487, "127.950"), "LIPZ": (45.5053, 12.3519, 7, "120.400"),
    "LFKC": (42.5244, 8.7931, 209, "120.160")}
# Flown by the user: every departure, at two cruise levels, with climb rate and speed.
ALL_OF = {"LFLP": ((17000, 27000), 2400, 170), "LIMF": ((22000, 27000), 1700, 190)}
PER_FIELD = 7
ARRIVALS = {"published": {"ATC_FMS": "1"},
            "ils": {"ATC_FMS": "1", "XP_ATC_FORCE_ILS": "1"},
            "vectors": {"ATC_FMS": "1", "XP_ATC_FORCE_VECTORING": "1"},
            "hold": {"ATC_FMS": "1", "XP_ATC_HOLD_PCT": "100"},
            "wind": {"ATC_FMS": "1", "XP_ATC_FORCE_VECTORING": "1", "ATC_WIND": "330/50"}}


def departures():
    """(name, arguments of sid.fly) for the SIDs of the CIFP, by runway and exit."""
    for icao, (lat, lon, elev, com) in FIELDS.items():
        rows = []
        for line in open(f"{sid.DATA}/CIFP/{icao}.dat", errors="replace"):
            f = [x.strip() for x in line.split(",")]
            if line.startswith("SID:") and len(f) > 8:
                rows.append((f[3], f[4], f[8]))
        runways = sorted({r[2:].replace("B", "L") for r, _, _ in rows if r.startswith("RW")})
        pairs = sorted({(rw, fix) for r, fix, kind in rows if kind.startswith("EE")
                        for rw in ([r[2:].replace("B", "L")] if r.startswith("RW") else runways)})
        if icao not in ALL_OF:
            pairs = pairs[::max(1, -(-len(pairs) // PER_FIELD))]
        for rw, fix in pairs:
            levels, fpm, kt = ALL_OF.get(icao, ((27000,), 1700, 190))
            for cruise in levels:
                yield (f"DEP {icao} {rw} {fix} FL{cruise // 100}",
                       (icao, lat, lon, elev, rw, fix, cruise, com, fpm, kt, "LFQA", ("REM",)))


def clean(line):
    return re.sub(r"\s+", " ", line.replace("November Romeo Charlie, ", "")).strip()


def fly(job):
    name, args = job
    if name.startswith("DEP"):
        out = io.StringIO()
        try:
            with contextlib.redirect_stdout(out):
                sid.fly(*args)
        except KeyError as e:  # the exit fix is not in earth_fix.dat
            return name, [f"NOT FLOWN: no position for {e}"]
        keep = r"ATC +[\[:]|FAIL|PASS"
        return name, [clean(x) for x in out.getvalue().split("\n") if re.search(keep, x)]
    route, mode = args
    env = dict(sid.ENV, **FIXED, ATC_RAW="") | ARRIVALS[mode]
    r = subprocess.run([sys.executable, HERE + "/fly.py", route], env=env, text=True,
                       cwd=sid.REPO, capture_output=True, errors="replace", timeout=90)
    keep = r"ATC [\[(]|STATE|REPLAY|FAIL|in force"
    lines = [clean(x) for x in r.stdout.split("\n") if re.search(keep, x)]
    return name, lines or [f"NOT FLOWN: exit {r.returncode} {r.stderr[-200:]}"]


def wrong_way(line):
    """A "descend" to a level above the aircraft, or a "climb" to one below."""
    m = re.search(r"\b(descend|climb)\b.*?(?:flight level (\d+)|(\d+) feet)", line)
    at = re.search(r"FL(\d+) |(\d+) ft", line)
    if not m or not at:
        return False
    level = int(m[2]) * 100 if m[2] else int(m[3])
    here = int(at[1]) * 100 if at[1] else int(at[2])
    return level > here + 300 if m[1] == "descend" else level < here - 300


def cycle():
    with open(sid.DATA + "/earth_fix.dat", errors="replace") as f:
        return re.search(r"cycle (\d+)", f.read(300)).group(1)


def parse(text):
    flights = {}
    for part in text.split("\n## ")[1:]:
        name, _, body = part.partition("\n")
        flights[name] = body.strip().split("\n")
    return flights


def main():
    if not os.path.exists(sid.DATA + "/earth_fix.dat"):
        print(f"FLIGHTS: FAIL -- no navigation data in {sid.DATA}, nothing was compared")
        return 1
    os.environ.update(FIXED)
    sid.ENV.update(FIXED)
    jobs = list(departures())
    for route in sorted(glob.glob(HERE + "/route_*.json")):
        jobs += [(f"ARR {os.path.basename(route)[6:-5]} {m}", (route, m)) for m in ARRIVALS]
    with cf.ProcessPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as pool:
        now = dict(pool.map(fly, jobs))
    text = f"# navigation data cycle {cycle()}\n"
    text += "".join(f"\n## {n}\n" + "\n".join(v) + "\n" for n, v in now.items())
    unflown = [n for n, v in now.items() if v[0].startswith("NOT FLOWN")]
    print(f"{len(now) - len(unflown)} flights flown, {len(unflown)} could not be")
    wrong = [f"{n}: {x[:110]}" for n, v in now.items() for x in v if wrong_way(x)]
    if wrong and "--out" not in sys.argv:
        print("FLIGHTS: FAIL -- wrong way:", *wrong, sep="\n  ")
        return 1
    if "--accept" in sys.argv or "--out" in sys.argv:
        path = REF if "--accept" in sys.argv else sys.argv[sys.argv.index("--out") + 1]
        with open(path, "w") as f:
            f.write(text)
        print("written:", path)
        return 0
    with open(REF) as f:
        old_text = f.read()
    old = parse(old_text)
    changed = [n for n in dict.fromkeys([*old, *now]) if old.get(n) != now.get(n)]
    for n in changed:
        print(f"\n## {n}")
        for d in list(difflib.unified_diff(old.get(n, []), now.get(n, []), "was", "now",
                                           lineterm="", n=0))[2:]:
            if not d.startswith("@@"):
                print("  " + d[:150])
    if old_text.split("\n")[0] != text.split("\n")[0]:
        print(f"\nThe navigation data changed: {old_text.split(chr(10))[0]} -> {cycle()}")
    if changed:
        print(f"\nFLIGHTS: FAIL -- {len(changed)} changed. Read each one; then"
              " `make accept-flights` if every change is wanted.")
        return 1
    print("FLIGHTS: PASS -- no clearance changed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
