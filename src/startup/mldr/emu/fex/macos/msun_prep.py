#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Translates pinned FreeBSD 14.2.0 msun ld128 C sources into C++ using msun_rt::F128 (SoftFloat-3e float128_t).
import decimal
from fractions import Fraction
import os
import re
import sys

decimal.getcontext().prec = 100

SKIP_INCLUDES = {
    "<float.h>", "<ieeefp.h>", "<fenv.h>", "<assert.h>", "<sys/types.h>",
    "<machine/endian.h>", "<stdint.h>", '"fpmath.h"', '"math.h"', '"math_private.h"',
}

FILES = [
    ("ld128/invtrig.h", "invtrig.h", False),
    ("ld128/e_rem_pio2l.h", "e_rem_pio2l.h", False),
    ("ld128/invtrig.c", "invtrig.cpp", True),
    ("ld128/k_cosl.c", "k_cosl.cpp", True),
    ("ld128/k_sinl.c", "k_sinl.cpp", True),
    ("ld128/k_tanl.c", "k_tanl.cpp", True),
    ("src/k_rem_pio2.c", "k_rem_pio2.cpp", True),
    ("src/s_cosl.c", "s_cosl.cpp", True),
    ("src/s_sinl.c", "s_sinl.cpp", True),
    ("src/s_tanl.c", "s_tanl.cpp", True),
    ("src/s_atanl.c", "s_atanl.cpp", True),
    ("src/e_atan2l.c", "e_atan2l.cpp", True),
    ("ld128/s_exp2l.c", "s_exp2l.cpp", True),
    ("ld128/s_logl.c", "s_logl.cpp", True),
]

TOKEN_RE = re.compile(
    r'/\*.*?\*/'
    r'|//[^\n]*'
    r'|"(?:\\.|[^"\\])*"'
    r'|^[ \t]*#[^\n]*(?:\\\n[^\n]*)*'
    r'|(?<![A-Za-z0-9_.])(0[xX][0-9a-fA-F]+(?:\.[0-9a-fA-F]*)?[pP][+-]?[0-9]+|(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)[lL]\b'
    r'|\blong\s+double\b'
    r'|\b(M_PI_4|LDBL_MANT_DIG|LDBL_MAX_EXP|LDBL_MIN_EXP|LDBL_MANH_SIZE|LDBL_NBIT|__ieee754_rem_pio2l)\b',
    re.MULTILINE | re.DOTALL,
)

MACRO_MAP = {
    "M_PI_4": "MSUN_PI_4",
    "LDBL_MANT_DIG": "MSUN_LDBL_MANT_DIG",
    "LDBL_MAX_EXP": "MSUN_LDBL_MAX_EXP",
    "LDBL_MIN_EXP": "MSUN_LDBL_MIN_EXP",
    "LDBL_MANH_SIZE": "MSUN_LDBL_MANH_SIZE",
    "LDBL_NBIT": "MSUN_LDBL_NBIT",
    "__ieee754_rem_pio2l": "msun_rem_pio2l",
}


def frac_to_f128_raw(r: Fraction):
    if r == 0:
        return 0, 0
    assert r > 0
    # Find floor(log2(r))
    e = r.numerator.bit_length() - r.denominator.bit_length()
    def pow2(k):
        return Fraction(1 << k, 1) if k >= 0 else Fraction(1, 1 << (-k))
    while r < pow2(e):
        e -= 1
    while r >= pow2(e + 1):
        e += 1
    if e >= -16382:
        scaled = r * pow2(112 - e)
        q, rem = divmod(scaled.numerator, scaled.denominator)
        twice_rem = rem * 2
        if twice_rem > scaled.denominator or (twice_rem == scaled.denominator and (q & 1)):
            q += 1
        if q == (1 << 113):
            q >>= 1
            e += 1
        exp_bits = e + 16383
        mant = q - (1 << 112)
        hi = (exp_bits << 48) | ((mant >> 64) & ((1 << 48) - 1))
        lo = mant & ((1 << 64) - 1)
        return hi, lo
    # Subnormal
    scaled = r * pow2(112 + 16382)
    q, rem = divmod(scaled.numerator, scaled.denominator)
    twice_rem = rem * 2
    if twice_rem > scaled.denominator or (twice_rem == scaled.denominator and (q & 1)):
        q += 1
    hi = (q >> 64) & ((1 << 48) - 1)
    lo = q & ((1 << 64) - 1)
    return hi, lo


