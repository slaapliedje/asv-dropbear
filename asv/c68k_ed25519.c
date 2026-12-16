/*
 * c68k_ed25519.c - Ed25519's group arithmetic on crypt68k's field (8 words
 * of 32 bits, the 68030's mulu.l), for Dropbear's curve25519.c in place of
 * TweetNaCl's.  Included by c68k_glue.c after crypt68k's x25519.c, whose
 * static fe_ functions it uses.
 *
 * TweetNaCl multiplies a point by a scalar as 256 steps of two full
 * additions, and Dropbear's verify does that twice.  Here:
 *   - s B, the base point's multiple (signing, making a key, and X25519's
 *     public value): 64 additions from a table of 32 x 8 multiples of B
 *     and 4 doublings, the entries chosen by masks: no branch or address
 *     depends on the scalar;
 *   - h A + s B (verifying): one pass of 253 doublings with the two
 *     scalars in sliding-window form, about 90 additions.  This one's time
 *     depends on its inputs, which are all public.
 * The formulas and the layout of the tables are those of the reference
 * implementation (SUPERCOP ref10: Bernstein, Duif, Lange, Schwabe, Yang;
 * public domain); the tables themselves are made by
 * tools/gen_ed25519_tables.py from the curve's definition.
 */

typedef uint32_t fe[8];

typedef struct { fe X, Y, Z; } ge_p2;		/* (X:Y:Z), x = X/Z, y = Y/Z */
typedef struct { fe X, Y, Z, T; } ge_p3;	/* ... and XY = ZT */
typedef struct { fe X, Y, Z, T; } ge_p1p1;	/* ((X:Z), (Y:T)) */
typedef struct { fe yplusx, yminusx, xy2d; } ge_precomp;
typedef struct { fe YplusX, YminusX, Z, T2d; } ge_cached;

#include "c68k_ed25519_tables.h"

static void fe_copy(uint32_t *r, const uint32_t *a)
{
	memcpy(r, a, sizeof(fe));
}

static void fe_set(uint32_t *r, uint32_t v)
{
	memset(r, 0, sizeof(fe));
	r[0] = v;
}

static void fe_neg(uint32_t *r, const uint32_t *a)
{
	fe zero;

	fe_set(zero, 0);
	fe_sub(r, zero, a);
}

/* r = a if move is 1 (0 or 1), in the same time either way */
static void fe_cmov(uint32_t *r, const uint32_t *a, uint32_t move)
{
	uint32_t mask = 0 - move;
	int i;

	for (i = 0; i < 8; i++)
		r[i] ^= mask & (r[i] ^ a[i]);
}

static int fe_isnegative(const uint32_t *a)
{
	unsigned char b[32];

	fe_tobytes(b, a);
	return b[0] & 1;
}

static int fe_isnonzero(const uint32_t *a)
{
	unsigned char b[32], x = 0;
	int i;

	fe_tobytes(b, a);
	for (i = 0; i < 32; i++)
		x |= b[i];
	return x != 0;
}

/* r = z^((p - 5) / 8) = z^(2^252 - 3) */
static void fe_pow22523(uint32_t *r, const uint32_t *z)
{
	fe z2, z9, z11, z2_5, z2_10, z2_20, z2_50, z2_100, t;

	fe_sqr(z2, z);			/* 2 */
	fe_sqr_n(t, z2, 2);		/* 8 */
	fe_mul(z9, t, z);		/* 9 */
	fe_mul(z11, z9, z2);		/* 11 */
	fe_sqr(t, z11);			/* 22 */
	fe_mul(z2_5, t, z9);		/* 2^5 - 1 */
	fe_sqr_n(t, z2_5, 5);
	fe_mul(z2_10, t, z2_5);		/* 2^10 - 1 */
	fe_sqr_n(t, z2_10, 10);
	fe_mul(z2_20, t, z2_10);	/* 2^20 - 1 */
	fe_sqr_n(t, z2_20, 20);
	fe_mul(t, t, z2_20);		/* 2^40 - 1 */
	fe_sqr_n(t, t, 10);
	fe_mul(z2_50, t, z2_10);	/* 2^50 - 1 */
	fe_sqr_n(t, z2_50, 50);
	fe_mul(z2_100, t, z2_50);	/* 2^100 - 1 */
	fe_sqr_n(t, z2_100, 100);
	fe_mul(t, t, z2_100);		/* 2^200 - 1 */
	fe_sqr_n(t, t, 50);
	fe_mul(t, t, z2_50);		/* 2^250 - 1 */
	fe_sqr_n(t, t, 2);		/* 2^252 - 4 */
	fe_mul(r, t, z);		/* 2^252 - 3 */
}

