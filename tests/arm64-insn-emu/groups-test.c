/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Runs at least one instruction of every group of the arm64 instruction emulation (FP16, JSCVT, FRINTTS, FCMA,
// BF16, AES, SHA, dot product, RDM, LSE, PAuth) through the SIGILL path, and checks the complete state afterwards:
// x0-x28 (but x18), NZCV, FPCR, FPSR, all 32 SIMD&FP registers (each seeded with its own pattern) and memory.
// FPSR starts with DZC set, which no case raises, so that the flags an emulation raises must be added to the
// thread's FPSR, not replace it; FPCR must come back as it was.
//
// The expected values are constants worked out from the Arm Architecture Reference Manual's description of each
// instruction, or computed here with integer code: this file must be built for the Armv8.0 baseline
// (-mcpu=generic), so the compiler uses none of the instructions under test. The AES and SHA-256 cases run whole
// blocks and compare them with the FIPS-197 (Appendix C.1) and FIPS 180-2 (Appendix B.1, "abc") test vectors.
//
// Then: the same cases from several threads at once, each with its own FPCR rounding mode; multithreaded LSE
// loops (LDADDAL, CASAL, SWPAL, CASPAL) that must give exact counts; CASP reads with a failing compare while
// another thread updates the pair, which must never see two different halves; and the cost per instruction of
// an emulated (FP16 FADD) and a patched (SDOT) entry, printed for information.
//
// Run it with and without DARLING_ARM64_INSN_EMU=trap; it prints PASS or FAIL.

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef unsigned __int128 u128;

struct gstate
{
	uint64_t x[31]; // x18, x29 and x30 are not loaded or stored
	uint64_t nzcv;
	uint64_t fpcr;
	uint64_t fpsr;
	u128 v[32];
};

_Static_assert(__builtin_offsetof(struct gstate, nzcv) == 248, "layout shared with groups-cases.S");
_Static_assert(__builtin_offsetof(struct gstate, fpcr) == 256, "layout shared with groups-cases.S");
_Static_assert(__builtin_offsetof(struct gstate, fpsr) == 264, "layout shared with groups-cases.S");
_Static_assert(__builtin_offsetof(struct gstate, v) == 272, "layout shared with groups-cases.S");

#define FPSR_IOC 0x01u
#define FPSR_DZC 0x02u
#define FPSR_IXC 0x10u
#define FPSR_QC 0x08000000u
#define FPCR_RP 0x00400000u
#define FPCR_RM 0x00800000u
#define FPCR_FZ 0x01000000u
#define NZCV_SEED 0xa0000000u

// memory the LSE and LDRAA cases work on
static uint64_t memory[8] __attribute__((aligned(64)));

struct gcase
{
	const char* name;
	void (*run)(struct gstate*);
	// changes the seeded state and memory to the case's inputs
	void (*setup)(struct gstate*);
	// changes a copy of the inputs to what the instruction leaves
	void (*expect)(struct gstate*, uint64_t* mem);
	// SIMD&FP registers whose value afterwards is not checked (scratch of a multi-instruction case)
	uint32_t v_unchecked;
};

static u128 vbytes(const uint8_t b[16])
{
	u128 v = 0;
	for (int i = 15; i >= 0; i--)
		v = (v << 8) | b[i];
	return v;
}

static u128 v64(uint64_t hi, uint64_t lo) { return ((u128) hi << 64) | lo; }

static u128 vlanes16(const uint16_t h[8])
{
	u128 v = 0;
	for (int i = 7; i >= 0; i--)
		v = (v << 16) | h[i];
	return v;
}

static u128 vlanes32(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	return ((u128) d << 96) | ((u128) c << 64) | ((u128) b << 32) | a;
}

static uint32_t lane32(u128 v, int i) { return (uint32_t) (v >> (32 * i)); }
static uint16_t lane16(u128 v, int i) { return (uint16_t) (v >> (16 * i)); }
static uint8_t lane8(u128 v, int i) { return (uint8_t) (v >> (8 * i)); }

static void seed(struct gstate* s)
{
	memset(s, 0, sizeof(*s));
	for (int i = 0; i < 31; i++)
		s->x[i] = 0x0101010101010101ull * (uint64_t) (i + 1) ^ 0x8000000000000000ull;
	s->x[18] = s->x[29] = s->x[30] = 0;
	for (int r = 0; r < 32; r++)
	{
		uint8_t b[16];
		for (int i = 0; i < 16; i++)
			b[i] = (uint8_t) (r * 16 + i + 0x40);
		s->v[r] = vbytes(b);
	}
	s->nzcv = NZCV_SEED;
	s->fpcr = 0;
	s->fpsr = FPSR_DZC;
	for (int i = 0; i < 8; i++)
		memory[i] = 0x5a5a5a5a00000000ull | (uint64_t) i;
}

// ---- FEAT_FP16 -------------------------------------------------------------------------------------------------

// 1.0 + 2^-24 (the smallest subnormal half): inexact; round to nearest gives 1.0, round up the next half above 1.0.
// FPCR.FZ only applies to single and double precision (half precision has FZ16), so it must not flush the operand.
static void fadd_h_setup(struct gstate* s)
{
	s->v[1] = 0x3c00;
	s->v[2] = 0x0001;
}

static void fadd_h_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[0] = (s->fpcr & (FPCR_RP | FPCR_RM)) == FPCR_RP ? 0x3c01 : 0x3c00;
	s->fpsr |= FPSR_IXC;
}

