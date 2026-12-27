#!/bin/sh
# par.sh <secs> "<script>"...: runs several scripts at once, each with its own save folder; logs in out/par<N>.log
cd "$(dirname "$0")/../.."; T=$1; shift; N=0; for S in "$@"; do N=$((N+1)); docker run --rm -e PKR_TEST="$S" -e PKR_FAST=33 ${PKR_PERF:+-e PKR_PERF=1} -v "$PWD":/w -w /tmp pkr-armhf sh -c "ln -s /w/port/out/assets.pak .; timeout $T /w/port/out/pokerogue-arm64 --dir . /w/port/out/game.js; echo exit \$?; mkdir -p /w/port/out/par$N; rm -f /w/port/out/par$N/*; cp *.bmp /w/port/out/par$N/ 2>/dev/null" > port/out/par$N.log 2>&1 & done; wait
