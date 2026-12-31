#!/usr/bin/env bash
# No OFP imported: Ground must say so instead of clearing the aircraft to
# whatever fix the FMS happens to be flying to (flight of 2026-12-30).
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
fails=0
ground() { printf '%s\n' "set cifp_dir $CIFP" "set airport LFLP" "set runway 22" "set dest VENAT" "$@" \
  "set on_ground 1" "set gs 0" "set com 121.730" "set freq_type GROUND" \
  "say Annecy Ground November One One One Romeo Charlie good morning" \
  "say November One One One Romeo Charlie information Alpha received request IFR clearance to Samedan" \
  "say November Romeo Charlie ready to taxi" quit | "$REPL" 2>&1 | grep "^ATC"; }
check() { if grep -qE "$2" <<<"$3"; then r=1; else r=0; fi
  if [ "$r" = "$4" ]; then echo "  PASS  $1"; else echo "  FAIL  $1"; echo "$3" | sed 's/^/        /'; fails=1; fi; }
out="$(ground clear_ofp)"
check "the missing plan is announced" "no flight plan received" "$out" 1
check "nothing is cleared" "cleared to" "$out" 0
out="$(ground)"
check "with a plan the clearance is given" "cleared to" "$out" 1
exit $fails
