#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Verifies FreeBSD 14.2.0 msun ld128 equals cephes_128bit and high-precision reference across all 6 functions,
# confirms fex_host links zero cephes symbols, and runs an x87 guest on fex_host.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
[ ! -x "$REPO/tests/mldr/macos/check_licence_hygiene.sh" ] || "$REPO/tests/mldr/macos/check_licence_hygiene.sh" --staged --repo "$REPO"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
OUT="${OUT:-$REPO/build-macos/math128}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
mkdir -p "$OUT"

BUILD_ONLY=1 OUT="$FEX_OUT" "$FEX_DIR/run.sh"
if nm "$FEX_OUT/fex_host" 2>/dev/null | grep -q 'cephes_f128_'; then
	echo "FAIL: fex_host unexpectedly contains cephes_f128_ symbols" >&2; exit 1
fi

python3 -I - "$OUT/math128_vectors.inc" <<'PY'
import decimal
from decimal import Decimal
from fractions import Fraction
import sys

decimal.getcontext().prec = 100
D = Decimal

def dec_pi():
    # Machin formula at 100 digits
    def arccot(inv_x):
        s = D(0); t = D(1) / inv_x; k = 1; sq = inv_x * inv_x
        while abs(t) > D("1e-95"):
            s += t / k if ((k - 1) // 2) % 2 == 0 else -t / k
            t /= sq
            k += 2
        return s
    return 4 * (4 * arccot(5) - arccot(239))

PI = dec_pi()
LN2 = sum((D(1) / (n * (3 ** n))) for n in range(1, 220, 2)) * 2
# Compute ln(2) accurately via atanh(1/3)*2 = 2 * sum_{k=0} 1/((2k+1)*3^(2k+1))
def dec_exp(x):
    k = int((x / LN2).to_integral_value())
    r = x - k * LN2
    s = D(1); term = D(1)
    for n in range(1, 80):
        term = term * r / n
        s += term
        if abs(term) < D("1e-95"): break
    return s * (D(2) ** k) if k >= 0 else s / (D(2) ** (-k))

def dec_ln(x):
    # Reduce x = m * 2^k into [0.75, 1.5]
    k = 0
    while x >= D("1.5"): x /= 2; k += 1
    while x < D("0.75"): x *= 2; k -= 1
    u = (x - 1) / (x + 1); u2 = u * u; t = u; s = D(0); n = 1
    while abs(t) > D("1e-95"):
        s += t / n
        t *= u2; n += 2
    return 2 * s + k * LN2

def dec_sin_cos(x):
    # Range reduce mod 2*pi
    q = int((x / (2 * PI)).to_integral_value())
    r = x - q * 2 * PI
    # reduce further mod pi/2
    q2 = int((r / (PI / 2)).to_integral_value())
    r = r - q2 * (PI / 2)
    def ts(v):
        t = v; s = D(0); n = 1
        while abs(t) > D("1e-95"):
            s += t
            t = -t * v * v / ((n + 1) * (n + 2)); n += 2
        return s
    def tc(v):
        t = D(1); s = D(0); n = 0
        while abs(t) > D("1e-95"):
            s += t
            t = -t * v * v / ((n + 1) * (n + 2)); n += 2
        return s
    s0, c0 = ts(r), tc(r)
    m = q2 & 3
    if m == 0: return s0, c0
    if m == 1: return c0, -s0
    if m == 2: return -s0, -c0
    return -c0, s0

def dec_atan(x):
    neg = x < 0
    if neg: x = -x
    if x > 1:
        res = PI / 2 - dec_atan(1 / x)
    elif x > D("0.268"):
        # atan(x) = pi/6 + atan((sqrt(3)*x - 1)/(sqrt(3) + x))
        sq3 = D(3).sqrt()
        res = PI / 6 + dec_atan((sq3 * x - 1) / (sq3 + x))
    else:
        t = x; s = D(0); n = 1; x2 = x * x
        while abs(t) > D("1e-95"):
            s += t / n if ((n - 1) // 2) % 2 == 0 else -t / n
            t *= x2; n += 2
        res = s
    return -res if neg else res

def frac_to_f128(r: Fraction):
    if r == 0: return (0, 0)
    sign = 1 if r < 0 else 0
    if sign: r = -r
    def pow2(k): return Fraction(1 << k, 1) if k >= 0 else Fraction(1, 1 << (-k))
    e = r.numerator.bit_length() - r.denominator.bit_length()
    while r < pow2(e): e -= 1
    while r >= pow2(e + 1): e += 1
    if e >= -16382:
        sc = r * pow2(112 - e)
        q, rem = divmod(sc.numerator, sc.denominator)
        if rem * 2 > sc.denominator or (rem * 2 == sc.denominator and (q & 1)): q += 1
        if q == (1 << 113): q >>= 1; e += 1
        hi = (sign << 63) | ((e + 16383) << 48) | ((q - (1 << 112)) >> 64)
        lo = (q - (1 << 112)) & ((1 << 64) - 1)
        return (hi, lo)
    sc = r * pow2(112 + 16382)
    q, rem = divmod(sc.numerator, sc.denominator)
    if rem * 2 > sc.denominator or (rem * 2 == sc.denominator and (q & 1)): q += 1
    return ((sign << 63) | ((q >> 64) & ((1 << 48) - 1)), q & ((1 << 64) - 1))

def d_to_f128(d: Decimal):
    return frac_to_f128(Fraction(d))

def f128_to_dec(p):
    hi, lo = p
    if (hi & 0x7fffffffffffffff) == 0 and lo == 0:
        return D(0)
    sign = -1 if (hi >> 63) else 1
    exp = (hi >> 48) & 0x7fff
    mant = ((hi & ((1 << 48) - 1)) << 64) | lo
    if exp == 0:
        val = Fraction(mant, 1 << (112 + 16382))
    else:
        val = Fraction((1 << 112) | mant, 1) * (Fraction(1 << (exp - 16383 - 112), 1) if exp >= 16383 + 112 else Fraction(1, 1 << (16383 + 112 - exp)))
    return D(sign * val.numerator) / D(val.denominator)

NAN = (0x7fff800000000000, 0)
PINF = (0x7fff000000000000, 0)
NINF = (0xffff000000000000, 0)
PZERO = (0, 0)
NZERO = (0x8000000000000000, 0)

def fmt128(p): return f"float128_t{{{p[1]}ULL, {p[0]}ULL}}"

sin_v, cos_v, tan_v, exp2_v, log2_v, atan2_v = [], [], [], [], [], []
trig_xs = ["-100.0", "-6.2831853071795864769", "-3.1415926535897932385", "-1.5", "-0.7853981633974483096",
           "-0.5", "-0.1", "-1e-10", "1e-10", "0.1", "0.5", "0.7853981633974483096", "1.0", "1.5",
           "3.1415926535897932385", "6.2831853071795864769", "10.0", "100.0", "1000000.0", "1e9"]
for s in trig_xs:
    x128 = d_to_f128(D(s)); x = f128_to_dec(x128)
    sn, cs = dec_sin_cos(x)
    chk = abs(x) <= D("1000")
    sin_v.append((s, x128, d_to_f128(sn), chk))
    cos_v.append((s, x128, d_to_f128(cs), chk))
    tan_v.append((s, x128, d_to_f128(sn / cs), chk))
for nm, xv, s_r, c_r, t_r in [("0", PZERO, PZERO, d_to_f128(D(1)), PZERO),
                              ("-0", NZERO, NZERO, d_to_f128(D(1)), NZERO),
                              ("+inf", PINF, NAN, NAN, NAN),
                              ("-inf", NINF, NAN, NAN, NAN),
                              ("nan", NAN, NAN, NAN, NAN)]:
    sin_v.append((nm, xv, s_r, False))
    cos_v.append((nm, xv, c_r, False))
    tan_v.append((nm, xv, t_r, False))

for s in ["-100.0", "-10.5", "-1.0", "-0.5", "-0.001", "0.001", "0.25", "0.5", "1.0", "2.5", "10.0", "100.0", "1000.0"]:
    x128 = d_to_f128(D(s)); x = f128_to_dec(x128)
    exp2_v.append((s, x128, d_to_f128(dec_exp(x * LN2)), True))
for nm, xv, rv in [("0", PZERO, d_to_f128(D(1))), ("-0", NZERO, d_to_f128(D(1))),
                   ("+inf", PINF, PINF), ("-inf", NINF, PZERO), ("nan", NAN, NAN), ("20000", d_to_f128(D(20000)), PINF), ("-20000", d_to_f128(D(-20000)), PZERO)]:
    exp2_v.append((nm, xv, rv, False))

for s in ["1e-100", "1e-10", "0.5", "0.75", "0.99", "0.99999", "1.0", "1.00001", "1.5", "2.0", "3.0", "8.0", "1e20", "1e100"]:
    x128 = d_to_f128(D(s)); x = f128_to_dec(x128)
    log2_v.append((s, x128, d_to_f128(dec_ln(x) / LN2), True))
for nm, xv, rv in [("0", PZERO, NINF), ("-0", NZERO, NINF), ("-1", d_to_f128(D(-1)), NAN), ("+inf", PINF, PINF), ("-inf", NINF, NAN), ("nan", NAN, NAN)]:
    log2_v.append((nm, xv, rv, False))

for ys, xs in [("1", "1"), ("1", "-1"), ("-1", "1"), ("-1", "-1"), ("0.1", "10"), ("10", "0.1"), ("-0.5", "-0.25"), ("0", "1"), ("1", "0"), ("-1", "0")]:
    y128, x128 = d_to_f128(D(ys)), d_to_f128(D(xs))
    y, x = f128_to_dec(y128), f128_to_dec(x128)
    if x > 0: a = dec_atan(y / x)
    elif x < 0: a = (dec_atan(y / x) + PI) if y >= 0 else (dec_atan(y / x) - PI)
    else: a = PI / 2 if y > 0 else -PI / 2
    atan2_v.append((f"{ys},{xs}", y128, x128, d_to_f128(a), True))
for nm, yv, xv, rv in [("nan,1", NAN, d_to_f128(D(1)), NAN), ("0,-1", PZERO, d_to_f128(D(-1)), d_to_f128(PI)), ("-0,-1", NZERO, d_to_f128(D(-1)), d_to_f128(-PI))]:
    atan2_v.append((nm, yv, xv, rv, False))

with open(sys.argv[1], "w") as f:
    for name, arr in [("kSinVecs", sin_v), ("kCosVecs", cos_v), ("kTanVecs", tan_v), ("kExp2Vecs", exp2_v), ("kLog2Vecs", log2_v)]:
        f.write(f"static const std::vector<Vec1> {name} = {{\n")
        for lbl, x, r, chk in arr:
            f.write(f'    {{"{lbl}", {fmt128(x)}, {fmt128(r)}, {"true" if chk else "false"}}},\n')
        f.write("};\n")
    f.write("static const std::vector<std::tuple<const char *, float128_t, float128_t, float128_t, bool>> kAtan2Vecs = {\n")
    for lbl, y, x, r, chk in atan2_v:
        f.write(f'    {{"{lbl}", {fmt128(y)}, {fmt128(x)}, {fmt128(r)}, {"true" if chk else "false"}}},\n')
    f.write("};\n")
PY

SF_INC="$FEX_OUT/fex-src/External/SoftFloat-3e/include"
clang++ -arch arm64 -std=c++20 -O2 -Wall -Wextra \
  -DSOFTFLOAT_BUILTIN_CLZ=1 -DSOFTFLOAT_FAST_INT64=1 -DFEXCORE_PRESERVE_ALL_ATTR= \
  -I"$FEX_DIR" -I"$SF_INC" -I"$SF_INC/SoftFloat-3e" -I"$OUT" \
  "$HERE/math128_test.cpp" "$FEX_OUT/libmsun_f128.a" \
  "$FEX_OUT/build/External/cephes/libcephes_128bit.a" \
  "$FEX_OUT/build/External/SoftFloat-3e/libsoftfloat_3e.a" \
  -o "$OUT/math128_test"
"$OUT/math128_test"

# Live x87 x86_64 guest executing fsin, fcos, fptan, fpatan, f2xm1, fyl2x, fscale under fex_host (which links msun, not cephes)
LS_OUT="$OUT/libsystem_x86_64"
mkdir -p "$LS_OUT/tbd"
"$REPO/src/startup/mldr/macos/libsystem/build.sh" "$REPO/src/startup/mldr/macos/libsystem" "$LS_OUT" x86_64
cp "$REPO/src/startup/mldr/macos/libsystem/libSystem_x86_64.tbd" "$LS_OUT/tbd/libSystem.tbd"
cat > "$OUT/x87_guest.c" <<'C'
#include <stdint.h>
long write(int, const void *, long);
__attribute__((noreturn)) void _exit(int);

static void put_u64_hex(uint64_t v) {
    char b[17];
    for (int i = 15; i >= 0; --i) { unsigned d = v & 0xfU; b[i] = d < 10 ? ('0' + d) : ('a' + d - 10); v >>= 4; }
    b[16] = '\n';
    write(1, b, 17);
}

static uint64_t d2bits(double d) { union { double f; uint64_t u; } p = {d}; return p.u; }

int main(void) {
    double a = 0.5, b = 0.25, c = 2.0, d = 3.0, r;
    __asm__ volatile("fldl %1; fsin; fstpl %0" : "=m"(r) : "m"(a) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %1; fcos; fstpl %0" : "=m"(r) : "m"(a) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %1; fptan; fstp %%st(0); fstpl %0" : "=m"(r) : "m"(a) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %1; fldl %2; fpatan; fstpl %0" : "=m"(r) : "m"(a), "m"(c) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %1; f2xm1; fstpl %0" : "=m"(r) : "m"(b) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %1; fldl %2; fyl2x; fstpl %0" : "=m"(r) : "m"(d), "m"(c) : "st"); put_u64_hex(d2bits(r));
    __asm__ volatile("fldl %2; fldl %1; fscale; fstp %%st(1); fstpl %0" : "=m"(r) : "m"(c), "m"(d) : "st"); put_u64_hex(d2bits(r));
    _exit(0);
}
C
clang -arch x86_64 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdlib \
  -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
  "$OUT/x87_guest.c" -L"$LS_OUT/tbd" -lSystem -o "$OUT/x87_guest"
codesign -s - -f "$OUT/x87_guest" 2> /dev/null
"$FEX_OUT/fex_host" --libsystem "$LS_OUT/libSystem.B.dylib" "$OUT/x87_guest" > "$OUT/x87.out"
python3 -I - "$OUT/x87.out" <<'PY'
import math, struct, sys
got = [int(l.strip(), 16) for l in open(sys.argv[1]).read().splitlines() if l.strip()]
exp = [
    math.sin(0.5),
    math.cos(0.5),
    math.tan(0.5),
    math.atan2(0.5, 2.0),
    2.0 ** 0.25 - 1.0,
    3.0 * math.log2(2.0),
    math.ldexp(2.0, 3),
]
assert len(got) == len(exp), f"got {len(got)} lines vs {len(exp)}"
for i, (g_bits, e_val) in enumerate(zip(got, exp)):
    g_val = struct.unpack("<d", struct.pack("<Q", g_bits))[0]
    e_bits = struct.unpack("<Q", struct.pack("<d", e_val))[0]
    assert abs(g_bits - e_bits) <= 1, f"idx {i}: got {g_val} ({g_bits:#x}) vs exp {e_val} ({e_bits:#x})"
print("x87 guest over fex_host(msun): ALL 7 instructions EXACT/<=1 ULP")
PY
