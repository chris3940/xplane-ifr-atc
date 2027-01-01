#!/usr/bin/env bash
# On final, landing clearance given: no needless question, and a report is answered.
#
# User, 2027-01-01, LSZS RNAV 21: "confirm established on the approach" to an
# aircraft exactly on the published track, then "say again" three times to
# "Establish on the approach runway 21". [C. P. Potter]
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
export XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
if [[ ! -x "$REPL" ]]; then echo "FAIL: $REPL not built"; exit 1; fi
FAILED=0
want()   { if grep -qiE -e "$2" <<<"$OUT"; then echo "  PASS  $1";
           else echo "  FAIL  $1"; echo "        expected /$2/"; FAILED=1; fi; }
reject() { if grep -qiE -e "$2" <<<"$OUT"; then echo "  FAIL  $1";
           echo "        did NOT expect /$2/"; FAILED=1; else echo "  PASS  $1"; fi; }

# The arrival is flown for real up to the transfer, then the final of 2027-01-01.
after="$(mktemp)"
trap 'rm -f "$after"' EXIT
cat > "$after" <<SCRIPT
set com 135.325
set freq_type TOWER
clear_runways
add_runway 03 46.5265 9.8745 21 46.5417 9.8937
set on_ground 0
set lat 46.6802
set lon 10.0802
set alt 10987
set pa 11345
set agl 5300
say Establish runway two-one, Oscar Tango.
set lat 46.6218
set lon 9.9975
set alt 8674
set pa 9030
set agl 2800
$(for _ in $(seq 12); do echo "poll 5"; done)
say Establish on the approach runway 21, Oscar Tango.
say Establish runway two-one, Oscar Tango.
SCRIPT
echo "=== on final, landing clearance given ==="
OUT="$(ATC_REPL="$REPL" ATC_AFTER="$after" XP_ATC_FORCE_VECTORING=1 ATC_SEED=1 ATC_FMS=1 XP_ATC_HOLD_PCT=0 \
       python3 "$REPO/testscripts/ifr_real/fly.py" "$REPO/testscripts/ifr_real/route_lszs21.json" 2>&1)"
[[ -n "${SHOW:-}" ]] && grep -E "ATC|STATE|approach\]" <<<"$OUT"
want   "the landing information is given"      "runway 21, land at your discretion"
reject "no question on the published track"    "confirm established"
want   "the report is answered"                "ATC.*, roger\."
reject "and never with say again"              "say again"
[[ $FAILED -eq 0 ]] && echo "final report: PASS" || echo "final report: FAIL"
exit $FAILED
