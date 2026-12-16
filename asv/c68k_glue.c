/*
 * c68k_glue.c - crypt68k's 68030 field arithmetic under Dropbear's
 * curve25519.c (TweetNaCl). With ASV_C68K, X25519 is crypt68k's whole
 * (c68k_x25519), and Ed25519's scalar multiplications are
 * c68k_ed25519.c's (at the end).  What is left of TweetNaCl's point code
 * does its field multiplications and squarings here: TweetNaCl's numbers are 16
 * limbs of 16 bits in 64-bit integers, multiplied as 256 64-bit products
 * through libgcc; crypt68k's are 8 words of 32 bits, multiplied with the
 * 68030's own 32x32 -> 64 mulu.l.
 *
 * Between multiplications TweetNaCl only adds and subtracts (A, Z), so its
 * limbs stay far inside 32 bits (|limb| < 2^18): the carries are done in
 * 32-bit arithmetic. Neither direction branches on the values.
 */
#include "x25519.c"	/* crypt68k: c68k_x25519, fe_mul, fe_sqr (static) */

typedef long long i64;

/* 16 signed limbs of radix 2^16 -> 8 words below 2^256 (not necessarily
 * below p: crypt68k's multiplication takes any 256-bit number) */
static void from_gf(uint32_t *w, const i64 *a)
{
	int32_t t[16], c;
	int i, pass;

	for (i = 0; i < 16; i++)
		t[i] = (int32_t)a[i];
	/* TweetNaCl's car25519, four times (its pack25519 does three): every
	 * limb ends in [0, 2^16), so the words below do not overlap; what
	 * leaves the top comes back as 38 (2^256 is 38 mod p) */
	for (pass = 0; pass < 4; pass++) {
		for (i = 0; i < 16; i++) {
			c = t[i] >> 16;		/* arithmetic: floor */
			t[i] -= c * 65536;
			if (i < 15)
				t[i + 1] += c;
			else
				t[0] += 38 * c;
		}
	}
	for (i = 0; i < 8; i++)
		w[i] = (uint32_t)t[2 * i] | (uint32_t)t[2 * i + 1] << 16;
}

static void to_gf(i64 *o, const uint32_t *w)
{
	int i;

	for (i = 0; i < 8; i++) {
		o[2 * i] = w[i] & 0xffff;
		o[2 * i + 1] = w[i] >> 16;
	}
}

void c68k_gf_mul(i64 *o, const i64 *a, const i64 *b)
{
	uint32_t x[8], y[8], r[8];

	from_gf(x, a);
	from_gf(y, b);
	fe_mul(r, x, y);
	to_gf(o, r);
}

void c68k_gf_sqr(i64 *o, const i64 *a)
{
	uint32_t x[8], r[8];

	from_gf(x, a);
	fe_sqr(r, x);
	to_gf(o, r);
}

#include "c68k_ed25519.c"	/* Ed25519 on the same field */
