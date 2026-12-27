#!/bin/sh
# PokeRogue for the Miyoo Mini Plus. Saves are in ./save, the log of the last run in ./data/console.log
DIR=$(cd "$(dirname "$0")" && pwd)
cd "$DIR" || exit 1
mkdir -p data save
[ -f data/console.log ] && mv -f data/console.log data/console.old.log
export HOME="$DIR"
# sound goes through the OS's audioserver when there is one
unset LD_PRELOAD
if pgrep audioserver > /dev/null 2>&1; then
    for P in /mnt/SDCARD/miyoo/lib/libpadsp.so /customer/lib/libpadsp.so; do
        if [ -f "$P" ]; then export LD_PRELOAD="$P"; break; fi
    done
fi
export SDL_AUDIODRIVER=dsp
export LD_LIBRARY_PATH="/mnt/SDCARD/miyoo/lib:/customer/lib:/config/lib:$LD_LIBRARY_PATH"
# both cores, full clock
{ echo performance > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor; } 2>/dev/null
C=/sys/devices/system/cpu/cpu1/online
[ -f "$C" ] && [ "$(cat "$C" 2>/dev/null)" = 0 ] && { echo 1 > "$C"; } 2>/dev/null
{ date; cat /sys/devices/system/cpu/online; free; } > data/console.log 2>&1
sh ./register.sh >> data/console.log 2>&1 # Ports entry and Game Switcher
# opened from the Game Switcher: back into the last run, without the title menu
[ "$(cat /tmp/prev_state 2>/dev/null)" = switcher ] && export PKR_RESUME=1
export PKR_PERF=1 # a line of timings every 5 seconds in the log
exec ./pokerogue --dir "$DIR" game.qbc >> data/console.log 2>&1
