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

// Runs every FEAT_LRCPC and FEAT_LRCPC2 instruction case of insn-cases.S and compares the complete register,
// flag, stack and memory state afterwards with what the Arm Architecture Reference Manual says the instruction
// does, computed here with plain C (this file must be built for the Armv8.0 baseline, -mcpu=generic, so that the
// compiler uses none of the instructions under test).
//
// Each case runs several times: on a host without the instructions, the first run faults and Darling patches the
// site, the later runs execute the patch. A second test runs sites from several threads at once, so that they
// fault on them together. With DARLING_ARM64_INSN_EMU=trap every run is emulated instead.
//
// On a host with the instructions nothing faults and the same checks pass.

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct insn_state
{
	uint64_t x[31];   // x18, x29 and x30 are not used
	uint64_t nzcv;
	uint8_t stack[256];   // at SP while the instruction runs
	uint8_t redzone[128]; // the 128 bytes below SP
};

_Static_assert(__builtin_offsetof(struct insn_state, nzcv) == 248, "layout shared with insn-cases.S");
_Static_assert(__builtin_offsetof(struct insn_state, stack) == 256, "layout shared with insn-cases.S");
_Static_assert(__builtin_offsetof(struct insn_state, redzone) == 512, "layout shared with insn-cases.S");

enum op { LOAD, STORE };
enum patch { IN_PLACE, STUB };

struct insn_case
{
	const char* name;
	void (*run)(struct insn_state*);
	const uint32_t* site;
	enum op op;
	unsigned size;    // log2 of the access size
	bool sign, to64;  // loads: sign-extended, and to a 64-bit register
	unsigned rt, rn;  // 31: zero register for rt, SP for rn
	int offset;
	uint64_t value;   // the value in memory before a load, in rt before a store
	enum patch patch; // how Darling replaces it on a host without the instruction
};

#define CASE_FN(name) \
	extern void case_##name(struct insn_state*); \
	extern const uint32_t site_##name[];

#define CASES(X) \
	X(ldaprb_w0_x1) X(ldaprh_w5_x7) X(ldapr_w9_x9) X(ldapr_x20_x2) X(ldapr_x17_sp) X(ldaprb_wzr_x3) X(ldaprh_w16_sp) \
	X(ldapurb_w4_x3_m5) X(ldapurb_w4_x3_255) X(ldapurh_w10_x10_m2) X(ldapur_w11_x12_4) X(ldapur_x13_x14_m256) \
	X(ldapur_x15_sp_16) X(ldapur_x15_sp_m8) X(ldapur_w0_x1_0) X(ldapursb_w2_x3_1) X(ldapursb_x2_x3_m1) \
	X(ldapursb_x6_x6_3) X(ldapursh_w7_x8_m2) X(ldapursh_x9_sp_2) X(ldapursw_x10_x11_4) X(ldapursw_x12_x12_m4) \
	X(ldapursb_w24_x25_0) X(ldapur_xzr_x3_8) X(ldapurb_wzr_sp_m16) X(ldapur_x16_x17_m16) X(ldapur_w17_sp_m128) \
	X(stlurb_w0_x1_1) X(stlurh_w2_x3_m2) X(stlur_w4_x5_8) X(stlur_x6_x7_m256) X(stlur_x8_sp_24) X(stlur_x9_sp_m8) \
	X(stlur_xzr_x10_8) X(stlur_x3_x3_8) X(stlur_w16_x17_4) X(stlurb_w17_x16_m1) X(stlur_x11_x12_0) \
	X(stlurh_wzr_sp_m2) X(stlur_w9_x9_m4) \
	X(mt_ldapurb_w4_x3_m5) X(mt_ldaprh_w5_x7) X(mt_stlur_x6_x7_8) X(mt_ldapursw_x1_sp_m4)

CASES(CASE_FN)

#define C(n) #n, case_##n, site_##n
#define ZR 31
#define SP 31

