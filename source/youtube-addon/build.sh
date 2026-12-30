#!/bin/bash
# Builds YouTubeHome.dylib and YouTubeItalian.dylib on the Apple TV, from the unpacked iphone-gcc, csu and odcctools
# packages of apt.saurik.com in $TOOLS (not installed: iphone-gcc needs a libgcc package that no longer exists).
TOOLS=${TOOLS:-/var/root/restoration/work/toolchain}
export PATH=$TOOLS/usr/bin:$PATH DYLD_LIBRARY_PATH=$TOOLS/usr/lib
set -e
for n in ${*:-YouTubeHome YouTubeItalian}; do
  gcc -O1 -fno-common -fno-builtin -Wall -S $n.c -o $n.s
  $TOOLS/usr/libexec/gcc/darwin/arm/as -arch armv6 $n.s -o $n.o
  ld -dylib -arch armv6 -flat_namespace -undefined suppress -bind_at_load \
    -dylib_install_name /Library/MobileSubstrate/DynamicLibraries/$n.dylib \
    $TOOLS/usr/lib/dylib1.o $n.o $TOOLS/usr/lib/gcc/arm-apple-darwin9/4.2.1/libgcc.a -o $n.dylib
  ( unset DYLD_LIBRARY_PATH; /usr/bin/ldid -S $n.dylib )
done
