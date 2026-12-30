#!/bin/bash
# Builds and runs the test on the Apple TV, after build.sh, with the Apple TV set to Italian.
A=${ADDON:-/var/root/restoration/work/addon}; cd $A/test || exit 1
TOOLS=${TOOLS:-/var/root/restoration/work/toolchain}
export DYLD_LIBRARY_PATH=$TOOLS/usr/lib PATH=$TOOLS/usr/bin:$PATH
G=$TOOLS/usr/lib/gcc/arm-apple-darwin9/4.2.1/libgcc.a; AS="$TOOLS/usr/libexec/gcc/darwin/arm/as -arch armv6"
LIB="ld -dylib -arch armv6 -flat_namespace -undefined suppress"
set -e
printf 'void objc_msgSend(void){}\n' > libobjc-stub.c
for n in libsystem-stub libobjc-stub test; do gcc -I$A -O1 -fno-common -fno-builtin -w -S $n.c -o $n.s; $AS $n.s -o $n.o; done
$LIB -dylib_install_name /usr/lib/libSystem.B.dylib $TOOLS/usr/lib/dylib1.o libsystem-stub.o -o libSystem.dylib
$LIB -dylib_install_name /usr/lib/libobjc.A.dylib $TOOLS/usr/lib/dylib1.o libobjc-stub.o -o libobjc.dylib
ld -execute -arch armv6 -dynamic -flat_namespace -undefined suppress $TOOLS/usr/lib/crt1.o test.o libSystem.dylib libobjc.dylib $G -o test
unset DYLD_LIBRARY_PATH; /usr/bin/ldid -S test; set +e
# As the user the app runs as; in /tmp because that user cannot read root's folders.
mkdir -p /tmp/latv && cp test $A/YouTubeItalian.dylib /tmp/latv/ && chmod -R a+rx /tmp/latv
su mobile -c '/tmp/latv/test /tmp/latv/YouTubeItalian.dylib'; R=$?
rm -rf /tmp/latv; echo "test exit $R"; exit $R
