#!/usr/bin/env bash
# The SID given at Turin, its transition, and the first altitude.
#
# Ground test of 2027-01-01, LIMF -> LFLP, release 0.9.1: runway 36 to KUKEV was
# cleared "via TOP 1 Alpha, initial climb to 2000 feet". TOP 1 Alpha first flies
# 19 NM south; the three flights of July 2026 had been given KUKE 1 Zulu. The
# transition to KUKEV was not spoken, and the SID requires 6000 ft.
# [C. P. Potter]
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
CIFP="$HOME/X-Plane 12/Custom Data/CIFP"
export XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
if [[ ! -x "$REPL" ]]; then echo "FAIL: $REPL not built"; exit 1; fi

FAILED=0
run() { OUT="$(printf '%s' "$1" | "$REPL" 2>&1)"; }
want()   { if grep -qiE -e "$2" <<<"$OUT"; then echo "  PASS  $1";
           else echo "  FAIL  $1"; echo "        expected /$2/"; FAILED=1; fi; }
reject() { if grep -qiE -e "$2" <<<"$OUT"; then echo "  FAIL  $1";
           echo "        did NOT expect /$2/"; FAILED=1; else echo "  PASS  $1"; fi; }

# $1 = runway, $2 = SID forced by hand (empty = the plugin chooses)
clearance() { cat <<SCRIPT
set cifp_dir $CIFP
airport_pos LIMF 45.2026 7.6494
set airport LIMF
set ifr_departure LIMF
set airport_lat 45.2026
set airport_lon 7.6494
set runway $1
set dest LFLP
set cruise 22000
set qnh 1000
set on_ground 1
set lat 45.1974
set lon 7.6422
set alt 972
set pa 1311
set agl 0
set gs 0
set com 121.700
set freq_type GROUND
set fpl_first_fix KUKEV
set takeoff_wind_runway $1
${2:+set ifr_sid_last_fix KUKEV}
${2:+set ifr_sid $2}
say Torino Ground, Foxtrot Charlie Papa Oscar Tango, request IFR clearance to Annecy, information Alpha received
SCRIPT
}

echo "== runway 36 to KUKEV"
run "$(clearance 36 "")"
want   "KUKE1Z is assigned"                 "SID KUKE1Z"
want   "spoken with the full fix name"      "via KUKEV 1 Zulu"
want   "first altitude at the SID minimum"  "initial climb to 6000 feet"
reject "no more TOP 1 Alpha"                "TOP 1"

echo "== runway 18 to KUKEV"
run "$(clearance 18 "")"
want   "KUKE1Y is assigned"                 "SID KUKE1Y"
want   "first altitude at the SID minimum"  "initial climb to 6000 feet"

echo "== a SID with a transition"
run "$(clearance 36 TOP1A.KUK8L)"
want   "the transition is spoken"  "via TOP 1 Alpha, KUKEV 8 Lima transition"
want   "first altitude at TOP"     "initial climb to 6000 feet"
want   "exit fix of that branch"   "floor 6000 ft @TOP, exit KUKEV"

# In the climb, off the coordinates of MF702: what the next controller clears.
airborne() { clearance 36 "$1" | grep -v '^say'; cat <<SCRIPT
set state IFR_DEPARTURE_CLEARED
set assigned_runway 36
set on_ground 0
set lat 45.2526
set lon 7.6531
set alt 3300
set pa 3640
set agl 2400
set gs 160
set heading 60
set vs 1800
set com 129.275
set freq_type APPROACH
set state IFR_RADAR_CONTACT
poll 5
poll 5
poll 5
poll 5
SCRIPT
}
for sid in "" TOP1A.KUK8L; do
  echo "== in the climb, ${sid:-KUKE1Z}"
  run "$(airborne "$sid")"
  want   "a climb is cleared"         "climb (to )?(FL|flight level )[0-9]+"
  reject "never below 6000 ft"        "climb (to )?([1-5]000 feet|(FL|flight level )0?[1-5]0\\b)"
  grep -iE "climb (to )?(FL|flight)" <<<"$OUT" | head -2 | cut -c1-160
done

[[ $FAILED = 0 ]] && echo "REPLAY: PASS" || echo "REPLAY: FAIL"
exit $FAILED
