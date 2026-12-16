#!/usr/bin/env python3
"""gen_ed25519_tables.py > asv/c68k_ed25519_tables.h

The constants and base-point tables of asv/c68k_ed25519.c, worked out from
the curve's definition (RFC 8032): -x^2 + y^2 = 1 + d x^2 y^2 over
p = 2^255 - 19, d = -121665/121666, base point y = 4/5 with x even.
Field elements are 8 words of 32 bits, least significant first."""
p = 2**255 - 19
d = -121665 * pow(121666, p - 2, p) % p
sqrtm1 = pow(2, (p - 1) // 4, p)


def recover_x(y, sign):
    x2 = (y * y - 1) * pow(d * y * y + 1, p - 2, p) % p
    x = pow(x2, (p + 3) // 8, p)
    if (x * x - x2) % p:
        x = x * sqrtm1 % p
    assert (x * x - x2) % p == 0
    if x & 1 != sign:
        x = p - x
    return x


By = 4 * pow(5, p - 2, p) % p
B = (recover_x(By, 0), By)


def add(P, Q):
    (x1, y1), (x2, y2) = P, Q
    t = d * x1 * x2 * y1 * y2 % p
    x3 = (x1 * y2 + x2 * y1) * pow(1 + t, p - 2, p) % p
    y3 = (y1 * y2 + x1 * x2) * pow(1 - t, p - 2, p) % p
    return (x3, y3)


def mul(k, P):
    R = (0, 1)
    while k:
        if k & 1:
            R = add(R, P)
        P = add(P, P)
        k >>= 1
    return R


def fe(v):
    return "{" + ",".join("0x%08xUL" % ((v >> (32 * i)) & 0xffffffff) for i in range(8)) + "}"


def precomp(P):
    x, y = P
    return "{%s,\n\t %s,\n\t %s}" % (fe((y + x) % p), fe((y - x) % p), fe(2 * d * x * y % p))


if __name__ == "__main__":
    print("/* made by tools/gen_ed25519_tables.py: do not edit */")
    print("static const uint32_t ed_d[8] = %s;" % fe(d))
    print("static const uint32_t ed_d2[8] = %s;" % fe(2 * d % p))
    print("static const uint32_t ed_sqrtm1[8] = %s;" % fe(sqrtm1))
    print("\n/* ed_base[i][j] = (j + 1) 256^i B, as (y + x, y - x, 2dxy) */")
    print("static const ge_precomp ed_base[32][8] = {")
    P = B
    for i in range(32):
        row = []
        Q = P
        for j in range(8):
            row.append("\t" + precomp(Q))
            Q = add(Q, P)
        print("{\n" + ",\n".join(row) + "\n},")
        for _ in range(8):
            P = add(P, P)
    print("};")
    print("\n/* ed_bi[j] = (2j + 1) B */")
    print("static const ge_precomp ed_bi[%d] = {" % 32)
    B2 = add(B, B)
    Q = B
    row = []
    for j in range(32):
        row.append("\t" + precomp(Q))
        Q = add(Q, B2)
    print(",\n".join(row) + "\n};")
