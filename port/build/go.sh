#!/bin/sh
# go.sh "<test script>" [secs]: rebuild everything, run on arm64, turn new shots into PNG
cd "$(dirname "$0")"; rm -f ../out/run-arm64/*.bmp ../out/run-arm64/*.png ../out/run-arm64/core
sh js.sh || exit 1; sh host.sh; sh play.sh arm64 "$1" ${2:-50}
cd ../out/run-arm64; for f in *.bmp; do [ -e "$f" ] && sips -s format png "$f" --out "${f%.bmp}.png" >/dev/null 2>&1; done; ls *.png 2>/dev/null
