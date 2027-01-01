#!/usr/bin/env bash
# A pilot who forgot standard (or the QNH on the way down) is told so.
#
# Flight of 2027-01-01, LFLP -> LSZS: FL100 flown on QNH 1002, so at about FL103,
# and nobody said a word. The plugin read the pilot's own altimeter and took it
# for Mode C. ICAO Doc 4444 8.5.5.1.3, wording 12.4.3.12.
# [C. P. Potter]
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
CIFP="$HOME/X-Plane 12/Custom Data/CIFP"
if [[ ! -x "$REPL" ]]; then echo "FAIL: $REPL not built"; exit 1; fi

FAILED=0
run() { OUT="$(printf '%s' "$1" | "$REPL" 2>&1)"; }
want()   { if grep -qiE -e "$2" <<<"$OUT"; then echo "  PASS  $1";
           else echo "  FAIL  $1"; echo "        expected /$2/"; FAILED=1; fi; }
reject() { if grep -qiE -e "$2" <<<"$OUT"; then echo "  FAIL  $1";
           echo "        did NOT expect /$2/"; FAILED=1; else echo "  PASS  $1"; fi; }

# The climb out of Annecy. $1 = level given, $2 = true altitude once level,
# $3 = true pressure altitude once level, $4 = what follows
climb() { cat <<SCRIPT
set cifp_dir $CIFP
airport_pos LFLP 45.929 6.099
set airport LFLP
set ifr_departure LFLP
set airport_lat 45.929
set airport_lon 6.099
set runway 22
set dest LSZS
set cruise 10000
set qnh 1002
set navlog_clear 1
set navlog_fix VENAT 46.2442 6.5967 10000 CRZ 0
set navlog_fix GERSA 47.0394 8.5321 10000 CRZ 0
set on_ground 0
set lat 45.90
set lon 6.06
set alt 5456
set pa 5760
set agl 3900
set gs 180
set heading 50
set vs 2500
set com 121.205
set freq_type APPROACH
set state IFR_RADAR_CONTACT
poll 5
poll 5
poll 5
poll 5
set alt $1
set pa $2
set vs 0
poll 30
poll 30
poll 30
$3
SCRIPT
}

echo "=== altimeter setting ==="
echo "--- FL100 flown on QNH 1002: Mode C shows FL103 ---"
run "$(climb 9811 10328 "")"
want   "FL100 was the level given"      "ATC .*climb flight level 100"
want   "the pilot is told"              "ATC .*check altimeter setting and confirm flight level 100"
want   "in the words of ICAO"           "altimeter check #1: cleared 10000 ft"

echo "--- he answers, then corrects ---"
run "$(climb 9811 10328 "say altimeter setting 1013, flight level 100, Oscar Tango
set pa 10000
poll 30
poll 30
poll 30
poll 30")"
want   "the answer is acknowledged"     "roger\."
reject "and it is not asked again"      "altimeter check #2"

echo "--- he does nothing: asked again, three times at most ---"
run "$(climb 9811 10328 "poll 30
poll 30
poll 30
poll 30
poll 30
poll 30
poll 30
poll 30
poll 30
poll 30")"
want   "asked again"                    "altimeter check #2"
reject "never a fourth time"            "altimeter check #4"

echo "--- on standard: not a word ---"
run "$(climb 9500 10020 "poll 30
poll 30")"
reject "FL100 is flown right"           "check altimeter"

echo "--- the tolerance is 300 ft, 200 ft in RVSM ---"
run "$(climb 9770 10290 "poll 30
poll 30")"
reject "290 ft off at FL100: nothing"   "check altimeter"
run "$(climb 9800 10320 "")"
want   "320 ft off: told"               "check altimeter setting and confirm flight level 100"
run "$(climb 9160 9680 "")"
want   "320 ft low: told as well"       "check altimeter setting and confirm flight level 100"
rvsm() { cat <<SCRIPT
set cifp_dir $CIFP
set navlog_clear 1
set navlog_fix GERSA 47.0394 8.5321 31000 CRZ 0
set dest LSZS
set cruise 31000
set qnh 1020
set on_ground 0
set lat 47.0
set lon 7.7
set heading 90
set gs 300
set com 128.050
set alt 30000
set pa 30000
jump enroute 31000
set alt 30000
set pa 30000
set vs 1000
poll 5
set pa $1
set vs 0
poll 30
poll 30
poll 30
SCRIPT
}
run "$(rvsm 30750)"
want   "250 ft off at FL310: told"      "check altimeter setting and confirm flight level 310"
run "$(rvsm 30820)"
reject "180 ft off at FL310: nothing"   "check alti"

echo "--- descending, standard kept below the transition level ---"
# TL for TA 5000 (default) is above 4000 ft: cleared in feet, flown on 1013.
run "$(cat <<SCRIPT
set cifp_dir $CIFP
set navlog_clear 1
set dest LSGG
set qnh 1002
set on_ground 0
set lat 46.5
set lon 6.5
set heading 220
set gs 220
set com 119.530
set freq_type APPROACH
set cruise 15000
set alt 7000
set pa 7300
set vs -1500
jump descent 4000
set alt 7000
set pa 7300
set vs -1500
poll 5
set alt 3690
set pa 4000
set vs 0
poll 30
poll 30
poll 30
SCRIPT
)"
want   "told, with the QNH"             "QNH 1002, check altimeter setting and confirm 4000 feet"

if [[ $FAILED -ne 0 ]]; then echo "RESULT: FAIL"; exit 1; fi
echo "RESULT: PASS"
