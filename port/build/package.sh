#!/bin/sh
# package.sh: out/App/PokeRogue = the folder that goes to App/ on the SD card
cd "$(dirname "$0")/.." && A=out/App/PokeRogue && mkdir -p $A && cp out/miyoo/pokerogue out/game.qbc $A/ && { [ -e $A/assets.pak ] && [ ! out/assets.pak -nt $A/assets.pak ] || cp -c out/assets.pak $A/assets.pak; } && sips -Z 74 ../upstream/offline-game/x/logo128.png --out app/icon.png >/dev/null && sips -Z 240 ../upstream/offline-game/x/logo512.png --out app/cover.png >/dev/null && sips -p 360 256 app/cover.png >/dev/null && cp app/* $A/ && chmod +x $A/*.sh $A/PokeRogue.port $A/pokerogue && ls -la $A
