#!/bin/bash
# Builds the app folder: port/out/App/PokeRogue (run setup.sh first)
set -euo pipefail
cd "$(dirname "$0")/port"; mkdir -p out
# these three don't depend on each other
sh build/js.sh & js=$!
sh build/host.sh & host=$!
sh build/miyoo.sh & miyoo=$!
wait $js; wait $host; wait $miyoo
[ -f out/assets.pak ] || { node build/pack.mjs ../upstream/offline-game/x ../upstream/offline-game/x/locales/en out/assets.tmp.pak; mv out/assets.tmp.pak out/assets.pak; }
docker run --rm -e STRIP=1 -v "$PWD/..":/w -w /w/port/out pkr-armhf qemu-arm -cpu cortex-a7 ./pokerogue-armhf --compile game.qbc game.js
sh build/package.sh
