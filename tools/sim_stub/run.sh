#!/usr/bin/env bash
# run.sh <X-Plane root> [SimBrief json] -- the newest package in dist/, run by
# sim_stub.cpp. Its own HOME: no key, no setting of the user is touched.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$1 plan=${2:-}
out=$PWD/build/sim-check
rm -rf "$out"
mkdir -p "$out"/{root,pictures,home,stub}
tar -xzf "$(ls -t dist/*.tar.gz | head -1)" -C "$out"
xpl=$(find "$out" -name 'xplane_ifr_atc.xpl')
defs=(-DLIN=1 -DIBM=0 -DAPL=0)
for v in 200 210 300 301 303 400 410 411 420 430; do defs+=("-DXPLM$v"); done
g++ -std=c++17 -O1 -w "${defs[@]}" -Isdk/XPLM -Isdk -rdynamic \
  tools/sim_stub/sim_stub.cpp -o "$out/stub/sim_stub" -lGL -lX11 -ldl -lpthread
gcc -shared -Wl,-soname,XPLM_64.so -o "$out/stub/XPLM_64.so" -x c /dev/null
for d in "Custom Data" "Custom Scenery" "Resources"; do
  [ -e "$root/$d" ] && ln -s "$root/$d" "$out/root/"
done
HOME=$out/home LD_LIBRARY_PATH=$out/stub:$(dirname "$xpl") \
  timeout 100 "$out/stub/sim_stub" "$xpl" "$out/root/" "$out/pictures" ${plan:+"$plan"}
