#!/bin/bash
# Downloads everything the port is built from, at the versions it was made with, into upstream/. Safe to run again.
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p upstream; cd upstream
at() { # folder, repository, commit
  [ -d "$1/.git" ] || { git init -q "$1"; git -C "$1" remote add origin "$2"; }
  [ "$(git -C "$1" rev-parse -q --verify HEAD || true)" = "$3" ] || { git -C "$1" fetch -q --depth 1 origin "$3"; git -C "$1" checkout -q "$3"; }
}
at pokerogue https://github.com/pagefaultgames/pokerogue d6833a33d879065a199308f261ef56c43ac621b5
git -C pokerogue submodule update -q --init --depth 1 locales
at pokerogue-vita https://github.com/krappaU/pokerogue-vita dc8d2c48680e7503b41bcaaca1606a94ce7e4b2b
Q=pokerogue-vita/runtime/third_party/quickjs
if [ ! -e $Q/.patched ]; then
  rm -rf $Q; git clone -q --depth 1 -b v0.17.0 https://github.com/quickjs-ng/quickjs $Q
  for p in pokerogue-vita/runtime/patches/quickjs-*.patch; do patch -s -p1 -d $Q < "$p"; done
  touch $Q/.patched
fi
(cd pokerogue && npx -y pnpm@10.34.5 install --ignore-scripts)
Z=offline-game/game.zip; mkdir -p offline-game
[ -f $Z ] || curl -fL --retry 3 -o $Z https://github.com/Admiral-Billy/pokerogue/releases/download/release-6fa8382/game.zip
echo "58f30824fd58bc348438061887810182d99a18d2fbc98136b46f7df64753129c  $Z" | shasum -a 256 -c -
[ -d offline-game/x ] || { mkdir offline-game/x.tmp && unzip -q $Z -d offline-game/x.tmp && mv offline-game/x.tmp offline-game/x; }
cd ..; docker build -q -t pkr-armhf -f port/docker/armhf.Dockerfile port/docker; docker build -q --platform linux/amd64 -t pkr-miyoo -f port/docker/miyoo.Dockerfile port/docker
