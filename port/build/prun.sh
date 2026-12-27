#!/bin/sh
# prun.sh <name> "<script>" [VAR=value]: a run from the saved game in out/keep, profiled into out/prof-<name>.txt, log in out/p-<name>.txt, shots in out/prun
cd "$(dirname "$0")/.."; mkdir -p out/prun; docker run --rm ${3:+-e "$3"} -e PKR_PROF=/w/out/prof-$1.txt -e PKR_TEST="$2" -e PKR_FAST=33 -v "$PWD":/w -w /tmp pkr-armhf sh -c "ln -s /w/out/assets.pak .; cp -R /w/out/keep save; timeout ${SECS:-55} /w/out/pokerogue-arm64 --dir . /w/out/game.js 2>&1 | grep -v GHOST; for i in *.bmp; do [ -f \$i ] && cp \$i /w/out/prun/$1_\$i; done" | cut -c1-220 > out/p-$1.txt 2>&1
