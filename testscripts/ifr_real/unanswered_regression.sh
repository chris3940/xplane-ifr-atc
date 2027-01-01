#!/usr/bin/env bash
# An instruction nobody answers is given again.
#
# User, 2027-01-01: a frequency change left without a readback was never
# repeated. The controller counted in silence, then forgot it. [C. P. Potter]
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
times()  { local n; n=$(grep -cE -e "$3" <<<"$OUT");
           if [[ $n -eq $2 ]]; then echo "  PASS  $1"; else
           echo "  FAIL  $1"; echo "        $n times /$3/, expected $2"; FAILED=1; fi; }

# Out of Nice: "contact Marseille on 119.755" comes within 20 NM.
transfer() { cat <<SCRIPT
set cifp_dir $CIFP
airport_pos LFMN 43.665 7.215
set airport LFMN
set ifr_departure LFMN
set runway 04R
set dest EGLL
set airport_lat 43.665
set airport_lon 7.215
set lat 43.66
set lon 7.21
set alt 5000
set pa 5000
set gs 300
set heading 350
set vs 2500
set cruise 45000
set on_ground 0
set agl 4900
set com 120.160
set freq_type APPROACH
set navlog_clear 1
set navlog_fix BASIP 45.50 6.20 8000 CLB 1
set navlog_fix MERLU 49.50 3.00 45000 CRZ 0
set ifr_sid BASI8A
set ifr_sid_last_fix MERLU
set state IFR_RADAR_CONTACT
fly 20
set vs 0
$1
SCRIPT
}
polls() { for _ in $(seq "$1"); do echo "poll 5"; done; }

echo "=== an instruction left without an answer ==="
echo "--- the frequency change is not read back ---"
run "$(transfer "$(polls 30)")"
want   "Marseille is given"                 "ATC \[sid\]:.*contact Marseille on 119.755"
want   "and given again"                 "ATC \[again\]:.*contact Marseille on 119.755"
times  "three times at most"             3 "ATC \[again\]:.*contact Marseille"

echo "--- read back, but the radio stays on the old frequency ---"
run "$(transfer "say contact Marseille on 119.755, Oscar Tango
$(polls 15)")"
reject "he is given the time to switch"  "ATC \[again\]:.*contact Marseille"
run "$(transfer "say contact Marseille on 119.755, Oscar Tango
$(polls 25)")"
want   "then he is called again"         "ATC \[again\]:.*contact Marseille on 119.755"

echo "--- read back and switched ---"
run "$(transfer "say contact Marseille on 119.755, Oscar Tango
set com 119.755
$(polls 30)")"
reject "nothing is repeated"             "ATC \[again\]"

echo "--- a level is not read back ---"
level() { cat <<SCRIPT
set cifp_dir $CIFP
set navlog_clear 1
set navlog_fix GERSA 47.0394 8.5321 17000 CRZ 0
set navlog_fix PELAD 46.5989 9.7258 17000 CRZ 0
set dest LSZS
set cruise 17000
set on_ground 0
set lat 46.9
set lon 7.0
set heading 70
set gs 200
set com ${2:-124.225}
set alt 17000
set pa 17000
jump enroute 17000
set alt 17000
set pa 17000
poll 5
say request flight level 190, Oscar Tango
$1
SCRIPT
}
run "$(level "$(polls 8)")"
want   "the level is given"              "ATC +:.*climb.* flight level 190"
want   "and given again"                 "ATC \[again\]:.*climb.* flight level 190"
run "$(level "$(polls 14)" 128.050)"
want   "a transfer meanwhile: both again" "ATC \[again\]:.*climb.* flight level 190\. Contact Swiss Radar on 124.225"
run "$(level "say climbing flight level 190, Oscar Tango
$(polls 8)")"
reject "not when it was read back"       "ATC \[again\]"

if [[ $FAILED -ne 0 ]]; then echo "RESULT: FAIL"; exit 1; fi
echo "RESULT: PASS"