/* --- the group ------------------------------------------------------------ */

static void ge_p3_0(ge_p3 *h)
{
	fe_set(h->X, 0);
	fe_set(h->Y, 1);
	fe_set(h->Z, 1);
	fe_set(h->T, 0);
}

static void ge_p1p1_to_p2(ge_p2 *r, const ge_p1p1 *p)
{
	fe_mul(r->X, p->X, p->T);
	fe_mul(r->Y, p->Y, p->Z);
	fe_mul(r->Z, p->Z, p->T);
}

static void ge_p1p1_to_p3(ge_p3 *r, const ge_p1p1 *p)
{
	fe_mul(r->X, p->X, p->T);
	fe_mul(r->Y, p->Y, p->Z);
	fe_mul(r->Z, p->Z, p->T);
	fe_mul(r->T, p->X, p->Y);
}

/* r = 2p; p's T is not used, so a ge_p3 will do for p */
static void ge_p2_dbl(ge_p1p1 *r, const ge_p2 *p)
{
	fe t0;

	fe_sqr(r->X, p->X);
	fe_sqr(r->Z, p->Y);
	fe_sqr(r->T, p->Z);
	fe_add(r->T, r->T, r->T);
	fe_add(r->Y, p->X, p->Y);
	fe_sqr(t0, r->Y);
	fe_add(r->Y, r->Z, r->X);
	fe_sub(r->Z, r->Z, r->X);
	fe_sub(r->X, t0, r->Y);
	fe_sub(r->T, r->T, r->Z);
}

/* r = p + q (sub 0) or p - q (sub 1), q from a table */
static void ge_madd(ge_p1p1 *r, const ge_p3 *p, const ge_precomp *q, int sub)
{
	fe t0;

	fe_add(r->X, p->Y, p->X);
	fe_sub(r->Y, p->Y, p->X);
	fe_mul(r->Z, r->X, sub ? q->yminusx : q->yplusx);
	fe_mul(r->Y, r->Y, sub ? q->yplusx : q->yminusx);
	fe_mul(r->T, q->xy2d, p->T);
	fe_add(t0, p->Z, p->Z);
	fe_sub(r->X, r->Z, r->Y);
	fe_add(r->Y, r->Z, r->Y);
	if (sub) {
		fe_sub(r->Z, t0, r->T);
		fe_add(r->T, t0, r->T);
	} else {
		fe_add(r->Z, t0, r->T);
		fe_sub(r->T, t0, r->T);
	}
}

static void ge_p3_to_cached(ge_cached *r, const ge_p3 *p)
{
	fe_add(r->YplusX, p->Y, p->X);
	fe_sub(r->YminusX, p->Y, p->X);
	fe_copy(r->Z, p->Z);
	fe_mul(r->T2d, p->T, ed_d2);
}

static void ge_add(ge_p1p1 *r, const ge_p3 *p, const ge_cached *q, int sub)
{
	fe t0;

	fe_add(r->X, p->Y, p->X);
	fe_sub(r->Y, p->Y, p->X);
	fe_mul(r->Z, r->X, sub ? q->YminusX : q->YplusX);
	fe_mul(r->Y, r->Y, sub ? q->YplusX : q->YminusX);
	fe_mul(r->T, q->T2d, p->T);
	fe_mul(r->X, p->Z, q->Z);
	fe_add(t0, r->X, r->X);
	fe_sub(r->X, r->Z, r->Y);
	fe_add(r->Y, r->Z, r->Y);
	if (sub) {
		fe_sub(r->Z, t0, r->T);
		fe_add(r->T, t0, r->T);
	} else {
		fe_add(r->Z, t0, r->T);
		fe_sub(r->T, t0, r->T);
	}
}

/* the 32 bytes of a point: y, and x's parity in the top bit */
static void ge_tobytes(unsigned char *s, const fe X, const fe Y, const fe Z)
{
	fe recip, x, y;

	fe_invert(recip, Z);
	fe_mul(x, X, recip);
	fe_mul(y, Y, recip);
	fe_tobytes(s, y);
	s[31] ^= fe_isnegative(x) << 7;
}

/* --- s B, in constant time -------------------------------------------------- */

