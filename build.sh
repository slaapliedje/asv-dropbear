#!/bin/bash
# build.sh [sysv4] - Dropbear as a static AMIX program for Atari System V
# (it runs through sp1's amx module). Needs ./fetch.sh run first, and Manx
# built for sysv4 (make -C $MANX TARGET=sysv4): its toolchain wrappers, its
# SVR4 runtime and its resolver are used from there.
#   MANX          the Manx tree (default ~/dev/manx)
#   AMIX_SYSROOT  AMIX's headers and libraries (default ~/dev/asv/amix/sysroot)
set -e
here=$(cd "$(dirname "$0")" && pwd)
T=${1:-sysv4}
V=2026.94
: "${MANX:=$HOME/dev/manx}"
export MANX AMIX_SYSROOT="${AMIX_SYSROOT:-$HOME/dev/asv/amix/sysroot}"
U=$here/upstream/dropbear-$V
B=$here/build/$T
MB=$MANX/build/$T
[ -d "$U" ] || { echo "run ./fetch.sh first" >&2; exit 1; }
[ -f "$MB/os/sysv4/sysv_rt.o" ] || { echo "build Manx first: make -C $MANX TARGET=sysv4" >&2; exit 1; }

case $T in
sysv4) ;;
*) echo "build.sh [sysv4]" >&2; exit 1;;
esac

# the mint GCC defaults to C23 (f() means f(void)), hence -std=gnu11;
# -msoft-float because AMIX's libc returns doubles in d0/d1
CC="$MANX/toolchain/sysv4-cc"
CFLAGS="-O2 -m68030 -msoft-float -std=gnu11 -I$here/asv"
mkdir -p "$B"
"$CC" $CFLAGS -DMANX_SYSV4 -I$MANX/net -I$MANX/os -include compat.h -Wall -c "$here/asv/compat.c" -o "$B/compat.o"
# Manx's resolver and what it needs, as an archive so only those members
# are linked (its os/mem.o has an xmalloc, as scp has); our own snprintf
# (with ll) in place of Manx's
"$CC" $CFLAGS -Wall -c "$here/asv/snprintf.c" -o "$B/snprintf.o"
# crypt68k's field arithmetic for curve25519.c (ASV_C68K, asv/c68k_glue.c)
C68K=$MANX/third_party/crypt68k
"$CC" $CFLAGS -Wall -I"$C68K/src" -I"$C68K/include" -c "$here/asv/c68k_glue.c" -o "$B/c68k_glue.o"
"$CC" $CFLAGS -Wall -I"$C68K/src" -I"$C68K/include" -c "$C68K/src/fe_m68k.c" -o "$B/fe_m68k.o"
rm -f "$B/libmanxrt.a"
m68k-atari-mint-ar rcs "$B/libmanxrt.a" "$MB"/net/dns.o "$MB"/net/tcp.o \
	$(ls "$MB"/os/*.o "$MB"/os/sysv4/*.o | grep -v -e sysv_rt -e snprintf) "$B/snprintf.o"
LIBS="$B/compat.o $B/c68k_glue.o $B/fe_m68k.o $B/libmanxrt.a"

cd "$B"
cp "$here/asv/localoptions.h" .
# login records: AMIX's struct utmp is not ASV's (36 bytes against 40), so
# none through libc; see asv/README for how logins are recorded
[ -f Makefile ] || "$U/configure" --host=m68k-cbm-sysv4 --build="$(gcc -dumpmachine)" \
	--prefix=/usr/local --disable-zlib --disable-harden --disable-lastlog \
	--disable-utmp --disable-wtmp --disable-utmpx --disable-wtmpx \
	--disable-pututline --disable-pututxline \
	curl_cv_socklen_t_equiv=int ac_cv_func_getaddrinfo=yes ac_cv_func_freeaddrinfo=yes \
	ac_cv_func_getnameinfo=yes ac_cv_func_gai_strerror=yes ac_cv_have_struct_addrinfo=yes \
	CC="$here/tools/sysv4-gcc" CFLAGS="$CFLAGS" LIBS="$LIBS" > configure.log 2>&1 \
	|| { tail -30 configure.log; exit 1; }
make -j"$(nproc)" PROGRAMS="dropbear dropbearkey dbclient scp" > make.log 2>&1 \
	|| { grep -E 'error|Error|undefined' make.log | head -30; exit 1; }
ls -l dropbear dropbearkey dbclient scp
