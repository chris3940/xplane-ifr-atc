#!/usr/bin/env python3
"""Fly whole SIDs, obeying ATC, and check the altitude at every fix.

LIMF KUKE1Z wants 6000 ft at SIRLO, FL100 at RUFHO, FL190 at MATOG and FL200 at
KUKEV. Only the first minimum was known: FL110, then FL140, could take the
aircraft over MATOG 5000 ft too low. (user, 2027-01-01) [C. P. Potter]
"""
import math
import os
import re
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
DATA = os.path.expanduser(os.environ.get("XP_NAVDATA", "~/X-Plane 12/Custom Data"))
ENV = dict(os.environ,
           XP_AIRSPACE_OVERLAY=REPO + "/Resources/airspace+.txt",
           XP_AIRPORT_OVERRIDES=REPO + "/Resources/airport+.json")
DT = 5.0

# airport, lat, lon, elevation, runway, first filed fix, cruise, first
# frequency, feet per minute, knots, destination, route after the SID
TURIN = ("LFLP", ("BANKO", "GOLEB", "VALBU", "SUVEL", "BIVLO", "SALEV"))
SAMEDAN = ("LSZS", ("SOSAL", "DITON", "RIPUS", "GERSA", "PELAD"))
REIMS = ("LFQA", ("REM",))  # no STAR there: nothing but the departure is heard
MENDE = ("LFQA", ("MEN", "REM"))
# Annecy westbound (departure_holds of airport+.json): FL110 for 30 NM, under Geneva.
HELD = {"ROMAM": (11000, 30), "BULOL": (11000, 30)}
FLIGHTS = [
    ("LIMF", 45.2026, 7.6494, 989, "36", "KUKEV", 22000, "129.275", 1700, 190, *TURIN),
    ("LIMF", 45.2026, 7.6494, 989, "18", "KUKEV", 22000, "129.275", 1700, 190, *TURIN),
    ("LFLP", 45.9290, 6.0990, 1521, "22", "VENAT", 17000, "121.205", 2400, 170, *SAMEDAN),
    ("LFLP", 45.9290, 6.0990, 1521, "22", "ODIKI", 27000, "121.205", 2400, 170, *REIMS),
    ("LFLP", 45.9290, 6.0990, 1521, "22", "ROMAM", 27000, "121.205", 2400, 170, *REIMS),
    ("LFLP", 45.9290, 6.0990, 1521, "22", "BULOL", 27000, "121.205", 2400, 170, *REIMS),
    ("LFLB", 45.6381, 5.8800, 779, "18", "ODIKI", 27000, "121.205", 1700, 190, *REIMS),
    ("LFLL", 45.7256, 5.0811, 821, "17R", "MOKIP", 27000, "120.230", 1700, 190, *REIMS),
    ("LFML", 43.4393, 5.2214, 74, "13L", "ETREK", 27000, "119.500", 1700, 190, *REIMS),
    ("LFLL", 45.7256, 5.0811, 821, "35L", "MABES", 17000, "120.230", 1100, 160, *REIMS),
    ("LFMN", 43.6650, 7.2150, 12, "04R", "EPOLO", 27000, "120.160", 1700, 190, *MENDE),
    ("LSZS", 46.5341, 9.8841, 5600, "03", "RONAG", 27000, "135.325", 1700, 190, *REIMS),
]


def nm(a, b):
    dy = (b[0] - a[0]) * 60
    dx = (b[1] - a[1]) * 60 * math.cos(math.radians(a[0]))
    return math.hypot(dx, dy), math.degrees(math.atan2(dx, dy)) % 360


class Repl:
    def __init__(self):
        self.n = 0
        self.p = subprocess.Popen([os.environ.get("ATC_REPL", REPO + "/build/atc_ifr_repl")], env=ENV, text=True,
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, bufsize=1, errors="replace")

    def __call__(self, *cmds):
        """Send the commands, return everything printed until they are done."""
        self.n += 1
        mark = f"sync{self.n}"
        self.p.stdin.write("\n".join(cmds) + f"\nset {mark} 1\n")
        self.p.stdin.flush()
        out = []
        for line in self.p.stdout:
            if mark in line:
                break
            out.append(line.rstrip())
        return out


def constraints(icao, sid, runway):
    """(ident, minimum in ft, True when a flight level) along the SID."""
    name, _, trans = sid.partition(".")
    legs = {0: [], 1: [], 2: []}
    for line in open(f"{DATA}/CIFP/{icao}.dat", errors="replace"):
        f = [x.strip() for x in line.split(",")]
        if not line.startswith("SID:") or f[2] != name or not f[4]:
            continue
        seg = 0 if f[3].startswith("RW") else 1 if f[3] in ("", "ALL") else 2
        if (seg == 0 and f[3] not in ("RW" + runway, "RW" + runway[:2] + "B")) or \
           (seg == 2 and f[3] != trans):
            continue
        alt, low = f[23], 0
        if alt and f[22] in ("+", ""):
            low = int(alt[2:]) * 100 if alt.startswith("FL") else int(alt)
        legs[seg].append((f[4], low, alt.startswith("FL")))
    out = []
    for leg in legs[0] + legs[1] + legs[2]:
        if leg[0] not in [o[0] for o in out]:
            out.append(leg)
    return out


def positions(idents, near, within=150):
    best = {}
    for path, name, lat in (("earth_fix.dat", 2, 0), ("earth_nav.dat", 7, 1)):
        for line in open(f"{DATA}/{path}", errors="replace"):
            f = line.split()
            if len(f) <= name or f[name] not in idents:
                continue
            try:
                pos = (float(f[lat]), float(f[lat + 1]))
            except ValueError:
                continue
            d = nm(near, pos)[0]
            if d < within and (f[name] not in best or d < best[f[name]][0]):
                best[f[name]] = (d, pos)
    return {k: v[1] for k, v in best.items()}


