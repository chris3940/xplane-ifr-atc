#!/usr/bin/env bash
# The cruise controller must watch the aircraft whatever TYPE its frequency has.
# Replays the track of a real flight (LFLP -> LSZS, 2026-12-30): FL180 flown on
# an FL170 clearance, then headings of the pilot's own, without a word from ATC,
# because 119.175 was classified Approach. [C. P. Potter]
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
export XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
out="$(python3 -I - "$HERE/track_lszs_unwatched.csv" "$CIFP" <<'P' | timeout 60 "$REPO/build/atc_ifr_repl" 2>&1
import sys
rows=[list(map(float,l.split(','))) for l in open(sys.argv[1]) if l[0]!='#']
fix="VENAT 46.2442 6.5967,SOSAL 46.5581 6.8844,TELNO 46.7720 7.2708,KORED 46.8506 7.4142,KONOL 46.9953 7.6808,BERSU 47.1355 7.9413,SUREP 47.1653 8.0108,DITON 47.3022 8.3333,RIPUS 47.2603 8.5,GERSA 47.0394 8.5321,KELIP 46.9562 8.7617,SOPER 46.8894 8.9444,PELAD 46.5989 9.7258"
print("set navlog_clear 1\nset cifp_dir "+sys.argv[2])
for f in fix.split(','): print("set navlog_fix",f,"17000 CRZ 0")
print("set dest LSZS\nset cruise 17000\nset runway 21\nset on_ground 0\nset agl 12000\nset com 119.530\nset freq_type APPROACH")
def put(r,vs):
    print(f"set lat {r[1]}\nset lon {r[2]}\nset alt {r[3]}\nset pa {r[4]}\nset heading {r[5]}\nset gs {r[6]}\nset vs {vs}")
put(rows[0],1800);print("jump enroute 17000\nset freq_type APPROACH")
sw=False
for a,b in zip(rows,rows[1:]):
    n=max(1,round((b[0]-a[0])/5)); vs=(b[4]-a[4])/(b[0]-a[0])*60
    for k in range(n):
        put([x+(y-x)*k/n for x,y in zip(a,b)],vs)
        if a[0]>=2304 and not sw:
            sw=1;print("set com 124.225\nset freq_type UNKNOWN\nsay Swiss Radar November Romeo Charlie flight level 180")
        if a[0]>=2464 and sw==1:
            sw=2;print("set com 128.050\nset freq_type APPROACH\nsay Swiss Radar November Romeo Charlie flight level 170")
        print("poll 5")
print("quit")
P
)"
[ -n "${SHOW:-}" ] && grep -vE "^\[t=" <<<"$out"
fails=0
check() { if grep -qiE "$2" <<<"$out"; then echo "  PASS  $1"; else echo "  FAIL  $1"; fails=1; fi; }
check "FL180 on an FL170 clearance is challenged" "check altitude, you are [0-9]+ feet above assigned flight level 170"
check "headings of the pilot's own are challenged" "course deviation|cross-track deviation"
check "GENEVA CTA is worked on 124.225" "sector change -> Swiss Radar 124\.225"
check "ZURICH CTA is worked on 128.050" "sector change -> Swiss Radar 128\.050"
n="$(grep -c "sector change ->" <<<"$out")"
if [ "$n" = 2 ]; then echo "  PASS  each transfer once"; else echo "  FAIL  each transfer once ($n)"; fails=1; fi
# The phase never follows the kind of frequency: same calls, same answers, same
# state in cruise whether 128.050 is classified Approach or not.
cruise() { printf '%s\n' "set cifp_dir $CIFP" "set navlog_fix GERSA 47.0394 8.5321 19000 CRZ 0" \
  "set navlog_fix PELAD 46.5989 9.7258 10700 DSC 0" "set dest LSZS" "set cruise 19000" "set runway 21" \
  "set on_ground 0" "set lat 47.0" "set lon 7.7" "set alt 19000" "set pa 19000" "set agl 12000" \
  "set heading 90" "set gs 300" "set com 128.050" "jump enroute 19000" "set freq_type $1" "poll 16" \
  "say Swiss Radar November Romeo Charlie flight level 190" "say November Romeo Charlie radio check" \
  "say Swiss Approach November Romeo Charlie request direct PELAD" "poll 100" "poll 100" state quit |
  timeout 30 "$REPO/build/atc_ifr_repl" 2>&1 | grep -E "^ATC |ATC state: IFR|IFR en-route: [^s]"; }
a="$(cruise UNKNOWN)"; b="$(cruise APPROACH)"
if [ -n "$a" ] && [ "$a" = "$b" ]; then echo "  PASS  cruise is the same on an approach frequency"
else echo "  FAIL  cruise is the same on an approach frequency"; diff <(echo "$a") <(echo "$b"); fails=1; fi
[ -n "${SHOW:-}" ] && echo "$b"
exit $fails
