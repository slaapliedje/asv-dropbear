#!/bin/bash
# fetch.sh - the upstream Dropbear release this port is made from, into
# upstream/, with the port's patch applied. The tarball's checksum is
# pinned (from matt.ucc.asn.au's SHA256SUM); it is not kept here.
set -e
here=$(cd "$(dirname "$0")" && pwd)
V=2026.94
SHA=e098034a843699200c8c977a991fff73159735bf795d5f72ef672c41a6b1ae81
mkdir -p "$here/upstream"; cd "$here/upstream"
if [ ! -d dropbear-$V ]; then
	[ -f dropbear-$V.tar.bz2 ] || curl -sfL -o dropbear-$V.tar.bz2 "https://matt.ucc.asn.au/dropbear/releases/dropbear-$V.tar.bz2"
	echo "$SHA  dropbear-$V.tar.bz2" | sha256sum -c - > /dev/null
	tar xjf dropbear-$V.tar.bz2
	( cd dropbear-$V && git init -q && git add -A && git -c user.name=asv -c user.email=asv@localhost commit -q -m "dropbear-$V pristine" )
	( cd dropbear-$V && git apply "$here/dropbear-asv.patch" )
fi
echo "upstream/dropbear-$V ready"
