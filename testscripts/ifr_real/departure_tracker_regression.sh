#!/usr/bin/env bash
# Runway 22 at Annecy is flown south-west, the route goes north-east. The route
# tracker must start on the first fix all the same, and follow the flight.
# Replays the real flight LFLP -> LSZS of 2026-12-31. [C. P. Potter]
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
REPL="${REPL:-$REPO/build/atc_ifr_repl}"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
export XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
fails=0
# $1 = lines played at the end of the track, $2 = heading at the first call
fly() { python3 -I - "$HERE/track_lflp22_lszs.csv" "$CIFP" "$1" "$2" <<'P' | timeout 60 "$REPL" 2>&1
import sys
rows=[list(map(float,l.split(','))) for l in open(sys.argv[1]) if l[0]!='#']
fix="VENAT 46.2442 6.5967,SOSAL 46.5581 6.8844,TELNO 46.7720 7.2708,KORED 46.8506 7.4142,KONOL 46.9953 7.6808,BERSU 47.1355 7.9413,SUREP 47.1653 8.0108,DITON 47.3022 8.3333,RIPUS 47.2603 8.5,GERSA 47.0394 8.5321,KELIP 46.9562 8.7617,SOPER 46.8894 8.9444,PELAD 46.5989 9.7258"
print("set navlog_clear 1\nset cifp_dir "+sys.argv[2])
fl=17000 # as filed: FL170, FL190 from SUREP
for f in fix.split(','):
    print("set navlog_fix",f,fl,"CRZ 0")
    if f.startswith("SUREP"): fl=19000
print("set airport LFLP\nset airport_lat 45.929\nset airport_lon 6.099\nset ifr_departure LFLP\nset dest LSZS\nset cruise 17000\nset runway 22\nset on_ground 0\nset agl 5000\nset com 121.205\nset freq_type APPROACH")
def put(r,vs): print(f"set lat {r[1]}\nset lon {r[2]}\nset alt {r[3]}\nset pa {r[4]}\nset heading {r[5]}\nset gs {r[6]}\nset vs {vs}")
rows[0][5]=float(sys.argv[4]); put(rows[0],1000)
print("set state IFR_RADAR_CONTACT\npoll 1")
SW={1063:("119.530","Geneva Approach","APPROACH"),1715:("124.225","Swiss Radar","UNKNOWN"),2126:("128.050","Swiss Radar","UNKNOWN")}
for a,b in zip(rows,rows[1:]):
    if a[0] in SW:
        c,n,t=SW[a[0]]; print(f"set com {c}\nset freq_type {t}\nsay {n} November Romeo Charlie flight level {int(a[4]/1000)*10}")
    if a[0]==2157: print("say Oscar Tango, request flight level 190\nsay climb flight level 190, Oscar Tango")
    n=max(1,round((b[0]-a[0])/5)); vs=(b[4]-a[4])/(b[0]-a[0])*60
    for k in range(n):
        put([x+(y-x)*k/n for x,y in zip(a,b)],vs); print("poll 5")
put(rows[-1],0); print(sys.argv[3]); print("quit")
P
}
check() { if grep -qiE "$2" <<<"$3"; then r=1; else r=0; fi
  if [ "$r" = "$4" ]; then echo "  PASS  $1"; else echo "  FAIL  $1"; grep -E "^(ATC|> ATC|STEER)|\[route\]" <<<"$3" | cut -c1-150 | tail -25 | sed 's/^/        /'; fails=1; fi; }
for h in 216 45 300; do
  out="$(fly $'say Oscar Tango, request a direct to Soper.\npoll 1\nstate' $h)"
  check "first call on heading $h: tracker starts on VENAT" "departure tracker: next fix VENAT \(idx 0" "$out" 1
  check "  direct SOPER granted 50 NM ahead of it" "proceed direct SOPER" "$out" 1
  check "  route followed fix by fix, up to KONOL" "(near|passed) KONOL" "$out" 1
  check "  no deviation call on a route well flown" "deviation|appear tracking" "$out" 0
done
[ -n "${SHOW:-}" ] && grep -E "ATC|route\]|deviation|tracking|STEER" <<<"$out"
check "a point really behind is still refused" "unable direct SOSAL, point already passed" "$(fly 'say Oscar Tango, request direct SOSAL' 216)" 1
exit $fails
