#!/bin/sh
# play.sh <arm64|armhf> "<test script>" [seconds]: unattended run; shots land in out/run-<arch>/
cd "$(dirname "$0")/../.." ; D=port/out/run-$1; mkdir -p $D; [ -e $D/assets.pak ] || ln -s ../assets.pak $D/assets.pak
Q=; [ "$1" = armhf ] && Q="qemu-arm -cpu cortex-a7"
docker run --rm -v "$PWD":/w -w /w/$D -e PKR_TEST="$2" -e PKR_FAST="${PKR_FAST-33}" ${PKR_PERF:+-e PKR_PERF=1} pkr-armhf timeout ${3:-50} $Q ../pokerogue-$1 --dir . ${CODE:-../game.js} 2>&1 | cut -c1-600 | head -${LINES_MAX:-80}
