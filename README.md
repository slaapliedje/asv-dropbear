# Dropbear for Atari System V

[Dropbear](https://matt.ucc.asn.au/dropbear/dropbear.html) 2026.94, the
SSH server and client, built as static AMIX programs. On Atari System V
they run through sp1's amx module; sp1's builder installs them with its
`ssh` feature (inetd on port 22, an Ed25519 host key).

    ./fetch.sh            # upstream/dropbear-2026.94, patched
    ./build.sh            # build/sysv4: dropbear dropbearkey dbclient scp

Needs Manx (`~/dev/manx`, built with `make TARGET=sysv4`) for its SVR4
toolchain wrappers, runtime and resolver, and AMIX's sysroot
(`~/dev/asv/amix/sysroot`).

## What is different here

- **Algorithms** (`asv/localoptions.h`): key exchange `curve25519-sha256`
  only, host key Ed25519 only, ChaCha20-Poly1305 then AES-CTR. A 32 MHz
  68030 does those in a second or two; the post-quantum hybrids, the
  2048-bit DH group and the NIST curves would take far longer. Current
  OpenSSH clients fall back to curve25519 by themselves.
- **No /dev/urandom on ASV.** `DROPBEAR_URANDOM_DEV` is
  `/etc/opt/dropbear/random-seed`: Dropbear reads 32 bytes from it at start
  and writes fresh output back (dbrandom.c's `write_urandom`), so each
  connection carries the pool forward. The host key, the pid and the
  clock are mixed in as well. The first seed is made on the PC for each
  image (never share one between machines). A kernel random device in
  sp1 would be better.
- **The time zone reaches every session** (svr-chansession.c): `TZ` from
  `/etc/TIMEZONE`, else from Dropbear's own environment, is set for the
  shell or command, as OpenSSH hands `TZ` on. Without it only a login
  shell had the zone (from `/etc/profile`), and `ssh host date` printed
  GMT. The file comes first because the copy init hands to inetd stops at
  the `;` of a zone rule.
- **Where it lives** (the System V ABI's places for an add-on package):
  the programs in `/opt/dropbear/bin`, the host key, seed and pid file in
  `/etc/opt/dropbear`. A remote command's PATH has `/opt/sp1/bin`, where
  sp1's patcher links `scp` and `rsync`.
- **No privilege separation** (SVR4 has no `setresuid`), so no Unix-socket
  or agent forwarding either; TCP forwarding works.
- **No login records.** AMIX's libc would write its 36-byte `utmp`
  records into ASV's 40-byte ones; `who` does not show SSH logins yet.
- **SVR4.0 gaps** (`asv/compat.[ch]`, from asv-ircii): the getaddrinfo
  family over Manx's resolver, `strcasecmp`, `nanosleep`, `fnmatch`,
  `vasprintf`, `utimes`, POSIX types and socket prototypes.
- **`dropbear-asv.patch`**: scp links `$(LIBS)`, and its bandwidth limit
  is integer arithmetic (no floating point in AMIX's libgcc).

- **ptys, SVR4.0 style** (`ASV_SVR40_PTY`): a session leader that pushes
  `ldterm` onto a terminal gets it as its controlling tty even with
  `O_NOCTTY`, and Dropbear's server process is one, so the shell could not
  take it (`open /dev/tty failed ... No such device or address`). A child
  that leads no session does the pushes. SVR4.0's pty master takes no
  termios or window ioctls, so the client's modes and window size go
  through the slave (reopened by name for a later resize).
- **crypt68k** (`ASV_C68K`, `asv/c68k_glue.c`, from Manx's
  `third_party/crypt68k`): X25519 is crypt68k's, on its 68030 `mulu.l`
  field code instead of TweetNaCl's 256 64-bit products through libgcc.
- **Ed25519 on the same field** (`asv/c68k_ed25519.c`): the base point's
  multiples (signing, making a key, X25519's public value) come from a
  table of 32 x 8 points in 64 additions, entries picked by masks, no
  branch on the scalar; verifying is one pass of 253 doublings over both
  scalars in sliding-window form (variable time: its inputs are public).
  Formulas and table layout are SUPERCOP ref10's (public domain); the
  tables are made by `tools/gen_ed25519_tables.py` from the curve's
  definition. TweetNaCl's hashing and its arithmetic mod the group order
  stay.
- **snprintf with `ll`** (`asv/snprintf.c`, Manx's with `ll` added): scp's
  file header is `C%04o %lld %s`, and without `ll` the source side
  crashed.

## Speed

A login with an Ed25519 key, connect to authenticated:

| | Hatari, guest clock | a real TT030 (32 MHz) |
|---|---|---|
| TweetNaCl alone | ~93 s | |
| crypt68k's field under TweetNaCl's points | ~25 s | 11.5 s |
| with `asv/c68k_ed25519.c` | | 2.9 s |

On the TT the 11.5 s were 4.4 s of key exchange (two X25519 and the host
key's signature) and about 6 s checking the client's key; they are now
about 1.4 s and under 1 s. What is left of the key exchange is mostly
the one X25519 with the client's value, 255 ladder steps.

## Not working yet

- `scp` without `-O`: current OpenSSH speaks SFTP for scp, and there is
  no sftp-server on ASV. `scp -O` works.
- `dbclient` on ASV: "exited: Interrupted" (an EINTR it does not retry;
  SVR4's signal() does not restart system calls).
- Password logins: not tried yet (the test image's root has no password,
  which Dropbear refuses).

The 68030's `mulu` takes longer when an operand's low bit is set
(crypt68k's measurement), so any signing on this CPU leaks a little
timing; that applies to the host key's Ed25519 signatures as well.

## Licence

Dropbear is Matt Johnston's, with parts from others; its licence and
credits are in LICENSE.dropbear (MIT-style). dropbear-asv.patch changes
Dropbear's own files and falls under the same terms, as do the build
scripts and asv/localoptions.h. asv/compat.[ch] and asv/fnmatch.h are
MIT-style too.

asv/snprintf.c is Manx's (GPL version 2), and build.sh links Manx's
resolver and SVR4 runtime objects into the programs, so the built
binaries are covered by the GPL version 2 as well. asv/c68k_glue.c
includes crypt68k (MIT).
