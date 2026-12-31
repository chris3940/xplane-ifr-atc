#!/usr/bin/env bash
# A direct to the SID exit fix is only worth saying while a SID fix is still
# ahead to be cut. LFLP VENA2A: SOCOF -> LP610 -> VENAT (flight of 2026-12-29).
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json" XP_ATC_SHORTCUT_ALWAYS=1
fails=0
# fly <lat> <lon> <heading>: check in close to the field, then jump to the point
fly() {
  printf '%s\n' "set cifp_dir $CIFP" "set airport LFLP" "set airport_lat 45.9309" \
    "set airport_lon 6.1055" "set runway 22" "set dest LSZS" "set cruise 17000" \
    "set navlog_clear 1" "set navlog_fix VENAT 46.244167 6.596667 14100 CLB 0" \
    "set navlog_fix SOSAL 46.6 6.9 17000 CRZ 0" \
    "set ifr_sid VENA2A" "set ifr_sid_last_fix VENAT" "set lat 45.9023" \
    "set lon 6.0680" "set alt 5276" "set pa 5276" "set agl 3800" \
    "set on_ground 0" "set gs 200" "set vs 1500" "set heading 216" \
    "set com 121.205" "set freq_type APPROACH" "set state IFR/RADAR_CONTACT" \
    "poll 5" "poll 5" "set lat $1" "set lon $2" "set heading $3" "set alt 12465" \
    "set pa 12465" "poll 5" "poll 5" "quit" | "$REPL" 2>&1
}
out="$(fly 46.12 6.39 43)"
if grep -q "ATC.*direct VENAT" <<<"$out"; then
  echo "  FAIL  past LP610, 'direct VENAT' cuts nothing"; fails=1
else echo "  PASS  past LP610, no empty 'direct VENAT'"; fi
out="$(fly 46.05 5.75 100)"
if grep -q "ATC.*direct VENAT, when able" <<<"$out"; then
  echo "  PASS  the direct is still offered while it cuts the SID"
else echo "  FAIL  the direct is never offered any more"; fails=1; fi
exit $fails