def lit_to_f128(text: str) -> str:
    s = text[:-1]
    if s.lower().startswith("0x"):
        body, exp_str = re.split(r"[pP]", s[2:], maxsplit=1)
        if "." in body:
            ip, fp = body.split(".", 1)
        else:
            ip, fp = body, ""
        val = Fraction(int(ip + fp or "0", 16), 1)
        exp2 = int(exp_str) - 4 * len(fp)
        if exp2 >= 0:
            r = val * (1 << exp2)
        else:
            r = val / (1 << (-exp2))
    else:
        r = Fraction(decimal.Decimal(s))
    hi, lo = frac_to_f128_raw(r)
    return f"msun_rt::F128::raw(0x{hi:016x}ULL, 0x{lo:016x}ULL)"


def rewrite_pp_line(line: str) -> str:
    m = re.match(r'^([ \t]*#\s*include\s+)([^\s]+)(.*)$', line, re.DOTALL)
    if m:
        inc = m.group(2)
        if inc in SKIP_INCLUDES or inc == '"../ld80/e_rem_pio2l.h"':
            return ""
        if inc == '"../ld128/e_rem_pio2l.h"':
            return '#include "e_rem_pio2l.h"\n'
    line = re.sub(r'\b(LDBL_MANT_DIG|LDBL_MAX_EXP|LDBL_MIN_EXP|LDBL_MANH_SIZE|LDBL_NBIT)\b', lambda x: MACRO_MAP[x.group(1)], line)
    return line


def translate(src_text: str, is_cpp: bool) -> str:
    def repl(m):
        tok = m.group(0)
        if tok.startswith("/*") or tok.startswith("//") or tok.startswith('"'):
            return tok
        if tok.lstrip().startswith("#"):
            return rewrite_pp_line(tok)
        if m.group(1) is not None:
            return lit_to_f128(tok)
        if m.group(2) is not None:
            return MACRO_MAP[m.group(2)]
        return "msun_rt::F128"

    body = TOKEN_RE.sub(repl, src_text)
    body = re.sub(r'\bvolatile\s+msun_rt::F128\b', 'const msun_rt::F128', body)
    body = re.sub(r'\bvolatile\s+const\s+msun_rt::F128\b', 'const msun_rt::F128', body)
    body = re.sub(r'\binline\s+__always_inline\b', 'inline', body)
    body = body.replace('tx[4] = z;', 'tx[4] = (double)(z);')
    body = body.replace('d_lo = f_lo * G(i);', 'd_lo = (double)(f_lo * G(i));')
    body = body.replace('d_lo = d_hi - d + d_lo;', 'd_lo = (double)(d_hi - d + d_lo);')
    need_invtrig = '#include "invtrig.h"' in body
    need_rem = '#include "e_rem_pio2l.h"' in body
    body = body.replace('#include "invtrig.h"', '')
    body = body.replace('#include "e_rem_pio2l.h"', '')
    if not is_cpp:
        return "#pragma once\n" + body
    hdrs = '#include "msun_f128.hpp"\n'
    if need_invtrig:
        hdrs += 'namespace FEXCore::msun_128bit { using namespace msun_rt;\n#include "invtrig.h"\n}\n'
    if need_rem:
        hdrs += 'namespace FEXCore::msun_128bit { using namespace msun_rt;\n#include "e_rem_pio2l.h"\n}\n'
    return hdrs + "namespace FEXCore::msun_128bit {\nusing namespace msun_rt;\n" + body + "\n}\n"


def main():
    msun_root, out_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    for rel, out_name, is_cpp in FILES:
        src = open(os.path.join(msun_root, "lib/msun", rel), "r", encoding="utf-8").read()
        with open(os.path.join(out_dir, out_name), "w", encoding="utf-8") as f:
            f.write(translate(src, is_cpp))
    api = '''// SPDX-License-Identifier: BSD-2-Clause
#include "msun_f128.hpp"

namespace FEXCore::msun_128bit {
    msun_rt::F128 atan2l(msun_rt::F128 y, msun_rt::F128 x);
    msun_rt::F128 cosl(msun_rt::F128 x);
    msun_rt::F128 exp2l(msun_rt::F128 x);
    msun_rt::F128 log2l(msun_rt::F128 x);
    msun_rt::F128 sinl(msun_rt::F128 x);
    msun_rt::F128 tanl(msun_rt::F128 x);

    float128_t atan2l(float128_t y, float128_t x) { return atan2l(msun_rt::F128(y), msun_rt::F128(x)).w; }
    float128_t cosl(float128_t x) { return cosl(msun_rt::F128(x)).w; }
    float128_t exp2l(float128_t x) { return exp2l(msun_rt::F128(x)).w; }
    float128_t log2l(float128_t x) { return log2l(msun_rt::F128(x)).w; }
    float128_t sinl(float128_t x) { return sinl(msun_rt::F128(x)).w; }
    float128_t tanl(float128_t x) { return tanl(msun_rt::F128(x)).w; }
}
'''
    with open(os.path.join(out_dir, "msun_f128_api.cpp"), "w", encoding="utf-8") as f:
        f.write(api)


if __name__ == "__main__":
    main()