/* t = b ed_base[pos][...], b in -8..8, every entry read and masked */
static void ge_select(ge_precomp *t, int pos, int b)
{
	uint32_t bneg = (uint32_t)b >> 31;
	uint32_t babs = (uint32_t)(b - (((-(int)bneg) & b) << 1));
	ge_precomp minust;
	uint32_t j, eq;

	fe_set(t->yplusx, 1);
	fe_set(t->yminusx, 1);
	fe_set(t->xy2d, 0);
	for (j = 1; j <= 8; j++) {
		eq = ((babs ^ j) - 1) >> 31;	/* 1 if babs == j */
		fe_cmov(t->yplusx, ed_base[pos][j - 1].yplusx, eq);
		fe_cmov(t->yminusx, ed_base[pos][j - 1].yminusx, eq);
		fe_cmov(t->xy2d, ed_base[pos][j - 1].xy2d, eq);
	}
	fe_copy(minust.yplusx, t->yminusx);
	fe_copy(minust.yminusx, t->yplusx);
	fe_neg(minust.xy2d, t->xy2d);
	fe_cmov(t->yplusx, minust.yplusx, bneg);
	fe_cmov(t->yminusx, minust.yminusx, bneg);
	fe_cmov(t->xy2d, minust.xy2d, bneg);
}

/* h = a B, a below 2^255 */
static void ge_scalarmult_base(ge_p3 *h, const unsigned char *a)
{
	signed char e[64], carry;
	ge_p1p1 r;
	ge_p2 s;
	ge_precomp t;
	int i;

	for (i = 0; i < 32; i++) {
		e[2 * i] = a[i] & 15;
		e[2 * i + 1] = (a[i] >> 4) & 15;
	}
	/* digits in -8..8: each takes what the one below sends up */
	carry = 0;
	for (i = 0; i < 63; i++) {
		e[i] += carry;
		carry = (signed char)((e[i] + 8) >> 4);
		e[i] -= (signed char)(carry << 4);
	}
	e[63] += carry;

	ge_p3_0(h);
	for (i = 1; i < 64; i += 2) {
		ge_select(&t, i / 2, e[i]);
		ge_madd(&r, h, &t, 0);
		ge_p1p1_to_p3(h, &r);
	}
	ge_p2_dbl(&r, (const ge_p2 *)h);
	ge_p1p1_to_p2(&s, &r);
	ge_p2_dbl(&r, &s);
	ge_p1p1_to_p2(&s, &r);
	ge_p2_dbl(&r, &s);
	ge_p1p1_to_p2(&s, &r);
	ge_p2_dbl(&r, &s);
	ge_p1p1_to_p3(h, &r);
	for (i = 0; i < 64; i += 2) {
		ge_select(&t, i / 2, e[i]);
		ge_madd(&r, h, &t, 0);
		ge_p1p1_to_p3(h, &r);
	}
	memset(e, 0, sizeof e);
}

/* out = the bytes of s B (Ed25519: a public key, a signature's R) */
void c68k_ed25519_base(unsigned char *out, const unsigned char *s)
{
	ge_p3 h;

	ge_scalarmult_base(&h, s);
	ge_tobytes(out, h.X, h.Y, h.Z);
}

/* X25519's public value for a secret: the same multiple of the same point
 * on the Edwards curve, s B, whose Montgomery u is (1 + y) / (1 - y) */
void c68k_x25519_base_fast(unsigned char *out, const unsigned char *scalar)
{
	unsigned char k[32];
	ge_p3 h;
	fe num, den;

	memcpy(k, scalar, 32);
	k[0] &= 0xf8;
	k[31] &= 0x7f;
	k[31] |= 0x40;
	ge_scalarmult_base(&h, k);
	fe_add(num, h.Z, h.Y);
	fe_sub(den, h.Z, h.Y);
	fe_invert(den, den);
	fe_mul(num, num, den);
	fe_tobytes(out, num);
	memset(k, 0, sizeof k);
	memset(&h, 0, sizeof h);
}

/* --- h A + s B, for verifying ---------------------------------------------- */

/* the point of 32 bytes, negated; -1 if they are not a point's (y not
 * below p, or no x for that y) */