static const struct insn_case cases[] = {
	// FEAT_LRCPC
	{ C(ldaprb_w0_x1),        LOAD, 0, false, false, 0, 1, 0, 0xa5, IN_PLACE },
	{ C(ldaprh_w5_x7),        LOAD, 1, false, false, 5, 7, 0, 0x8001, IN_PLACE },
	{ C(ldapr_w9_x9),         LOAD, 2, false, false, 9, 9, 0, 0x89abcdef, IN_PLACE },
	{ C(ldapr_x20_x2),        LOAD, 3, false, false, 20, 2, 0, 0xfedcba9876543210ull, IN_PLACE },
	{ C(ldapr_x17_sp),        LOAD, 3, false, false, 17, SP, 0, 0x0123456789abcdefull, IN_PLACE },
	{ C(ldaprb_wzr_x3),       LOAD, 0, false, false, ZR, 3, 0, 0x5a, IN_PLACE },
	{ C(ldaprh_w16_sp),       LOAD, 1, false, false, 16, SP, 0, 0xbeef, IN_PLACE },
	// FEAT_LRCPC2 loads
	{ C(ldapurb_w4_x3_m5),    LOAD, 0, false, false, 4, 3, -5, 0x81, STUB },
	{ C(ldapurb_w4_x3_255),   LOAD, 0, false, false, 4, 3, 255, 0x7e, STUB },
	{ C(ldapurh_w10_x10_m2),  LOAD, 1, false, false, 10, 10, -2, 0xc0de, STUB },
	{ C(ldapur_w11_x12_4),    LOAD, 2, false, false, 11, 12, 4, 0xdeadbeef, STUB },
	{ C(ldapur_x13_x14_m256), LOAD, 3, false, false, 13, 14, -256, 0x8877665544332211ull, STUB },
	{ C(ldapur_x15_sp_16),    LOAD, 3, false, false, 15, SP, 16, 0x1122334455667788ull, STUB },
	{ C(ldapur_x15_sp_m8),    LOAD, 3, false, false, 15, SP, -8, 0xa1b2c3d4e5f60718ull, STUB },
	{ C(ldapur_w0_x1_0),      LOAD, 2, false, false, 0, 1, 0, 0xcafef00d, IN_PLACE },
	{ C(ldapursb_w2_x3_1),    LOAD, 0, true, false, 2, 3, 1, 0x80, STUB },
	{ C(ldapursb_x2_x3_m1),   LOAD, 0, true, true, 2, 3, -1, 0x7f, STUB },
	{ C(ldapursb_x6_x6_3),    LOAD, 0, true, true, 6, 6, 3, 0xff, STUB },
	{ C(ldapursh_w7_x8_m2),   LOAD, 1, true, false, 7, 8, -2, 0x8001, STUB },
	{ C(ldapursh_x9_sp_2),    LOAD, 1, true, true, 9, SP, 2, 0x8123, STUB },
	{ C(ldapursw_x10_x11_4),  LOAD, 2, true, true, 10, 11, 4, 0x80000001, STUB },
	{ C(ldapursw_x12_x12_m4), LOAD, 2, true, true, 12, 12, -4, 0x7fffffff, STUB },
	{ C(ldapursb_w24_x25_0),  LOAD, 0, true, false, 24, 25, 0, 0xf0, STUB },
	{ C(ldapur_xzr_x3_8),     LOAD, 3, false, false, ZR, 3, 8, 0x1234, STUB },
	{ C(ldapurb_wzr_sp_m16),  LOAD, 0, false, false, ZR, SP, -16, 0x99, STUB },
	{ C(ldapur_x16_x17_m16),  LOAD, 3, false, false, 16, 17, -16, 0x5555aaaa5555aaaaull, STUB },
	{ C(ldapur_w17_sp_m128),  LOAD, 2, false, false, 17, SP, -128, 0x87654321, STUB },
	// FEAT_LRCPC2 stores
	{ C(stlurb_w0_x1_1),      STORE, 0, false, false, 0, 1, 1, 0x1111111111111181ull, STUB },
	{ C(stlurh_w2_x3_m2),     STORE, 1, false, false, 2, 3, -2, 0x2222222222228222ull, STUB },
	{ C(stlur_w4_x5_8),       STORE, 2, false, false, 4, 5, 8, 0x44444444c4444444ull, STUB },
	{ C(stlur_x6_x7_m256),    STORE, 3, false, false, 6, 7, -256, 0x6666666666666666ull, STUB },
	{ C(stlur_x8_sp_24),      STORE, 3, false, false, 8, SP, 24, 0x8888888888888888ull, STUB },
	{ C(stlur_x9_sp_m8),      STORE, 3, false, false, 9, SP, -8, 0x9999999999999999ull, STUB },
	{ C(stlur_xzr_x10_8),     STORE, 3, false, false, ZR, 10, 8, 0, STUB },
	{ C(stlur_x3_x3_8),       STORE, 3, false, false, 3, 3, 8, 0, STUB },
	{ C(stlur_w16_x17_4),     STORE, 2, false, false, 16, 17, 4, 0x16161616a6161616ull, STUB },
	{ C(stlurb_w17_x16_m1),   STORE, 0, false, false, 17, 16, -1, 0x17171717171717f7ull, STUB },
	{ C(stlur_x11_x12_0),     STORE, 3, false, false, 11, 12, 0, 0xb1b1b1b1b1b1b1b1ull, IN_PLACE },
	{ C(stlurh_wzr_sp_m2),    STORE, 1, false, false, ZR, SP, -2, 0, STUB },
	{ C(stlur_w9_x9_m4),      STORE, 2, false, false, 9, 9, -4, 0, STUB },
};

