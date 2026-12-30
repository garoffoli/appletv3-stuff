#!/bin/bash
# Builds latvshare on the Apple TV: share.c and libsmb2 6.0.0 (github.com/sahlberg/libsmb2, tag v6.0.0, tar.gz SHA256
# c65a7a2b7a6e967a4fd5b6168fca4f1f7d0362a3510767700609c770e3ead1e8), unpacked as ./libsmb2-6.0.0. Tools as in ../youtube-addon/build.sh.
# Needs ../addon/test/libSystem.dylib, a list of the system library's names for the linker.
TOOLS=${TOOLS:-/var/root/restoration/work/toolchain}; SYSTEM=${SYSTEM:-/var/root/restoration/work/addon/test/libSystem.dylib}
export PATH=$TOOLS/usr/bin:$PATH DYLD_LIBRARY_PATH=$TOOLS/usr/lib
L=libsmb2-6.0.0
# <stdlib.h> and the like all lead to darwin.h
mkdir -p inc/sys inc/netinet inc/arpa inc/libkern inc/machine o
for h in stdlib stdint string strings errno time stdio unistd ctype fcntl netdb poll alloca inttypes assert pthread signal limits \
  sys/time sys/types sys/unistd sys/stat sys/socket sys/uio sys/_iovec sys/fcntl sys/poll sys/errno sys/ioctl netinet/in netinet/tcp arpa/inet libkern/OSByteOrder machine/endian; do
  echo '#include "darwin.h"' > inc/$h.h
done
: > inc/config.h
D="-DHAVE_CONFIG_H -DHAVE_SOCKADDR_LEN -DHAVE_SOCKADDR_STORAGE -DHAVE_ADDRINFO -DHAVE_LINGER"
for h in ARPA_INET FCNTL INTTYPES NETDB NETINET_IN NETINET_TCP POLL STDINT STDIO STDLIB STRINGS STRING SYS_IOCTL SYS_POLL SYS_SOCKET SYS_STAT SYS_TYPES SYS_UIO SYS_TIME TIME UNISTD ERRNO SYS_ERRNO SYS_FCNTL SYS_UNISTD; do D="$D -DHAVE_${h}_H"; done
export D L TOOLS
one() {
  n=$(basename $1 .c); [ o/$n.o -nt $1 ] && return 0
  gcc -std=gnu99 -O2 -fno-strict-aliasing -fno-common -fno-builtin -w $D -D__APPLE__ -Iinc -Iinclude -I$L/include -I$L/include/smb2 -I$L/lib -S $1 -o o/$n.s 2> o/$n.err &&
  $TOOLS/usr/libexec/gcc/darwin/arm/as -arch armv6 o/$n.s -o o/$n.o 2>> o/$n.err || { echo "FAILED $n"; grep -E "error|rror:" o/$n.err | head -4; }
  rm -f o/$n.s
}
export -f one
# the 64-bit fields of a DCE/RPC message can lie anywhere: ARM stops on such a read unless told
grep -q packed64 $L/lib/dcerpc.c || sed -i -e 's/\*(uint64_t \*)(iov->buf + \*offset)/((packed64 *)(iov->buf + *offset))->v/g' -e '0,/^#include "smb2.h"/s//typedef struct { uint64_t v; } __attribute__((packed)) packed64;\n#include "smb2.h"/' $L/lib/dcerpc.c
# gcc 4.2 does not take the same typedef twice (t_socket is in darwin.h)
sed -i -e 's/^typedef int t_socket;//' $L/lib/compat.h $L/include/smb2/libsmb2.h
sed -i -e 's/^typedef uint32_t UWORD32;//' $L/lib/hmac-md5.h; grep -q 'md5.h' $L/lib/hmac-md5.h || sed -i -e '0,/^#define/s//#include "md5.h"\n#define/' $L/lib/hmac-md5.h
rm -f latvshare
ls $L/lib/*.c share.c | grep -v krb5-wrapper | xargs -n 1 -P 2 bash -c 'one $0' | tee o/failed; [ -s o/failed ] && exit 1
ld -execute -arch armv6 -dynamic -flat_namespace -undefined suppress $TOOLS/usr/lib/crt1.o o/*.o $SYSTEM $TOOLS/usr/lib/gcc/arm-apple-darwin9/4.2.1/libgcc.a -o latvshare &&
( unset DYLD_LIBRARY_PATH; /usr/bin/ldid -S latvshare; ls -la latvshare )