static void fadd_h_rp_setup(struct gstate* s) { fadd_h_setup(s); s->fpcr = FPCR_RP; }
static void fadd_h_fz_setup(struct gstate* s) { fadd_h_setup(s); s->fpcr = FPCR_RP | FPCR_FZ; }
static void fadd_h_rm_setup(struct gstate* s) { fadd_h_setup(s); s->fpcr = FPCR_RM; }

// {1, 2, -1.5, 0.5} + {2, 0.5, 1.5, 0.25} = {3, 2.5, +0, 0.75}, exact; the upper 64 bits are cleared
static void fadd_4h_setup(struct gstate* s)
{
	s->v[4] = v64(0x1111111111111111ull, 0x3800be0040003c00ull);
	s->v[5] = v64(0x2222222222222222ull, 0x34003e0038004000ull);
}

static void fadd_4h_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[3] = 0x3a00000041004200ull;
}

static void fneg_h_setup(struct gstate* s) { s->v[7] = v64(0x7777, 0x123400003c00ull); }
static void fneg_h_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->v[6] = 0xbc00; }

// -2.5 to a 32-bit integer, rounding towards zero: -2, inexact; the upper half of x0 is cleared
static void fcvtzs_w_h_setup(struct gstate* s) { s->v[1] = v64(0xffff, 0xffffffffffffc100ull); }
static void fcvtzs_w_h_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->x[0] = 0xfffffffeull;
	s->fpsr |= FPSR_IXC;
}

// 2049 (from w3; the upper half of x3 is ignored) to half precision: 2048 to nearest, 2050 rounding up; inexact
static void scvtf_h_w_setup(struct gstate* s) { s->x[3] = 0xdead000000000801ull; }
static void scvtf_h_w_rp_setup(struct gstate* s) { s->x[3] = 0xdead000000000801ull; s->fpcr = FPCR_RP; }
static void scvtf_h_w_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[2] = s->fpcr == FPCR_RP ? 0x6801 : 0x6800;
	s->fpsr |= FPSR_IXC;
}

// ---- FEAT_JSCVT, FEAT_FRINTTS, FEAT_FCMA, FEAT_BF16 --------------------------------------------------------------

// FJCVTZS: -3.75 gives -3 (inexact, Z clear); 7.0 gives 7 (exact, Z set). NZCV becomes 0:Z:0:0.
static void fjcvtzs_setup(struct gstate* s) { s->v[5] = v64(0x5555, 0xc00e000000000000ull); }
static void fjcvtzs_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->x[4] = 0xfffffffdull;
	s->nzcv = 0;
	s->fpsr |= FPSR_IXC;
}

static void fjcvtzs_exact_setup(struct gstate* s) { s->v[5] = 0x401c000000000000ull; }
static void fjcvtzs_exact_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->x[4] = 7;
	s->nzcv = 0x40000000u;
}

// FRINT32Z 2.7 = 2.0, inexact
static void frint32z_setup(struct gstate* s) { s->v[7] = v64(0x7777, 0x400599999999999aull); }
static void frint32z_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[6] = 0x4000000000000000ull;
	s->fpsr |= FPSR_IXC;
}

// FRINT32X 2.25 rounding up (FPCR) = 3.0, inexact
static void frint32x_setup(struct gstate* s) { s->v[9] = v64(0x9999, 0x9999999940100000ull); s->fpcr = FPCR_RP; }
static void frint32x_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[8] = 0x40400000u;
	s->fpsr |= FPSR_IXC;
}

// FRINT64Z 1e19, out of the 64-bit range: the most negative 64-bit integer, -2^63, and Invalid Operation
static void frint64z_setup(struct gstate* s) { s->v[11] = 0x43e158e460913d00ull; }
static void frint64z_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[10] = 0xc3e0000000000000ull;
	s->fpsr |= FPSR_IOC;
}