static const struct insn_case thread_cases[] = {
	{ C(mt_ldapurb_w4_x3_m5),  LOAD, 0, false, false, 4, 3, -5, 0xe1, STUB },
	{ C(mt_ldaprh_w5_x7),      LOAD, 1, false, false, 5, 7, 0, 0x9abc, IN_PLACE },
	{ C(mt_stlur_x6_x7_8),     STORE, 3, false, false, 6, 7, 8, 0x0f1e2d3c4b5a6978ull, STUB },
	{ C(mt_ldapursw_x1_sp_m4), LOAD, 2, true, true, 1, SP, -4, 0xfffffffe, STUB },
};

#define NCASES (sizeof(cases) / sizeof(cases[0]))
#define NTHREAD_CASES (sizeof(thread_cases) / sizeof(thread_cases[0]))
#define RUNS 5
#define THREADS 8
#define THREAD_RUNS 50

// the memory a case reads or writes through a general-purpose base register
#define BUFFER_SIZE 1024
#define TARGET 512

static void fill_pattern(uint8_t* bytes, size_t length, unsigned seed)
{
	for (size_t i = 0; i < length; i++)
		bytes[i] = (uint8_t) (i * 37 + seed * 11 + 0x35);
}

static void put_le(uint8_t* at, uint64_t value, unsigned size)
{
	for (unsigned i = 0; i < (1u << size); i++)
		at[i] = (uint8_t) (value >> (8 * i));
}

static uint64_t get_le(const uint8_t* at, unsigned size)
{
	uint64_t value = 0;
	for (unsigned i = 0; i < (1u << size); i++)
		value |= (uint64_t) at[i] << (8 * i);
	return value;
}

static uint64_t truncate(uint64_t value, unsigned size)
{
	return size == 3 ? value : value & ((1ull << (8u << size)) - 1);
}

static uint64_t extend(uint64_t value, const struct insn_case* c)
{
	value = truncate(value, c->size);
	if (c->sign && c->size < 3)
	{
		uint64_t sign = 1ull << ((8u << c->size) - 1);
		value = (value ^ sign) - sign;
	}
	if (!c->to64 && c->size < 3)
		value &= 0xffffffffull;
	return value;
}

