#!/usr/bin/env bash
# Samedan, runway 21, from the west (real flight 2026-12-31): the level given as
# FL160 stays FL160, the QNH is given when asked for, and the vectors bring the
# aircraft back before the FAF instead of taking it away from RONAG. [C. P. Potter]
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json" XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
fails=0
check() { if grep -qiE "$2" <<<"$3"; then r=1; else r=0; fi
  if [ "$r" = "$4" ]; then echo "  PASS  $1"; else echo "  FAIL  $1"; grep -E "ATC|level challenge|cleared alt" <<<"$3" | cut -c1-170 | tail -15 | sed 's/^/        /'; fails=1; fi; }
out="$(printf '%s\n' "set navlog_clear 1" "set cifp_dir $CIFP" "set navlog_fix SOPER 46.8894 8.9444 16000 CRZ 0" \
  "set navlog_fix PELAD 46.5989 9.7258 10700 DSC 0" "set dest LSZS" "set cruise 16000" "set runway 21" "set wind_dir 210" "set wind_kt 12" "set qnh 1000" \
  "set lat 46.72" "set lon 9.40" "set alt 15366" "set pa 15999" "set agl 7000" "set on_ground 0" "set gs 280" "set vs 0" \
  "set heading 118" "set com 128.050" "jump enroute 16000" "airport_pos LSZS 46.5341 9.8841" "airport_elev LSZS 5600" "poll 5" "set lat 46.6946" "set lon 9.4705" "poll 30" "poll 30" \
  "say Oscar Tango, expect RNAV approach runway 21" "poll 30" "poll 30" "poll 30" \
  "say 16000 feet, can you give me the QNH, Oscar Tango?" "poll 5" state quit | timeout 40 "${REPL:-$REPO/build/atc_ifr_repl}" 2>&1)"
check "the arrival clearance was given" "ATC .*expect RNAV approach runway 21" "$out" 1
check "an aircraft at FL160 on an FL160 clearance is not challenged" "confirm your level|check altitude" "$out" 0
check "FL160 never becomes 16000 feet" "^(> )?ATC( +:| \\[).*16000 feet" "$out" 0
check "the QNH asked for is given" "ATC .*, QNH 1000\." "$out" 1
[ -n "${SHOW:-}" ] && grep -E "ATC|cleared alt|QNH\)" <<<"$out"
out="$(XP_ATC_FORCE_VECTORING=1 ATC_SEED=1 ATC_FMS=1 XP_ATC_HOLD_PCT=0 timeout 60 python3 "$REPO/testscripts/ifr_real/fly.py" "$REPO/testscripts/ifr_real/route_lszs21.json" 2>&1)"
check "vectors: alongside, across, intercept" "vectors issued +06[0-9] -> 1[67][0-9] -> 203" "$out" 1
check "never away on heading 007" "heading 007" "$out" 0
check "level and QNH with the approach clearance" "descend 13000 feet, QNH [0-9]+ until established, cleared RNAV" "$out" 1
check "transferred to Samedan Information" "contact Samedan Information on 135.325" "$out" 1
exit $fails
