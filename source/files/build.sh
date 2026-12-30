#!/bin/bash
# Builds latvfiles on the Apple TV, next to ../smb (whose darwin.h it uses). Tools as in ../youtube-addon/build.sh.
TOOLS=${TOOLS:-/var/root/restoration/work/toolchain}; SYSTEM=${SYSTEM:-/var/root/restoration/work/addon/test/libSystem.dylib}
export PATH=$TOOLS/usr/bin:$PATH DYLD_LIBRARY_PATH=$TOOLS/usr/lib
set -e
gcc $TRIAL -std=gnu99 -O2 -fno-strict-aliasing -fno-common -fno-builtin -Wall -Wno-unused -I../smb/include -S latvfiles.c -o latvfiles.s
$TOOLS/usr/libexec/gcc/darwin/arm/as -arch armv6 latvfiles.s -o latvfiles.o
ld -execute -arch armv6 -dynamic -flat_namespace -undefined suppress $TOOLS/usr/lib/crt1.o latvfiles.o $SYSTEM $TOOLS/usr/lib/gcc/arm-apple-darwin9/4.2.1/libgcc.a -o latvfiles
( unset DYLD_LIBRARY_PATH; /usr/bin/ldid -S latvfiles; ls -la latvfiles )