// FCADD #90: re = a.re - b.im, im = a.im + b.re; {1, 2, 3, 4}, {10, 20, 30, 40} -> {-19, 12, -37, 34}
static void fcadd_setup(struct gstate* s)
{
	s->v[13] = vlanes32(0x3f800000u, 0x40000000u, 0x40400000u, 0x40800000u);
	s->v[14] = vlanes32(0x41200000u, 0x41a00000u, 0x41f00000u, 0x42200000u);
}
static void fcadd_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[12] = vlanes32(0xc1980000u, 0x41400000u, 0xc2140000u, 0x42080000u);
}

// FCMLA #0: d.re += n.re * m.re, d.im += n.re * m.im; d {1, 1, 1, 1}, n {2, 3, 4, 5}, m {10, 20, 30, 40}
// -> {21, 41, 121, 161}
static void fcmla_setup(struct gstate* s)
{
	s->v[15] = vlanes32(0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u);
	s->v[16] = vlanes32(0x40000000u, 0x40400000u, 0x40800000u, 0x40a00000u);
	s->v[17] = vlanes32(0x41200000u, 0x41a00000u, 0x41f00000u, 0x42200000u);
}
static void fcmla_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[15] = vlanes32(0x41a80000u, 0x42240000u, 0x42f20000u, 0x43210000u);
}

// BFCVT: 0x3f818000 lies halfway between the BFloat16 values 0x3f81 and 0x3f82; to nearest even: 0x3f82, inexact
static void bfcvt_setup(struct gstate* s) { s->v[19] = v64(0x1919, 0x191919193f818000ull); }
static void bfcvt_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[18] = 0x3f82;
	s->fpsr |= FPSR_IXC;
}

static void bfcvt_exact_setup(struct gstate* s) { s->v[19] = 0x3f800000u; }
static void bfcvt_exact_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->v[18] = 0x3f80; }

// BFMLALB: d[i] += n[2i] * m[2i] (the even BFloat16 elements); 1 + 2 * 3 = 7 in every lane, the odd ones unused
static void bfmlalb_setup(struct gstate* s)
{
	static const uint16_t n[8] = { 0x4000, 0x4100, 0x4000, 0x4100, 0x4000, 0x4100, 0x4000, 0x4100 };
	static const uint16_t m[8] = { 0x4040, 0x3f80, 0x4040, 0x3f80, 0x4040, 0x3f80, 0x4040, 0x3f80 };
	s->v[20] = vlanes32(0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u);
	s->v[21] = vlanes16(n);
	s->v[22] = vlanes16(m);
}
static void bfmlalb_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[20] = vlanes32(0x40e00000u, 0x40e00000u, 0x40e00000u, 0x40e00000u);
}

// ---- FEAT_AES, FEAT_SHA1, FEAT_SHA256 --------------------------------------------------------------------------

static uint8_t sbox[256];

static uint8_t gmul(uint8_t a, uint8_t b)
{
	uint8_t p = 0;
	while (b)
	{
		if (b & 1)
			p ^= a;
		a = (uint8_t) ((a << 1) ^ ((a & 0x80) ? 0x1b : 0));
		b >>= 1;
	}
	return p;
}

static uint8_t rotl8(uint8_t x, int n) { return (uint8_t) ((x << n) | (x >> (8 - n))); }

// FIPS-197 5.1.1: the multiplicative inverse in GF(2^8), then the affine transformation
static void make_sbox(void)
{
	for (int x = 0; x < 256; x++)
	{
		uint8_t inv = 0;
		for (int y = 1; y < 256 && x != 0; y++)
		{
			if (gmul((uint8_t) x, (uint8_t) y) == 1)
			{
				inv = (uint8_t) y;
				break;
			}
		}
		sbox[x] = inv ^ rotl8(inv, 1) ^ rotl8(inv, 2) ^ rotl8(inv, 3) ^ rotl8(inv, 4) ^ 0x63;
	}
}

// AESE: ShiftRows(SubBytes(d XOR n)), byte r + 4c of the register being row r, column c of the AES state
static u128 aese_model(u128 d, u128 n)
{
	uint8_t in[16], out[16];
	for (int i = 0; i < 16; i++)
		in[i] = sbox[lane8(d ^ n, i)];
	for (int r = 0; r < 4; r++)
		for (int c = 0; c < 4; c++)
			out[r + 4 * c] = in[r + 4 * ((c + r) % 4)];
	return vbytes(out);
}

static void aese_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[23] = aese_model(s->v[23], s->v[24]);
}

// FIPS-197 Appendix C.1 (AES-128)
static const uint8_t aes_key[16] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f };
static const uint8_t aes_plain[16] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
	0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff };
static const uint8_t aes_cipher[16] = { 0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30,
	0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a };

