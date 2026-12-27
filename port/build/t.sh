#!/bin/sh
# t.sh "<script>" [secs]: run on arm64 without rebuilding; shots become PNG
cd "$(dirname "$0")"; O=../out/run-arm64; rm -f $O/*.bmp $O/*.png $O/core; [ -n "$KEEP" ] || rm -rf $O/save
sh play.sh arm64 "$1" ${2:-50}; cd $O; for f in *.bmp; do [ -e "$f" ] && sips -s format png "$f" --out "${f%.bmp}.png" >/dev/null 2>&1; done; true