// Where the access goes in a state and buffer: SP + offset, within the stack area or the red zone, or TARGET in
// the buffer.
static uint8_t* access_at(const struct insn_case* c, struct insn_state* s, uint8_t* buffer)
{
	if (c->rn != SP)
		return buffer + TARGET;
	return c->offset >= 0 ? &s->stack[c->offset] : &s->redzone[128 + c->offset];
}

// Sets up the state and buffer for a run, and computes what they must be afterwards.
static void prepare(const struct insn_case* c, unsigned seed, struct insn_state* s, uint8_t* buffer,
		struct insn_state* expected, uint8_t* expected_buffer)
{
	memset(s, 0, sizeof(*s));
	for (unsigned r = 0; r < 31; r++)
		s->x[r] = 0x0101010101010101ull * (r + 1) ^ ((uint64_t) seed << 40) ^ 0x8000000000000000ull;
	s->x[18] = s->x[29] = s->x[30] = 0;
	// alternate flag patterns, to see a sequence that changes them
	s->nzcv = (seed & 1) ? 0xa0000000ull : 0x50000000ull;
	fill_pattern(s->stack, sizeof(s->stack), seed);
	fill_pattern(s->redzone, sizeof(s->redzone), seed + 100);
	fill_pattern(buffer, BUFFER_SIZE, seed + 200);

	if (c->rn != SP)
		s->x[c->rn] = (uint64_t) (uintptr_t) (buffer + TARGET) - (uint64_t) (int64_t) c->offset;
	if (c->op == STORE && c->rt != ZR && c->rt != c->rn)
		s->x[c->rt] = c->value;
	if (c->op == LOAD)
		put_le(access_at(c, s, buffer), c->value, c->size);

	*expected = *s;
	memcpy(expected_buffer, buffer, BUFFER_SIZE);

	uint8_t* at = access_at(c, expected, expected_buffer);
	if (c->op == LOAD)
	{
		if (c->rt != ZR)
			expected->x[c->rt] = extend(get_le(at, c->size), c);
	}
	else
	{
		uint64_t value = c->rt == ZR ? 0 : s->x[c->rt];
		put_le(at, truncate(value, c->size), c->size);
	}
}

static bool compare(const struct insn_case* c, unsigned run, const struct insn_state* got, const uint8_t* buffer,
		const struct insn_state* expected, const uint8_t* expected_buffer)
{
	bool ok = true;

	for (unsigned r = 0; r < 31; r++)
	{
		if (got->x[r] != expected->x[r])
		{
			printf("FAIL %s run %u: x%u = 0x%016llx, expected 0x%016llx\n", c->name, run, r,
					(unsigned long long) got->x[r], (unsigned long long) expected->x[r]);
			ok = false;
		}
	}
	if (got->nzcv != expected->nzcv)
	{
		printf("FAIL %s run %u: NZCV 0x%llx, expected 0x%llx\n", c->name, run,
				(unsigned long long) got->nzcv, (unsigned long long) expected->nzcv);
		ok = false;
	}
	if (memcmp(got->stack, expected->stack, sizeof(got->stack)) != 0)
	{
		printf("FAIL %s run %u: stack area differs\n", c->name, run);
		ok = false;
	}
	if (memcmp(got->redzone, expected->redzone, sizeof(got->redzone)) != 0)
	{
		printf("FAIL %s run %u: red zone differs\n", c->name, run);
		ok = false;
	}
	if (memcmp(buffer, expected_buffer, BUFFER_SIZE) != 0)
	{
		printf("FAIL %s run %u: memory differs\n", c->name, run);
		ok = false;
	}
	return ok;
}

static bool run_case(const struct insn_case* c, unsigned run, uint8_t* buffer, uint8_t* expected_buffer)
{
	struct insn_state s, expected;
	prepare(c, run, &s, buffer, &expected, expected_buffer);
	c->run(&s);
	return compare(c, run, &s, buffer, &expected, expected_buffer);
}

