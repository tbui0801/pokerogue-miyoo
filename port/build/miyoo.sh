#!/bin/sh
# cross-builds out/miyoo/pokerogue for the device (SDL 1.2, glibc 2.28)
cd "$(dirname "$0")/../.." && mkdir -p port/out/miyoo/obj && docker run --rm --platform linux/amd64 -v "$PWD":/w -w /w ${MIYOO_IMAGE:-pkr-miyoo} sh -c '
CC="/opt/miyoomini-toolchain/bin/arm-linux-gnueabihf-gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -w -D_GNU_SOURCE"; Q=upstream/pokerogue-vita/runtime/third_party/quickjs; O=port/out/miyoo/obj
for f in quickjs libregexp libunicode dtoa; do [ $O/$f.o -nt $Q/$f.c ] || $CC -O2 -fno-math-errno -DQUICKJS_NG_BUILD -I$Q -c $Q/$f.c -o $O/$f.o || touch $O/fail & done
for f in main pak audio onion plat_miyoo; do $CC -O2 -g1 -I$Q -c port/host/$f.c -o $O/$f.o || touch $O/fail & done; $CC -O3 -ffast-math -g1 -c port/host/gfx.c -o $O/gfx.o || touch $O/fail & wait
[ -e $O/fail ] && { rm $O/fail; echo FAILED; exit 1; }; $CC -rdynamic $O/*.o -lSDL -lm -lpthread -ldl -o port/out/miyoo/pokerogue'; ls -la port/out/miyoo/pokerogue
