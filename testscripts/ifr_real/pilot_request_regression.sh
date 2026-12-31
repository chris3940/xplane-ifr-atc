#!/usr/bin/env bash
# "Request direct X", "request flight level N": always answered, without the
# language model, and never silently. [C. P. Potter]
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPL="$REPO/build/atc_ifr_repl"
export XP_AIRPORT_OVERRIDES="$REPO/Resources/airport+.json"
CIFP="${XP_CIFP_DIR:-$HOME/X-Plane 12/Custom Data/CIFP}"
fails=0
# $1 = longitude of the start (7.5 = far from the descent), rest = pilot calls
fly() { local lon="$1"; shift; local says=(); for t in "$@"; do says+=("say November Romeo Charlie $t"); done
  printf '%s\n' "set navlog_clear 1" "set cifp_dir $CIFP" \
  "set navlog_fix GERSA 47.0394 8.5321 19000 CRZ 0" "set navlog_fix KELIP 46.9562 8.7617 19000 CRZ 0" \
  "set navlog_fix SOPER 46.8894 8.9444 19000 CRZ 0" "set navlog_fix PELAD 46.5989 9.7258 10700 DSC 0" \
  "set dest LSZS" "set cruise 19000" "set runway 21" "set lat 47.0394" "set lon $lon" \
  "set alt 17000" "set pa 17000" "set agl 12000" "set on_ground 0" "set gs 260" "set vs 0" "set heading 95" \
  "set com 119.175" "set freq_type UNKNOWN" "jump enroute 17000" "poll 1" "${says[@]}" "poll 1" "state" quit |
  timeout 30 "$REPL" 2>/dev/null; }
check() { if grep -qiE "$2" <<<"$3"; then r=1; else r=0; fi
  if [ "$r" = "$4" ]; then echo "  PASS  $1"; else echo "  FAIL  $1"; grep -iE "ATC|IN FORCE|STEER" <<<"$3" | sed 's/^/        /'; fails=1; fi; }
check "direct granted" "charlie, proceed direct SOPER\." "$(fly 7.5 "request direct SOPER if possible")" 1
check "direct followed" "STEER : SOPER" "$(fly 7.5 "request direct SOPER if possible")" 1
check "direct off the route refused" "unable direct, point not on your route" "$(fly 7.5 "request direct RONAG")" 1
out="$(fly 7.5 "request flight level 190" "flight level 190")"
check "climb granted" "climb flight level 190" "$out" 1
check "its readback draws no reply" "say again|garbled|negative" "$out" 0
check "above the filed level granted" "climb flight level 210" "$(fly 7.5 "request climb flight level two one zero")" 1
check "a VFR level refused" "unable flight level 195" "$(fly 7.5 "request flight level 195")" 1
check "below the terrain refused" "unable flight level 90 due terrain, alternative is flight level [0-9]+, advise" "$(fly 7.5 "request flight level 90")" 1
check "request higher still works" "climb flight level 190" "$(fly 7.5 "request higher")" 1
out="$(fly 7.5 "request flight level 190" "request direct SOPER")"
check "too early for the descent: a time is given" "maintain flight level [0-9]+, expect descent at (zero|one|two)" "$(fly 7.5 "request descent")" 1
out="$(fly 7.5 "request flight level 190" "request direct SOPER" "proceed direct SOPER")"
check "direct readback accepted" "say again|garbled|negative" "$out" 0
check "a request during a pending readback is heard" "direct SOPER\." "$out" 1
check "direct spelled out granted" "proceed direct SOPER" "$(fly 7.5 "request direct to Sierra Oscar Papa Echo Romeo")" 1
out="$(fly 7.5 "request direct to Bellatrix" "Sierra Oscar Papa Echo Romeo")"
check "an unheard point is asked again" "say again requested point" "$out" 1
check "and the answer to it is granted" "proceed direct SOPER" "$out" 1
out="$(fly 7.5 "Direct to Papa Echo Lima Alpha Delta")"
check "spelled direct without the word request" "(proceed|unable) direct PELAD" "$out" 1
out="$(fly 7.5 "request direct SOPER" "Direct Sierra Oscar Papa Echo Romeo" "Direct Sierra Oscar Papa Echo Romeo")"
check "a spelled readback is only a readback" "say again|garbled|negative" "$out" 0
check "and is not taken for a new request" "2" "$(grep -c "proceed direct SOPER" <<<"$out")" 0
exit $fails
