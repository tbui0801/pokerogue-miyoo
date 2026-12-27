#!/bin/sh
# builds the test host for arm64 (fast) and 32-bit ARM (qemu)
cd "$(dirname "$0")/../.." && docker run --rm -v "$PWD":/w -w /w pkr-armhf sh -c '
Q=upstream/pokerogue-vita/runtime/third_party/quickjs; A=port/host/audio_stub.c; [ -f port/host/audio.c ] && A=port/host/audio.c
build() { O=port/out/obj-$2; mkdir -p $O; for f in quickjs libregexp libunicode dtoa; do [ $O/$f.o -nt $Q/$f.c ] || $1 -O2 -w -D_GNU_SOURCE -DQUICKJS_NG_BUILD -I$Q -c $Q/$f.c -o $O/$f.o & done; wait; $1 -O2 -g -w -D_GNU_SOURCE -I$Q port/host/main.c port/host/pak.c port/host/onion.c port/host/gfx.c $A port/host/plat_test.c $O/*.o -static -lm -lpthread -o port/out/pokerogue-$2; $1 -O2 -w -D_GNU_SOURCE port/host/audio_test.c port/host/audio.c port/host/pak.c -static -lm -lpthread -o port/out/audiotest-$2; }
build gcc arm64 & build "arm-linux-gnueabihf-gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4" armhf & wait'