// FIPS-197 5.2, into v1-v11
static void aes_round_keys(struct gstate* s)
{
	uint8_t rk[176];
	uint8_t rcon = 1;
	memcpy(rk, aes_key, 16);
	for (int i = 16; i < 176; i += 4)
	{
		uint8_t t[4] = { rk[i - 4], rk[i - 3], rk[i - 2], rk[i - 1] };
		if (i % 16 == 0)
		{
			uint8_t t0 = t[0];
			t[0] = sbox[t[1]] ^ rcon;
			t[1] = sbox[t[2]];
			t[2] = sbox[t[3]];
			t[3] = sbox[t0];
			rcon = gmul(rcon, 2);
		}
		for (int j = 0; j < 4; j++)
			rk[i + j] = rk[i - 16 + j] ^ t[j];
	}
	for (int r = 0; r < 11; r++)
		s->v[1 + r] = vbytes(rk + 16 * r);
}

static void aes128_setup(struct gstate* s)
{
	aes_round_keys(s);
	s->v[0] = vbytes(aes_plain);
}
static void aes128_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->v[0] = vbytes(aes_cipher); }

static void aes128_dec_setup(struct gstate* s)
{
	aes_round_keys(s);
	s->v[0] = vbytes(aes_cipher);
}
static void aes128_dec_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->v[0] = vbytes(aes_plain); }

// SHA1H: ROL(x, 30); the rest of the register is cleared
static void sha1h_setup(struct gstate* s) { s->v[26] = v64(0x2626, 0x2626262612345679ull); }
static void sha1h_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	uint32_t x = 0x12345679u;
	s->v[25] = (uint32_t) ((x << 30) | (x >> 2));
}

// FIPS 180-4 4.2.2 and 5.3.3: the constants are the first 32 bits of the fractional parts of the cube roots of
// the first 64 primes and of the square roots of the first 8, computed here with integer roots.
static uint64_t iroot(u128 n, int k)
{
	uint64_t lo = 0, hi = 1ull << 40;
	while (lo < hi)
	{
		uint64_t mid = lo + (hi - lo + 1) / 2;
		u128 p = (u128) mid * mid;
		if (k == 3)
			p *= mid;
		if (p <= n)
			lo = mid;
		else
			hi = mid - 1;
	}
	return lo;
}

static void sha256_setup(struct gstate* s)
{
	uint32_t k[64], h[8];
	int primes = 0;
	for (unsigned p = 2; primes < 64; p++)
	{
		bool prime = true;
		for (unsigned d = 2; d * d <= p; d++)
			prime = prime && p % d != 0;
		if (!prime)
			continue;
		k[primes] = (uint32_t) iroot((u128) p << 96, 3);
		if (primes < 8)
			h[primes] = (uint32_t) iroot((u128) p << 64, 2);
		primes++;
	}
	s->v[0] = vlanes32(h[0], h[1], h[2], h[3]);
	s->v[1] = vlanes32(h[4], h[5], h[6], h[7]);
	s->v[8] = s->v[0];
	s->v[9] = s->v[1];
	// "abc", padded: W0 = 0x61626380, W15 = 24 (the length in bits)
	s->v[2] = vlanes32(0x61626380u, 0, 0, 0);
	s->v[3] = 0;
	s->v[4] = 0;
	s->v[5] = vlanes32(0, 0, 0, 24);
	for (int i = 0; i < 16; i++)
		s->v[16 + i] = vlanes32(k[4 * i], k[4 * i + 1], k[4 * i + 2], k[4 * i + 3]);
}

// FIPS 180-2 Appendix B.1
static void sha256_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->v[0] = vlanes32(0xba7816bfu, 0x8f01cfeau, 0x414140deu, 0x5dae2223u);
	s->v[1] = vlanes32(0xb00361a3u, 0x96177a9cu, 0xb410ff61u, 0xf20015adu);
}

// ---- FEAT_DotProd, FEAT_RDM ------------------------------------------------------------------------------------

static void sdot_setup(struct gstate* s)
{
	uint8_t n[16], m[16];
	for (int i = 0; i < 16; i++)
	{
		n[i] = (uint8_t) (i * 37 - 100);
		m[i] = (uint8_t) (i * -23 + 127);
	}
	n[0] = 0x80;
	m[0] = 0x80;
	s->v[28] = vbytes(n);
	s->v[29] = vbytes(m);
}

static void sdot_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	uint32_t r[4];
	for (int i = 0; i < 4; i++)
	{
		int32_t sum = (int32_t) lane32(s->v[27], i);
		for (int j = 0; j < 4; j++)
			sum += (int8_t) lane8(s->v[28], 4 * i + j) * (int8_t) lane8(s->v[29], 4 * i + j);
		r[i] = (uint32_t) sum;
	}
	s->v[27] = vlanes32(r[0], r[1], r[2], r[3]);
}