def level_in(text):
    m = re.search(r"climb (?:to )?(?:flight level (\d+)|FL(\d+)|(\d+) feet)", text)
    if not m:
        return 0
    return int(m[3]) if m[3] else int(m[1] or m[2]) * 100


def fly(icao, lat, lon, elev, runway, first_fix, cruise, com, fpm, kt, dest, route):
    ask = Repl()
    out = ask(f"set cifp_dir {DATA}/CIFP", f"airport_pos {icao} {lat} {lon}",
              f"set airport {icao}", f"set ifr_departure {icao}",
              f"set ifr_departure_lat {lat}", f"set ifr_departure_lon {lon}",
              f"set airport_lat {lat}", f"set airport_lon {lon}",
              f"set runway {runway}", f"set dest {dest}", f"set cruise {cruise}",
              "set qnh 1013", f"set fpl_first_fix {first_fix}",
              f"set takeoff_wind_runway {runway}")
    sid = next((m[1] for m in (re.search(r"SID (\S+), floor", l) for l in out) if m), "")
    legs = constraints(icao, sid, runway)
    pos = positions({l[0] for l in legs}, (lat, lon))
    legs = [l for l in legs if l[0] in pos]
    print(f"== {icao} {runway}, {sid}, cruise FL{cruise // 100}")
    if len(legs) < 2:
        print("  FAIL  SID not read")
        return False

    # As SimBrief files it: the route starts at the exit fix of the SID.
    nav = ["set navlog_clear 1",
           f"set navlog_fix {first_fix} {pos[first_fix][0]} {pos[first_fix][1]} "
           f"{cruise} CLB 0"]
    for ident in route:
        la, lo = positions({ident}, pos[legs[-1][0]], 900)[ident]
        nav.append(f"set navlog_fix {ident} {la} {lo} {cruise} CRZ 0")
    ask(*nav, "set on_ground 0", "set state IFR_RADAR_CONTACT", f"set com {com}",
        "set freq_type APPROACH")

    # Radar answers about 4000 ft above the field; the Tower has the aircraft before.
    here, alt, cleared, ok, spoken = (lat, lon), elev + 500.0, elev + 5000, True, []
    early = []
    for ident, low, _ in legs:
        for _ in range(400):
            d, hdg = nm(here, pos[ident])
            step = kt * DT / 3600
            if d <= step:
                here = pos[ident]
            else:
                here = (here[0] + step * math.cos(math.radians(hdg)) / 60,
                        here[1] + step * math.sin(math.radians(hdg)) / 60 /
                        math.cos(math.radians(here[0])))
            climb = min(fpm * DT / 60, max(0.0, cleared - alt))
            alt += climb
            if alt < elev + 4000 and d > step:
                continue
            lines = ask(f"set lat {here[0]}", f"set lon {here[1]}", f"set alt {alt:.0f}",
                        f"set pa {alt:.0f}", f"set agl {alt - elev:.0f}", f"set gs {kt}",
                        f"set heading {hdg:.0f}", f"set vs {climb * 60 / DT:.0f}",
                        f"poll {DT:.0f}")
            while lines:
                more = []
                for l in lines:
                    if not re.search(r"\bATC\b.*:", l):
                        continue  # the answer to a call is not tagged
                    spoken.append(f"{ident:6} {alt:6.0f} ft  {l}")
                    lv = level_in(l)
                    if icao == "LFLP" and first_fix in HELD and lv > HELD[first_fix][0]:
                        early += [nm((lat, lon), here)[0]] * (
                            nm((lat, lon), here)[0] < HELD[first_fix][1] - 0.3)
                    if lv > cleared:
                        cleared = lv
                    m = re.search(r"contact ([A-Z][\w ]+?) on (\d+\.\d+)", l)
                    if m:
                        more += ask(f"set com {m[2]}",
                                    f"say {m[1]}, November Romeo Charlie, passing {alt:.0f} "
                                    f"feet, climbing flight level {cleared // 100}", "poll 5")
                lines = more
            if d <= step:
                break
        if low:
            good = alt >= low - 200
            ok &= good
            print(f"  {'PASS' if good else 'FAIL'}  {ident:6} {alt:6.0f} ft, minimum {low}")
    wrong = [x for x in spoken if re.search(r"confirm (route|SID)", x)
             and not x.startswith(first_fix)]
    print(f"  {'FAIL' if wrong else 'PASS'}  the turns of the SID are not challenged")
    ok &= not wrong
    if icao == "LFLP" and first_fix in HELD:
        print(f"  {'FAIL' if early else 'PASS'}  held at FL110 under Geneva for 30 NM")
        ok &= not early
    levels = [int(a or b.replace(",", "")) * (100 if a else 1) for x in spoken
              for a, b in re.findall(r"climb (?:flight level (\d+)|([\d,]+) feet)", x)]
    down = [b for a, b in zip(levels, levels[1:]) if b < a]
    print(f"  {'FAIL' if down else 'PASS'}  no climb to a lower level")
    ok &= not down
    if not ok or "-v" in sys.argv:
        print("\n".join("        " + s for s in spoken))
    ask.p.kill()
    return ok


if __name__ == "__main__":
    only = [a for a in sys.argv[1:] if a != "-v"]
    done = [fly(*f) for f in FLIGHTS if not only or f"{f[0]}{f[4]}" in only]
    print("REPLAY: PASS" if all(done) else "REPLAY: FAIL")
    sys.exit(0 if all(done) else 1)
