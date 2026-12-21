/*
 * localoptions.h - Dropbear's build options for Atari System V (a static
 * AMIX program run through sp1's amx module, on a 32 MHz 68030).
 * build.sh copies it into the build directory, where Dropbear looks.
 */

/* what AMIX's libc lacks or leaves undeclared: socket prototypes, the
 * getaddrinfo family over Manx's resolver (compat.c) */
#include "compat.h"

/* --- the algorithms: what a 68030 can do in a few seconds ---
 * Key exchange: X25519 only (about 1.2 s). The post-quantum hybrids and
 * the 2048-bit Diffie-Hellman group are far slower here; ECDH on the NIST
 * curves is libtomcrypt's generic code. A current OpenSSH falls back to
 * curve25519-sha256 by itself. */
#define DROPBEAR_CURVE25519 1
#define DROPBEAR_SNTRUP761 0
#define DROPBEAR_MLKEM768 0
#define DROPBEAR_ECDH 0
#define DROPBEAR_DH_GROUP14_SHA256 0
#define DROPBEAR_DH_GROUP14_SHA1 0
#define DROPBEAR_DH_GROUP16 0

/* Host key: Ed25519 (one signature a connection). RSA and ECDSA stay so
 * a client may log in with such a key (a check, which is cheap enough),
 * but no host key of theirs is made or offered. */
#define DROPBEAR_ED25519 1
#define DROPBEAR_RSA 1
#define DROPBEAR_ECDSA 1
#define DROPBEAR_DSS 0
#define DROPBEAR_SK_KEYS 0

/* Ciphers: ChaCha20-Poly1305 first, AES-CTR for clients without it */
#define DROPBEAR_CHACHA20POLY1305 1
#define DROPBEAR_AES128 1
#define DROPBEAR_AES256 1
#define DROPBEAR_3DES 0

/* --- the system ---
 * No /dev/urandom on ASV: the "random device" is a seed file, read at
 * start and rewritten with fresh output afterwards (dbrandom.c's
 * write_urandom), so each connection carries the pool forward. The
 * host's private key is mixed in too. dropbear-seed makes the first one.
 */
#define DROPBEAR_URANDOM_DEV "/etc/opt/dropbear/random-seed"

/* SVR4 has no setresgid/setresuid; run from inetd, as root until login */
#define DROPBEAR_SVR_DROP_PRIVS 0
/* (re-exec needs fexecve and /proc/self) */
#define DROPBEAR_REEXEC 0

#define DROPBEAR_SFTPSERVER 0
#define DROPBEAR_X11FWD 0

/* the System V ABI's places for an add-on package: programs in
 * /opt/dropbear/bin, what the machine keeps for it in /etc/opt/dropbear.
 * /opt/sp1/bin, where sp1 links every package's programs, is on the PATH
 * a command gets (scp, rsync over ssh) */
#define DSS_PRIV_FILENAME "/etc/opt/dropbear/dropbear_dss_host_key"
#define RSA_PRIV_FILENAME "/etc/opt/dropbear/dropbear_rsa_host_key"
#define ECDSA_PRIV_FILENAME "/etc/opt/dropbear/dropbear_ecdsa_host_key"
#define ED25519_PRIV_FILENAME "/etc/opt/dropbear/dropbear_ed25519_host_key"
#define DROPBEAR_PIDFILE "/etc/opt/dropbear/dropbear.pid"
#define DROPBEAR_PATH_SSH_PROGRAM "/opt/dropbear/bin/dbclient"
#define DEFAULT_PATH "/usr/bin:/usr/ccs/bin:/opt/sp1/bin:/usr/local/bin"
#define DEFAULT_ROOT_PATH "/sbin:/usr/sbin:/usr/bin:/usr/ccs/bin:/etc:/opt/sp1/bin:/usr/local/bin"

/* forwarding a Unix-domain socket needs the privilege drop above; agent
 * forwarding makes one as the user. TCP forwarding stays. */
#define DROPBEAR_SVR_LOCALSTREAMFWD 0
#define DROPBEAR_SVR_REMOTESTREAMFWD 0
#define DROPBEAR_SVR_AGENTFWD 0

/* ptys the SVR4 way: /dev/ptmx, grantpt/unlockpt/ptsname, then ptem and
 * ldterm pushed (configure cannot look for /dev/ptmx when cross-compiling) */
#define USE_DEV_PTMX 1

/* SVR4.0 ptys: the modules pushed by a child that leads no session, termios
 * and window size through the slave (sshpty.c, svr-chansession.c; see
 * dropbear-asv.patch) */
#define ASV_SVR40_PTY 1

/* crypt68k (Manx's third_party/crypt68k): X25519 whole, and Ed25519's field
 * multiplications, with the 68030's mulu.l (asv/c68k_glue.c) */
#define ASV_C68K 1