// lane 0 saturates (0x7fff + 0x7fff * 0x7fff), so QC is set
static void sqrdmlah_setup(struct gstate* s)
{
	static const uint16_t a[8] = { 0x7fff, 0x0100, 0x8000, 0x1234, 0xffff, 0x0000, 0x4000, 0xc000 };
	static const uint16_t n[8] = { 0x7fff, 0x4000, 0x8000, 0x7000, 0x0001, 0x8001, 0x4000, 0x4000 };
	static const uint16_t m[8] = { 0x7fff, 0x4000, 0x7fff, 0x9000, 0x7fff, 0x7fff, 0xc000, 0x4000 };
	s->v[30] = vlanes16(a);
	s->v[31] = vlanes16(n);
	s->v[0] = vlanes16(m);
}

static void sqrdmlah_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	uint16_t r[8];
	for (int i = 0; i < 8; i++)
	{
		int64_t a = (int16_t) lane16(s->v[30], i), n = (int16_t) lane16(s->v[31], i), m = (int16_t) lane16(s->v[0], i);
		int64_t v = ((a << 16) + 2 * n * m + (1 << 15)) >> 16;
		if (v > 32767 || v < -32768)
		{
			v = v > 0 ? 32767 : -32768;
			s->fpsr |= FPSR_QC;
		}
		r[i] = (uint16_t) v;
	}
	s->v[30] = vlanes16(r);
}

// ---- FEAT_LSE --------------------------------------------------------------------------------------------------

static void casal_setup(struct gstate* s)
{
	memory[2] = 0x1111222233334444ull;
	s->x[5] = 0x1111222233334444ull;
	s->x[6] = 0x9999888877776666ull;
	s->x[7] = (uintptr_t) &memory[2];
}
static void casal_expect(struct gstate* s, uint64_t* mem) { mem[2] = 0x9999888877776666ull; (void) s; }

static void casal_fail_setup(struct gstate* s) { casal_setup(s); s->x[5] = 0x1111222233334445ull; }
static void casal_fail_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->x[5] = 0x1111222233334444ull; }

// LDADDAL Ws, Wt: w8 is added, the old value goes to w9 (zero-extended); the upper half of the doubleword stays
static void ldaddal_setup(struct gstate* s)
{
	memory[3] = 0x77777777fffffff0ull;
	s->x[8] = 0xffffffff00000020ull;
	s->x[10] = (uintptr_t) &memory[3];
}
static void ldaddal_expect(struct gstate* s, uint64_t* mem)
{
	mem[3] = 0x7777777700000010ull;
	s->x[9] = 0xfffffff0ull;
}

static void caspal_setup(struct gstate* s)
{
	memory[4] = 0xaaaa0000aaaa0000ull;
	memory[5] = 0xbbbb0000bbbb0000ull;
	s->x[12] = memory[4];
	s->x[13] = memory[5];
	s->x[14] = 0x1414141414141414ull;
	s->x[15] = 0x1515151515151515ull;
	s->x[16] = (uintptr_t) &memory[4];
}
static void caspal_expect(struct gstate* s, uint64_t* mem)
{
	(void) s;
	mem[4] = 0x1414141414141414ull;
	mem[5] = 0x1515151515151515ull;
}

// the second half differs: no store, the pair is read into x12, x13
static void caspal_fail_setup(struct gstate* s) { caspal_setup(s); s->x[13] = 0; }
static void caspal_fail_expect(struct gstate* s, uint64_t* mem)
{
	(void) mem;
	s->x[12] = 0xaaaa0000aaaa0000ull;
	s->x[13] = 0xbbbb0000bbbb0000ull;
}

// ---- FEAT_PAuth: as if PAC were disabled -----------------------------------------------------------------------

static void unchanged(struct gstate* s, uint64_t* mem) { (void) s; (void) mem; }
static void pacga_expect(struct gstate* s, uint64_t* mem) { (void) mem; s->x[3] = 0; }
static void ldraa_setup(struct gstate* s) { s->x[7] = (uintptr_t) &memory[0]; }
static void ldraa_expect(struct gstate* s, uint64_t* mem) { s->x[6] = mem[2]; }

// ----------------------------------------------------------------------------------------------------------------

// explicit symbol names, the same for Mach-O and ELF builds
#define CASE_FN(name) extern void case_##name(struct gstate*) __asm__("_case_" #name);
#define ALL_CASES(X) \
	X(fadd_h) X(fadd_4h) X(fneg_h) X(fcvtzs_w_h) X(scvtf_h_w) X(fjcvtzs) X(frint32z_d) X(frint32x_s) X(frint64z_d) \
	X(fcadd_90) X(fcmla_0) X(bfcvt) X(bfmlalb) X(aese) X(sha1h) X(sdot) X(sqrdmlah) X(casal_x) X(ldaddal_w) \
	X(caspal) X(pacia) X(pacga) X(ldraa) X(xpaci) X(aes128) X(aes128_dec) X(sha256)
