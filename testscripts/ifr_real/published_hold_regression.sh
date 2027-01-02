#!/usr/bin/env bash
# A hold is given only where the fix has one. [C. P. Potter]
#
# LIMF -> LFLP 2027-01-01, SALEV 3P: "hold at PINOT as published". The published hold
# was the one of another PINOT, near Shanghai. The hold of this arrival is at PIRUV.
# Then six readbacks of the hold were answered "say again".
# The navigation data is made here: cycle 2605 had the PINOT of Shanghai, 2606 not.
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="${ATC_REPL:-$REPO/build/atc_ifr_repl}"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
export XP_AIRSPACE_OVERLAY="$REPO/Resources/airspace+.txt"
export ATC_SEED=1
[[ -x "$REPL" ]] || { echo "FAIL: $REPL not built (make ifr-repl)"; exit 1; }
[[ -f "$CIFP/LFLP.dat" ]] || { echo "SKIP: no LFLP procedures"; exit 0; }

D="$(mktemp -d)"; trap 'rm -rf "$D"' EXIT
for f in "$CIFP"/../*; do [[ "$(basename "$f")" == earth_hold.dat ]] || ln -s "$(realpath "$f")" "$D/"; done
{ grep -v -E '^ *PINOT |^99$' "$CIFP/../earth_hold.dat"
  echo "PINOT ZS ENRT 11    266.0      1.0      0.0 L        0        0      225"
  echo 99; } > "$D/earth_hold.dat"

fails=0
ok()  { if grep -qE -- "$2" <<<"$out"; then echo "  PASS  $1"; else echo "  FAIL  $1"; fails=$((fails+1)); fi; }
nok() { if grep -qE -- "$2" <<<"$out"; then echo "  FAIL  $1"; fails=$((fails+1)); else echo "  PASS  $1"; fi; }

arrival() { # <hold %> <commands after GOVNA>
  printf '%s\n' "set cifp_dir $D/CIFP" "set dest LFLP" "set runway 04" \
    "airport_pos LFLP 45.929 6.099" "set zulu 0930" "set alt 9000" "set pa 9000" \
    "set on_ground 0" "set gs 200" "goto SALEV" "arrival LFLP SALE3P R04-Z" \
    "goto SALEV" "poll 3" "goto PINOT" "poll 3" "goto COLLO" "poll 3" \
    "goto LUVOB" "poll 3" "goto KENZO" "poll 3" "goto GOVNA" "poll 3" "$2" quit |
    XP_ATC_HOLD_PCT="$1" timeout 50 "$REPL" 2>&1
}

echo "=== the hold is at the fix that has one"
out="$(arrival 100 "say Hold at Pino, Oscar Tango
say All that Pina has published, maintain flight level 90, expect further clearance at 0942, Oscar Tango
say Continue holding, Oscar Tango
goto PIRUV
poll 5
set zulu 0950
poll 3
poll 30
poll 30")"
nok "no hold at PINOT" "ATC.*hold at PINOT"
ok  "hold at PIRUV as published" "ATC.*hold at PIRUV as published, maintain flight level 90, expect further clearance"
nok "the readbacks are accepted" "ATC.*(say again|garbled)"
ok  "the three readbacks are understood" "hold: read back"
ok  "the hold ends at its time" "ATC.*cleared to leave the hold"
hold=$(grep -nE "^ATC.*hold at PIRUV" <<<"$out" | head -1 | cut -d: -f1)
clr=$(grep -nE "^ATC.*cleared .*approach" <<<"$out" | head -1 | cut -d: -f1)
if [[ -z "$clr" || "$clr" -gt "${hold:-0}" ]]; then echo "  PASS  not cleared for the approach before the hold"
else echo "  FAIL  cleared for the approach, then held"; fails=$((fails+1)); fi

echo "=== no hold when none is drawn"
out="$(arrival 0 "goto PIRUV
poll 5")"
nok "no hold" "ATC.*hold at"
[[ "${VERBOSE:-}" ]] && arrival 100 "say Hold at Pino, Oscar Tango
goto PIRUV
poll 5
set zulu 0950
poll 3
poll 30
poll 30" | grep -E "ATC|hold"
echo; (( fails == 0 )) && echo "PASS" || { echo "FAIL ($fails)"; exit 1; }
