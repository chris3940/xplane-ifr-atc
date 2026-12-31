#!/bin/sh
# RmlUi and FreeType, at fixed versions, into vendor/ui (not versioned).
set -e
D="$(cd "$(dirname "$0")/.." && pwd)/vendor/ui"
mkdir -p "$D"
cd "$D"
[ -d RmlUi ] || git -c advice.detachedHead=false clone -q --depth 1 -b 6.3 https://github.com/mikke89/RmlUi.git RmlUi
[ -d freetype ] || git -c advice.detachedHead=false clone -q --depth 1 -b VER-2-15-0 https://github.com/freetype/freetype.git freetype