static int ge_frombytes_negate(ge_p3 *h, const unsigned char *s)
{
	unsigned char chk[32];
	fe u, v, v3, vxx, check;
	int i;

	fe_frombytes(h->Y, s);
	fe_tobytes(chk, h->Y);
	for (i = 0; i < 31; i++)
		if (chk[i] != s[i])
			return -1;
	if (chk[31] != (s[31] & 0x7f))
		return -1;
	fe_set(h->Z, 1);
	fe_sqr(u, h->Y);
	fe_mul(v, u, ed_d);
	fe_sub(u, u, h->Z);		/* u = y^2 - 1 */
	fe_add(v, v, h->Z);		/* v = d y^2 + 1 */

	fe_sqr(v3, v);
	fe_mul(v3, v3, v);		/* v^3 */
	fe_sqr(h->X, v3);
	fe_mul(h->X, h->X, v);
	fe_mul(h->X, h->X, u);		/* u v^7 */
	fe_pow22523(h->X, h->X);
	fe_mul(h->X, h->X, v3);
	fe_mul(h->X, h->X, u);		/* u v^3 (u v^7)^((p - 5) / 8) */

	fe_sqr(vxx, h->X);
	fe_mul(vxx, vxx, v);
	fe_sub(check, vxx, u);
	if (fe_isnonzero(check)) {
		fe_add(check, vxx, u);
		if (fe_isnonzero(check))
			return -1;
		fe_mul(h->X, h->X, ed_sqrtm1);
	}
	if (fe_isnegative(h->X) == (s[31] >> 7))
		fe_neg(h->X, h->X);
	fe_mul(h->T, h->X, h->Y);
	return 0;
}

/* a as digits r[i] 2^i, each 0 or odd and at most max in size, with few
 * that are not 0 */
static void slide(signed char *r, const unsigned char *a, int max)
{
	int i, b, k;

	for (i = 0; i < 256; i++)
		r[i] = 1 & (a[i >> 3] >> (i & 7));
	for (i = 0; i < 256; i++) {
		if (!r[i])
			continue;
		for (b = 1; b <= 6 && i + b < 256; b++) {
			if (!r[i + b])
				continue;
			if (r[i] + (r[i + b] << b) <= max) {
				r[i] += r[i + b] << b;
				r[i + b] = 0;
			} else if (r[i] - (r[i + b] << b) >= -max) {
				r[i] -= r[i + b] << b;
				for (k = i + b; k < 256; k++) {
					if (!r[k]) {
						r[k] = 1;
						break;
					}
					r[k] = 0;
				}
			} else
				break;
		}
	}
}

/*
 * out = the bytes of h (-A) + s B, A the point of pk's bytes: what a
 * signature's first half must equal.  -1 if pk is not a point.  h and s
 * below 2^253 (both are reduced mod the group's order by the caller).
 */
int c68k_ed25519_double(unsigned char *out, const unsigned char *pk,
	const unsigned char *h, const unsigned char *s)
{
	signed char aslide[256], bslide[256];
	ge_cached Ai[8];		/* -A, -3A, ... -15A */
	ge_p1p1 t;
	ge_p3 u, A2;
	ge_p2 r;
	int i;

	if (ge_frombytes_negate(&u, pk))
		return -1;
	slide(aslide, h, 15);
	slide(bslide, s, 63);

	ge_p3_to_cached(&Ai[0], &u);
	ge_p2_dbl(&t, (const ge_p2 *)&u);
	ge_p1p1_to_p3(&A2, &t);
	for (i = 0; i < 7; i++) {
		ge_add(&t, &A2, &Ai[i], 0);
		ge_p1p1_to_p3(&u, &t);
		ge_p3_to_cached(&Ai[i + 1], &u);
	}

	fe_set(r.X, 0);
	fe_set(r.Y, 1);
	fe_set(r.Z, 1);
	for (i = 255; i >= 0; i--)
		if (aslide[i] || bslide[i])
			break;
	for (; i >= 0; i--) {
		ge_p2_dbl(&t, &r);
		if (aslide[i] > 0) {
			ge_p1p1_to_p3(&u, &t);
			ge_add(&t, &u, &Ai[aslide[i] / 2], 0);
		} else if (aslide[i] < 0) {
			ge_p1p1_to_p3(&u, &t);
			ge_add(&t, &u, &Ai[(-aslide[i]) / 2], 1);
		}
		if (bslide[i] > 0) {
			ge_p1p1_to_p3(&u, &t);
			ge_madd(&t, &u, &ed_bi[bslide[i] / 2], 0);
		} else if (bslide[i] < 0) {
			ge_p1p1_to_p3(&u, &t);
			ge_madd(&t, &u, &ed_bi[(-bslide[i]) / 2], 1);
		}
		ge_p1p1_to_p2(&r, &t);
	}
	ge_tobytes(out, r.X, r.Y, r.Z);
	return 0;
}
