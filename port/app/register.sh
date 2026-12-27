#!/bin/sh
# Onion's Game Switcher lists recently played games, not apps: this gives PokeRogue an entry in Ports
# and puts it first in the recent games. Run by launch.sh at every start; does nothing on other systems.
SD=/mnt/SDCARD
[ -x $SD/.tmp_update/bin/gameSwitcher ] || exit 0
PORT=$SD/Roms/PORTS/Shortcuts/PokeRogue.port
IMG=$SD/Roms/PORTS/Imgs/PokeRogue.png
mkdir -p $SD/Roms/PORTS/Shortcuts $SD/Roms/PORTS/Imgs
cmp -s PokeRogue.port $PORT || { cp PokeRogue.port $PORT && chmod +x $PORT && rm -f $SD/Roms/PORTS/Shortcuts/Shortcuts_cache6.db; } # Onion rebuilds its list
[ -f $IMG ] || cp cover.png $IMG

L=$SD/Roms/recentlist-hidden.json
[ -f $L ] || L=$SD/Roms/recentlist.json
head -n 1 $L 2>/dev/null | grep -q '/PokeRogue\.port"' && exit 0
E=$(grep -m 1 '/PokeRogue\.port"' $L 2>/dev/null)
[ -n "$E" ] || E="{\"label\":\"PokeRogue\",\"launch\":\"$SD/App/PokeRogue/launch.sh\",\"type\":5,\"rompath\":\"$SD/App/PokeRogue/../../Roms/PORTS/Shortcuts/PokeRogue.port\",\"imgpath\":\"$IMG\"}"
# the new list replaces the old one only once it is complete
{ printf '%s\n' "$E"; [ ! -f $L ] || grep -v '/PokeRogue\.port"' $L; } > $L.pkr
[ "$(grep -vc '/PokeRogue\.port"' $L.pkr)" = "$(grep -vc '/PokeRogue\.port"' $L 2>/dev/null || true)" ] || [ ! -f $L ] || { rm -f $L.pkr; exit 1; }
sync; mv -f $L.pkr $L