ALL_CASES(CASE_FN)

static void no_setup(struct gstate* s) { (void) s; }

#define V_SHA256_SCRATCH 0xfcu // v2-v7
#define V_AES_DEC_SCRATCH 0x1ff000u // v12-v20

static const struct gcase cases[] = {
	{ "fadd h (nearest)", case_fadd_h, fadd_h_setup, fadd_h_expect, 0 },
	{ "fadd h (up)", case_fadd_h, fadd_h_rp_setup, fadd_h_expect, 0 },
	{ "fadd h (up, FZ)", case_fadd_h, fadd_h_fz_setup, fadd_h_expect, 0 },
	{ "fadd h (down)", case_fadd_h, fadd_h_rm_setup, fadd_h_expect, 0 },
	{ "fadd 4h", case_fadd_4h, fadd_4h_setup, fadd_4h_expect, 0 },
	{ "fneg h", case_fneg_h, fneg_h_setup, fneg_h_expect, 0 },
	{ "fcvtzs w, h", case_fcvtzs_w_h, fcvtzs_w_h_setup, fcvtzs_w_h_expect, 0 },
	{ "scvtf h, w (nearest)", case_scvtf_h_w, scvtf_h_w_setup, scvtf_h_w_expect, 0 },
	{ "scvtf h, w (up)", case_scvtf_h_w, scvtf_h_w_rp_setup, scvtf_h_w_expect, 0 },
	{ "fjcvtzs (inexact)", case_fjcvtzs, fjcvtzs_setup, fjcvtzs_expect, 0 },
	{ "fjcvtzs (exact)", case_fjcvtzs, fjcvtzs_exact_setup, fjcvtzs_exact_expect, 0 },
	{ "frint32z d", case_frint32z_d, frint32z_setup, frint32z_expect, 0 },
	{ "frint32x s (up)", case_frint32x_s, frint32x_setup, frint32x_expect, 0 },
	{ "frint64z d (out of range)", case_frint64z_d, frint64z_setup, frint64z_expect, 0 },
	{ "fcadd #90", case_fcadd_90, fcadd_setup, fcadd_expect, 0 },
	{ "fcmla #0", case_fcmla_0, fcmla_setup, fcmla_expect, 0 },
	{ "bfcvt (tie)", case_bfcvt, bfcvt_setup, bfcvt_expect, 0 },
	{ "bfcvt (exact)", case_bfcvt, bfcvt_exact_setup, bfcvt_exact_expect, 0 },
	{ "bfmlalb", case_bfmlalb, bfmlalb_setup, bfmlalb_expect, 0 },
	{ "aese", case_aese, no_setup, aese_expect, 0 },
	{ "sha1h", case_sha1h, sha1h_setup, sha1h_expect, 0 },
	{ "sdot", case_sdot, sdot_setup, sdot_expect, 0 },
	{ "sqrdmlah 8h", case_sqrdmlah, sqrdmlah_setup, sqrdmlah_expect, 0 },
	{ "casal (match)", case_casal_x, casal_setup, casal_expect, 0 },
	{ "casal (no match)", case_casal_x, casal_fail_setup, casal_fail_expect, 0 },
	{ "ldaddal w", case_ldaddal_w, ldaddal_setup, ldaddal_expect, 0 },
	{ "caspal (match)", case_caspal, caspal_setup, caspal_expect, 0 },
	{ "caspal (no match)", case_caspal, caspal_fail_setup, caspal_fail_expect, 0 },
	{ "pacia", case_pacia, no_setup, unchanged, 0 },
	{ "pacga", case_pacga, no_setup, pacga_expect, 0 },
	{ "ldraa", case_ldraa, ldraa_setup, ldraa_expect, 0 },
	{ "xpaci", case_xpaci, no_setup, unchanged, 0 },
	{ "aes-128 FIPS-197 C.1", case_aes128, aes128_setup, aes128_expect, 0 },
	{ "aes-128 decrypt FIPS-197 C.1", case_aes128_dec, aes128_dec_setup, aes128_dec_expect, V_AES_DEC_SCRATCH },
	{ "sha-256 \"abc\" FIPS 180-2 B.1", case_sha256, sha256_setup, sha256_expect, V_SHA256_SCRATCH },
};

#define NCASES (sizeof(cases) / sizeof(cases[0]))
#define RUNS 5

static void print_v(const char* what, int r, u128 v)
{
	fprintf(stderr, "    %s v%d = %016llx%016llx\n", what, r, (unsigned long long) (v >> 64), (unsigned long long) v);
}

