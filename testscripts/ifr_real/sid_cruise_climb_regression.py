#!/usr/bin/env python3
"""The climb of a SID goes on to the cruise level, not only to the next minimum.

LIMF 36, KUKE1Z, flight of 2027-01-01, flown again on its recorded track: FL190 was
cleared for MATOG at 25:23, and FL220 only at 30:20, once FL190 was reached. No
ceiling was left on the SID. [C. P. Potter]
"""
import math
import os
import re
import sys

import sid_minima_flight as rig

HERE = os.path.dirname(os.path.abspath(__file__))
rows = [list(map(float, l.split(","))) for l in open(HERE + "/track_limf36_kukev.csv")
        if not l.startswith("#")]
rows = [r for r in rows if r[0] >= 18 * 60]  # Milan answered at 18:03, above the CTR
ask = rig.Repl()
route = ("KUKEV",) + rig.TURIN[1]
pos = rig.positions(set(route), (45.65, 7.2), 900)
out = ask(f"set cifp_dir {rig.DATA}/CIFP", "airport_pos LIMF 45.2026 7.6494",
          "airport_pos LFLP 45.929 6.099", "set airport LIMF", "set ifr_departure LIMF", "set ifr_departure_lat 45.2026", "set ifr_departure_lon 7.6494",
          "set airport_lat 45.2026", "set airport_lon 7.6494", "set runway 36",
          "set dest LFLP", "set cruise 22000", "set qnh 1018", "set fpl_first_fix KUKEV",
          "set takeoff_wind_runway 36", "set navlog_clear 1",
          *(f"set navlog_fix {i} {pos[i][0]} {pos[i][1]} 22000 CRZ 0" for i in route),
          "set on_ground 0", "set state IFR_RADAR_CONTACT", "set com 129.275",
          "set freq_type APPROACH")
calls = []
for a, b in zip(rows, rows[1:]):
    n = max(1, round((b[0] - a[0]) / 3))
    for k in range(1, n + 1):
        f = k / n
        t, lat, lon, alt, pa = (x + (y - x) * f for x, y in zip(a[:5], b[:5]))
        d, hdg = rig.nm(a[1:3], b[1:3])
        kt = d * 3600 / (b[0] - a[0])
        vs = (b[3] - a[3]) * 60 / (b[0] - a[0])
        lines = ask(f"set lat {lat}", f"set lon {lon}", f"set alt {alt:.0f}",
                    f"set pa {pa:.0f}", f"set agl {max(500, alt - 1000):.0f}",
                    f"set gs {kt:.0f}", f"set heading {hdg:.0f}", f"set vs {vs:.0f}",
                    f"poll {(b[0] - a[0]) / n:.2f}")
        while lines:
            more = []
            for l in lines:
                if not re.search(r"\bATC\b.*:", l):
                    continue
                calls.append((t, alt, l))
                m = re.search(r"contact ([A-Z][\w ]+?) on (\d+\.\d+)", l)
                if m:
                    more += ask(f"set com {m[2]}", f"say {m[1]}, November Romeo Charlie, "
                                f"passing {alt:.0f} feet", "poll 3")
            lines = more
ask.p.kill()
if "-v" in sys.argv:
    for t, alt, l in calls:
        print(f"  {int(t) // 60}:{int(t) % 60:02} {alt:6.0f} ft  {l}")
levels = [(t, int(m[1])) for t, _, l in calls for m in re.finditer(r"climb flight level (\d+)", l)]
first = next((t for t, fl in levels if fl == 220), 9e9)
ok = first < 26 * 60 and all(y[1] >= x[1] for x, y in zip(levels, levels[1:]))
print(f"  {'PASS' if ok else 'FAIL'}  FL220 cleared at "
      f"{'never' if first > 9e8 else f'{int(first) // 60}:{int(first) % 60:02}'}, before 26:00, no step back")
print("REPLAY: PASS" if ok else "REPLAY: FAIL")
sys.exit(0 if ok else 1)