// What the site holds now: the instruction itself (the host has it, or it is emulated), an Armv8.0 load-acquire or
// store-release in its place, or a branch to a stub.
static const char* site_kind(const struct insn_case* c, uint32_t original, bool* ok)
{
	uint32_t now = __atomic_load_n(c->site, __ATOMIC_RELAXED);

	*ok = true;
	if (now == original)
		return "unchanged";
	if ((now & 0x3f3ffc00u) == 0x081ffc00u)
	{
		*ok = c->patch == IN_PLACE;
		return "in place";
	}
	if ((now & 0xfc000000u) == 0x14000000u)
	{
		*ok = c->patch == STUB;
		return "stub";
	}
	*ok = false;
	return "unexpected";
}

static uint8_t buffers[THREADS + 1][2][BUFFER_SIZE] __attribute__((aligned(64)));

static volatile unsigned start_count;
static volatile unsigned failures;

static void* thread_main(void* arg)
{
	unsigned index = (unsigned) (uintptr_t) arg;

	__atomic_add_fetch(&start_count, 1, __ATOMIC_SEQ_CST);
	while (__atomic_load_n(&start_count, __ATOMIC_SEQ_CST) < THREADS)
		;

	for (unsigned run = 0; run < THREAD_RUNS; run++)
	{
		for (unsigned i = 0; i < NTHREAD_CASES; i++)
		{
			if (!run_case(&thread_cases[i], run * THREADS + index, buffers[index][0], buffers[index][1]))
				__atomic_add_fetch(&failures, 1, __ATOMIC_SEQ_CST);
		}
	}
	return NULL;
}

int main(void)
{
	unsigned failed = 0;
	unsigned in_place = 0, stubs = 0, unchanged = 0;
	uint32_t originals[NCASES], thread_originals[NTHREAD_CASES];

	for (unsigned i = 0; i < NCASES; i++)
		originals[i] = cases[i].site[0];
	for (unsigned i = 0; i < NTHREAD_CASES; i++)
		thread_originals[i] = thread_cases[i].site[0];

	for (unsigned i = 0; i < NCASES; i++)
	{
		bool ok = true;
		for (unsigned run = 0; run < RUNS; run++)
			ok = run_case(&cases[i], run, buffers[THREADS][0], buffers[THREADS][1]) && ok;

		bool kind_ok;
		const char* kind = site_kind(&cases[i], originals[i], &kind_ok);
		if (!kind_ok)
		{
			printf("FAIL %s: site patched %s, expected %s\n", cases[i].name, kind,
					cases[i].patch == IN_PLACE ? "in place" : "stub");
			ok = false;
		}
		in_place += strcmp(kind, "in place") == 0;
		stubs += strcmp(kind, "stub") == 0;
		unchanged += strcmp(kind, "unchanged") == 0;

		printf("%s %s (%s)\n", ok ? "ok  " : "FAIL", cases[i].name, kind);
		failed += !ok;
	}

	pthread_t threads[THREADS];
	for (unsigned t = 0; t < THREADS; t++)
	{
		if (pthread_create(&threads[t], NULL, thread_main, (void*) (uintptr_t) t) != 0)
		{
			printf("FAIL pthread_create\n");
			return 1;
		}
	}
	for (unsigned t = 0; t < THREADS; t++)
		pthread_join(threads[t], NULL);

	for (unsigned i = 0; i < NTHREAD_CASES; i++)
	{
		bool kind_ok;
		const char* kind = site_kind(&thread_cases[i], thread_originals[i], &kind_ok);
		if (!kind_ok)
		{
			printf("FAIL %s: site patched %s\n", thread_cases[i].name, kind);
			failures++;
		}
		printf("%s %s, %u threads x %u runs (%s)\n", kind_ok ? "ok  " : "FAIL", thread_cases[i].name,
				THREADS, THREAD_RUNS, kind);
	}
	if (failures != 0)
	{
		printf("FAIL threads: %u failed runs\n", failures);
		failed++;
	}

	printf("%s: %u of %zu cases failed; sites in place %u, stub %u, unchanged %u\n",
			failed ? "FAIL" : "PASS", failed, NCASES + 1, in_place, stubs, unchanged);
	return failed ? 1 : 0;
}