// with mem NULL, memory is not compared (cases running in several threads at once)
static bool check(const char* name, const struct gstate* got, const struct gstate* want, uint32_t v_unchecked,
	const uint64_t* mem, const uint64_t* want_mem)
{
	bool ok = true;
	for (int i = 0; i < 29; i++)
	{
		if (i != 18 && got->x[i] != want->x[i])
		{
			fprintf(stderr, "  %s: x%d = %016llx, expected %016llx\n", name, i, (unsigned long long) got->x[i],
				(unsigned long long) want->x[i]);
			ok = false;
		}
	}
	if ((got->nzcv & 0xf0000000u) != want->nzcv)
	{
		fprintf(stderr, "  %s: NZCV = %08llx, expected %08llx\n", name, (unsigned long long) got->nzcv,
			(unsigned long long) want->nzcv);
		ok = false;
	}
	if (got->fpcr != want->fpcr)
	{
		fprintf(stderr, "  %s: FPCR = %08llx, expected %08llx\n", name, (unsigned long long) got->fpcr,
			(unsigned long long) want->fpcr);
		ok = false;
	}
	if (got->fpsr != want->fpsr)
	{
		fprintf(stderr, "  %s: FPSR = %08llx, expected %08llx\n", name, (unsigned long long) got->fpsr,
			(unsigned long long) want->fpsr);
		ok = false;
	}
	for (int r = 0; r < 32; r++)
	{
		if (!(v_unchecked & (1u << r)) && got->v[r] != want->v[r])
		{
			fprintf(stderr, "  %s:\n", name);
			print_v("got     ", r, got->v[r]);
			print_v("expected", r, want->v[r]);
			ok = false;
		}
	}
	for (int i = 0; mem != NULL && i < 8; i++)
	{
		if (mem[i] != want_mem[i])
		{
			fprintf(stderr, "  %s: memory[%d] = %016llx, expected %016llx\n", name, i, (unsigned long long) mem[i],
				(unsigned long long) want_mem[i]);
			ok = false;
		}
	}
	return ok;
}

static bool run_case(const struct gcase* c)
{
	struct gstate in, got, want;
	uint64_t want_mem[8];

	seed(&in);
	c->setup(&in);
	want = in;
	memcpy(want_mem, memory, sizeof(want_mem));
	c->expect(&want, want_mem);
	got = in;
	c->run(&got);
	return check(c->name, &got, &want, c->v_unchecked, memory, want_mem);
}

// ---- several threads at once, each with its own FPCR -----------------------------------------------------------

#define THREADS 4
#define THREAD_RUNS 200

static const struct gcase* thread_cases[THREADS];
static int thread_failures[THREADS];

static void* thread_main(void* arg)
{
	int t = (int) (intptr_t) arg;
	const struct gcase* c = thread_cases[t];
	for (int i = 0; i < THREAD_RUNS && thread_failures[t] < 3; i++)
	{
		struct gstate in, got, want;
		memset(&in, 0, sizeof(in));
		for (int r = 0; r < 31; r++)
			in.x[r] = 0x0101010101010101ull * (uint64_t) (r + 1) ^ ((uint64_t) t << 60);
		in.x[18] = 0;
		for (int r = 0; r < 32; r++)
			in.v[r] = v64(0x1000000000000000ull * (uint64_t) t + (uint64_t) r, (uint64_t) i * 0x10001 + (uint64_t) r);
		in.nzcv = NZCV_SEED;
		in.fpsr = FPSR_DZC;
		c->setup(&in);
		want = in;
		c->expect(&want, NULL);
		got = in;
		c->run(&got);
		if (!check(c->name, &got, &want, c->v_unchecked, NULL, NULL))
			thread_failures[t]++;
	}
	return NULL;
}

static bool run_threads(void)
{
	pthread_t threads[THREADS];
	bool ok = true;

	// emulated on every fault, under each thread's own rounding mode, and a patched entry
	thread_cases[0] = &cases[0]; // fadd h, to nearest
	thread_cases[1] = &cases[1]; // fadd h, up
	thread_cases[2] = &cases[3]; // fadd h, down
	thread_cases[3] = &cases[22]; // sqrdmlah (stub with SIMD scratch registers)

	for (int t = 0; t < THREADS; t++)
		pthread_create(&threads[t], NULL, thread_main, (void*) (intptr_t) t);
	for (int t = 0; t < THREADS; t++)
	{
		pthread_join(threads[t], NULL);
		if (thread_failures[t] != 0)
		{
			printf("FAIL threads: %s\n", thread_cases[t]->name);
			ok = false;
		}
	}
	if (ok)
		printf("ok threads (%d threads x %d runs, per-thread FPCR)\n", THREADS, THREAD_RUNS);
	return ok;
}

// ---- LSE stress ------------------------------------------------------------------------------------------------

