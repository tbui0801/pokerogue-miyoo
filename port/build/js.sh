#!/bin/sh
# rebuild the game bundle; on failure prints why and leaves no stale bundle behind
cd "$(dirname "$0")/.." && rm -f out/game.js
if ! node build/bundle.mjs js/entry-game.js out/game.js lite > out/js.log 2>&1; then grep -a -v '^    at' out/js.log | head -40; echo BUILD FAILED; exit 1; fi
grep -a -iE -A4 'unresolved|not exported|MISSING_EXPORT|IMPORT_IS_UNDEFINED' out/js.log | head -20; true
