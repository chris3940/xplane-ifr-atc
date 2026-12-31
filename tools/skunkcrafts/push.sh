#!/bin/bash
# Sends a release tree to the SkunkCrafts depot. [C. P. Potter]
#   push.sh TREE release|beta          shows what would be sent
#   push.sh TREE release|beta --go     sends it
# TREE = the plugin folder of the release ZIP, control files included.
# No key here: rclone remote "scw". Order: locked cfg, files, lists, final cfg.
set -euo pipefail
T="${1:?tree}"; C="${2:?release or beta}"; GO="${3:-}"
case "$C" in release|beta) ;; *) echo "release or beta"; exit 1;; esac
CFG="$T/skunkcrafts_updater.cfg"; D="scw:xplane-ifr-atc/$C"
for l in 'disabled|false' 'locked|false' \
         'module|https://xplane-ifr-atc.s3.fr-par.scw.cloud/release/'; do
  grep -qxF "$l" "$CFG" || { echo "cfg: missing $l"; exit 1; }
done
if [ "$C" = release ] && grep -qE '^version\|.*(alpha|beta|rc|dev)' "$CFG"; then
  echo "a test version does not go to release"; exit 1; fi
for n in whitelist sizeslist oncelist blacklist; do
  [ -f "$T/skunkcrafts_updater_$n.txt" ] || { echo "missing $n"; exit 1; }; done
for p in lin_x64 win_x64 mac_x64; do
  [ -f "$T/$p/xplane_ifr_atc.xpl" ] || echo "WARNING: no $p plugin in this tree"; done
echo "$(grep '^version' "$CFG") -> $D, $(wc -l < "$T/skunkcrafts_updater_whitelist.txt") files"
[ "$GO" = --go ] || { echo "nothing sent (add --go)"; exit 0; }
F="--s3-acl public-read --s3-storage-class ONEZONE_IA --s3-no-check-bucket --checksum --retries 5"
L="$(mktemp)"; trap 'rm -f "$L"' EXIT
sed 's/^locked|false$/locked|true/' "$CFG" > "$L"
rclone copyto $F "$L" "$D/skunkcrafts_updater.cfg"
rclone copy $F --copy-links --exclude 'skunkcrafts_updater*' "$T" "$D"
rclone check --one-way --copy-links --exclude 'skunkcrafts_updater*' "$T" "$D"
rclone copy $F --include 'skunkcrafts_updater_*.txt' "$T" "$D"
rclone copyto $F "$CFG" "$D/skunkcrafts_updater.cfg"
echo "published"