extern void stress_ldaddal(uint64_t* counter, long n) __asm__("_stress_ldaddal");
extern void stress_casal(uint64_t* counter, long n) __asm__("_stress_casal");
extern void stress_swpal(uint32_t* lock, uint64_t* counter, long n) __asm__("_stress_swpal");
extern void stress_caspal(uint64_t pair[2], long n) __asm__("_stress_caspal");
extern long stress_casp_read(uint64_t pair[2], long n) __asm__("_stress_casp_read");

static struct
{
	uint64_t ldadd __attribute__((aligned(64)));
	uint64_t cas __attribute__((aligned(64)));
	uint32_t lock __attribute__((aligned(64)));
	uint64_t locked_counter __attribute__((aligned(64)));
	uint64_t pair[2] __attribute__((aligned(64)));
} shared;

static long stress_n;
static long torn_reads;

static void* stress_main(void* arg)
{
	int which = (int) (intptr_t) arg;
	switch (which)
	{
		case 0: stress_ldaddal(&shared.ldadd, stress_n); break;
		case 1: stress_casal(&shared.cas, stress_n); break;
		case 2: stress_swpal(&shared.lock, &shared.locked_counter, stress_n); break;
		case 3: stress_caspal(shared.pair, stress_n); break;
		case 4: __atomic_fetch_add(&torn_reads, stress_casp_read(shared.pair, stress_n), __ATOMIC_RELAXED); break;
	}
	return NULL;
}

#define STRESS_THREADS 4

static bool run_stress(bool trap)
{
	pthread_t threads[5][STRESS_THREADS];
	bool ok = true;
	uint64_t want;

	stress_n = trap ? 5000 : 200000;
	want = (uint64_t) stress_n * STRESS_THREADS;

	for (int w = 0; w < 5; w++)
		for (int t = 0; t < STRESS_THREADS; t++)
			pthread_create(&threads[w][t], NULL, stress_main, (void*) (intptr_t) w);
	for (int w = 0; w < 5; w++)
		for (int t = 0; t < STRESS_THREADS; t++)
			pthread_join(threads[w][t], NULL);

	printf("%s lse stress: ldaddal %llu, casal %llu, swpal lock %llu, caspal %llu/%llu, expected %llu each; "
		"torn casp reads %ld of %ld\n",
		(shared.ldadd == want && shared.cas == want && shared.locked_counter == want && shared.pair[0] == want
			&& shared.pair[1] == want && torn_reads == 0) ? "ok" : "FAIL",
		(unsigned long long) shared.ldadd, (unsigned long long) shared.cas,
		(unsigned long long) shared.locked_counter, (unsigned long long) shared.pair[0],
		(unsigned long long) shared.pair[1], (unsigned long long) want, torn_reads, stress_n * STRESS_THREADS);
	ok = shared.ldadd == want && shared.cas == want && shared.locked_counter == want && shared.pair[0] == want
		&& shared.pair[1] == want && torn_reads == 0;
	return ok;
}

// ---- timing ----------------------------------------------------------------------------------------------------

extern void bench_fadd_h(long n) __asm__("_bench_fadd_h");
extern void bench_fadd_s(long n) __asm__("_bench_fadd_s");
extern void bench_sdot(long n) __asm__("_bench_sdot");

static double seconds(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static double time_loop(void (*fn)(long), long n)
{
	double best = 1e9;
	for (int i = 0; i < 3; i++)
	{
		double t0 = seconds();
		fn(n);
		double t = seconds() - t0;
		if (t < best)
			best = t;
	}
	return best;
}

static void run_timing(void)
{
	const long n = 1000;
	double h = time_loop(bench_fadd_h, n), s = time_loop(bench_fadd_s, n), d = time_loop(bench_sdot, n * 100);
	printf("timing: fadd h %.2f us per instruction (fadd s %.3f us), sdot %.3f us per instruction\n",
		(h - s) / n * 1e6, s / n * 1e6, d / (n * 100) * 1e6);
}

int main(void)
{
	const char* mode = getenv("DARLING_ARM64_INSN_EMU");
	bool trap = mode != NULL && strcmp(mode, "trap") == 0;
	unsigned failures = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	make_sbox();
	if (sbox[0x00] != 0x63 || sbox[0x01] != 0x7c || sbox[0x53] != 0xed)
	{
		printf("FAIL: S-box\n");
		return 1;
	}

	for (unsigned c = 0; c < NCASES; c++)
	{
		bool ok = true;
		for (int run = 0; run < RUNS && ok; run++)
			ok = run_case(&cases[c]);
		printf("%s %s\n", ok ? "ok" : "FAIL", cases[c].name);
		if (!ok)
			failures++;
	}

	if (!run_threads())
		failures++;
	if (!run_stress(trap))
		failures++;
	run_timing();

	printf("%s (%u of %u failed, mode %s)\n", failures ? "FAIL" : "PASS", failures, (unsigned) NCASES + 2,
		mode ? mode : "default");
	return failures ? 1 : 0;
}
