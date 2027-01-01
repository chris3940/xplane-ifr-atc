#!/usr/bin/env bash
# ATC never clears a climb below the next published minimum of the SID.
#
# Flight of 2027-01-01, LFLP -> LSZS, package 48: VENAT 2A wants FL130 or above
# at LP610. Cleared for take-off on 22, the wind runway turned to 04 during the
# roll; 04 has no SID, the minimum read 0 and Chambery cleared FL100. The eight
# earlier flights had been given FL130.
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

# $1 = runway given by ATC (may be empty), $2 = wind runway at lift-off
flight() { cat <<SCRIPT
set cifp_dir $CIFP
airport_pos LFLP 45.929 6.099
set airport LFLP
set ifr_departure LFLP
set airport_lat 45.929
set airport_lon 6.099
set runway 22
set dest LSZS
set cruise 17000
set qnh 1002
set fpl_first_fix VENAT
set navlog_clear 1
set navlog_fix LP610 46.0214 6.2167 13000 CLB 1
set navlog_fix VENAT 46.2442 6.5967 16000 CLB 1
set navlog_fix SOSAL 46.3000 6.8000 17000 CRZ 0
set state IFR_DEPARTURE_CLEARED
${1:+set assigned_runway $1}
set takeoff_wind_runway $2
set on_ground 0
set lat 45.9012
set lon 6.0663
set alt 5456
set pa 5518
set agl 3900
set gs 180
set heading 212
set vs 2500
set com 121.205
set freq_type APPROACH
set state IFR_RADAR_CONTACT
poll 5
poll 5
poll 5
poll 5
SCRIPT
}

echo "=== SID published minimum ==="
echo "--- cleared on 22, the wind turns to 04 during the roll ---"
run "$(flight 22 04)"
want   "the runway stays the one ATC gave"   "departure runway 22, SID VENA2A, floor 13000"
want   "FL130 is cleared, the SID minimum"   "ATC \[sid\]:.*climb flight level 130"
reject "never below it"                      "ATC \[sid\]:.*climb flight level (1[0-2]0|[0-9]0)"

echo "--- the window follows the SID: SOCOF, LP610, VENAT ---"
run "$(flight 22 22 | sed '/^set state IFR_RADAR_CONTACT/,$d')
set on_ground 1
poll 5
set on_ground 0
poll 5
set lat 45.8620
set lon 6.0210
poll 5
set lat 45.9300
set lon 6.0300
poll 5
set lat 46.0210
set lon 6.2160
poll 5
set lat 46.0600
set lon 6.2800
poll 5"
got="$(grep -oE "STEER : .*" <<<"$OUT" | sed 's/STEER : //' | tr '\n' ' ')"
if [[ "$got" == "SOCOF LP610 VENAT " ]]; then echo "  PASS  the fixes of the SID, in order";
else echo "  FAIL  the fixes of the SID, in order"; echo "        got: $got"; FAILED=1; fi

echo "--- a real departure off 04, which borrows the SID of 22 ---"
run "$(flight 04 04)"
want   "the minimum of the borrowed SID"     "departure runway 04, SID VENA2A, floor 13000"
want   "FL130 is cleared"                    "ATC \[sid\]:.*climb flight level 130"

echo "--- no runway given yet: the wind decides ---"
run "$(flight "" 04)"
want   "the wind runway is taken"            "departure runway 04"

if [[ $FAILED -ne 0 ]]; then echo "RESULT: FAIL"; exit 1; fi
echo "RESULT: PASS"
