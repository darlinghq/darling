#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// A host library calls a guest function pointer: emu_hostlib32.c gives the host a stub that re-enters the guest
// (emu_hostlib32_callback_entry). This calls those stubs as C function pointers, as a library would, with a library
// description made by hand and a fake guest that records what it was passed. It checks that every argument register,
// the stack arguments and the result registers of the host's calling convention reach the guest and come back.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// emu_dlsym32.c copies guest strings through these and runs plain guest callbacks through the engine; the fake guest
// below takes the place of both for the calls this test makes.
int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void)guest_fn; (void)args; (void)nargs;
	abort();
}

enum { T_VOID, T_INT, T_LL, T_DOUBLE, T_FLOAT, T_SHORT, T_INT_PTR, T_CB_MIXED, T_CB_MANY, T_CB_DOUBLE, T_CB_FLOAT,
	T_CB_LL, T_CB_PTR, T_COUNT };

#define SZ(i386, host, ppc) { i386, host, ppc }
#define SCALAR(k, sz, nm) { .kind = (k), .flags = EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, .size = SZ(sz, sz, sz), \
	.align = SZ(sz, sz, sz), .name = (nm) }
#define FUNC(res, first_param, n, nm) { .kind = EMU_HL_FUNCTION, .ref = (res), .first = (first_param), .count = (n), \
	.name = (nm) }

// The names of the description, each in a slot of its own; a name is the offset of its slot
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char g_names[][NAME_SIZE] = {
	[T_VOID] = "void",
	[T_INT] = "int",
	[T_LL] = "long long",
	[T_DOUBLE] = "double",
	[T_FLOAT] = "float",
	[T_SHORT] = "short",
	[T_INT_PTR] = "int *",
	[T_CB_MIXED] = "cb_mixed",
	[T_CB_MANY] = "cb_many",
	[T_CB_DOUBLE] = "cb_double",
	[T_CB_FLOAT] = "cb_float",
	[T_CB_LL] = "cb_ll",
	[T_CB_PTR] = "cb_ptr",
};

static const struct emu_hl_type g_types[T_COUNT] = {
	[T_VOID] = { .kind = EMU_HL_VOID, .name = NAME(T_VOID) },
	[T_INT] = SCALAR(EMU_HL_SINT, 4, NAME(T_INT)),
	[T_LL] = SCALAR(EMU_HL_SINT, 8, NAME(T_LL)),
	[T_DOUBLE] = SCALAR(EMU_HL_FLOAT, 8, NAME(T_DOUBLE)),
	[T_FLOAT] = SCALAR(EMU_HL_FLOAT, 4, NAME(T_FLOAT)),
	[T_SHORT] = SCALAR(EMU_HL_SINT, 2, NAME(T_SHORT)),
	[T_INT_PTR] = { .kind = EMU_HL_POINTER, .ref = T_INT, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_INT_PTR) },
	[T_CB_MIXED] = FUNC(T_INT, 0, 6, NAME(T_CB_MIXED)),
	[T_CB_MANY] = FUNC(T_INT, 6, 20, NAME(T_CB_MANY)),
	[T_CB_DOUBLE] = FUNC(T_DOUBLE, 26, 2, NAME(T_CB_DOUBLE)),
	[T_CB_FLOAT] = FUNC(T_FLOAT, 28, 1, NAME(T_CB_FLOAT)),
	[T_CB_LL] = FUNC(T_LL, 29, 1, NAME(T_CB_LL)),
	[T_CB_PTR] = FUNC(T_INT, 30, 1, NAME(T_CB_PTR)),
};

#define MIXED_PARAMS T_INT, T_INT_PTR, T_DOUBLE, T_LL, T_FLOAT, T_SHORT
#define PAIR T_INT, T_DOUBLE
static const uint16_t g_params[] = {
	MIXED_PARAMS,
	PAIR, PAIR, PAIR, PAIR, PAIR, PAIR, PAIR, PAIR, PAIR, PAIR,
	T_DOUBLE, T_FLOAT,
	T_FLOAT,
	T_LL,
	T_INT_PTR,
};

static const struct emu_hl_library g_lib = {
	.name = "callbacks_test", .soname = "libtest.so", .strings = g_names[0], .types = g_types, .ntypes = T_COUNT, .params = g_params,
};

enum { FN_MIXED = 0x1000, FN_MANY = 0x1010, FN_DOUBLE = 0x1020, FN_FLOAT = 0x1030, FN_LL = 0x1040, FN_PTR = 0x1050,
	FN_PAGES = 0x2000 };

static struct {
	uint32_t fn;
	uint32_t words[64];
	size_t nwords, nargs;
	uint64_t fp_args;
	uint8_t arg_words[32];
	int calls;
} g_seen;

static struct emu_hl_guest_result fake_guest(const struct emu_hl_guest_call* call)
{
	struct emu_hl_guest_result r = { 0 };
	g_seen.calls++;
	g_seen.fn = call->fn;
	g_seen.nwords = call->nwords;
	g_seen.nargs = call->nargs;
	g_seen.fp_args = call->fp_args;
	memcpy(g_seen.words, call->words, call->nwords * sizeof(uint32_t));
	memcpy(g_seen.arg_words, call->arg_words, call->nargs);
	switch (call->fn) {
	case FN_MIXED: r.integer = (uint64_t)(int64_t)-123; break;
	case FN_MANY: r.integer = 0x7777; break;
	case FN_DOUBLE: r.fp = 6.25; r.has_fp = true; break;
	case FN_FLOAT: r.fp = 0.75; r.has_fp = true; break;
	case FN_LL: r.integer = 0x1122334455667788ull; break;
	case FN_PTR: {
		// the buffer the host lent: read what the host stored, and store what the host will see
		int* p = (int*)(uintptr_t)call->words[0];
		r.integer = (uint32_t)(*p + 1);
		*p = 99;
		break;
	}
	default: r.integer = call->fn; break;
	}
	return r;
}

static uint32_t word_at(size_t i) { return i < g_seen.nwords ? g_seen.words[i] : 0xdeadbeefu; }

static void* stub_for(const char* type, uint32_t fn)
{
	void* stub = emu_hostlib32_host_callback(&g_lib, type, fn);
	if (stub == NULL) {
		printf("FAIL: no callback for %s\n", type);
		failures++;
	}
	return stub;
}

static void test_mixed(int* low)
{
	int (*f)(int, int*, double, long long, float, short) = stub_for("cb_mixed", FN_MIXED);
	const double d = 2.5;
	uint64_t dbits;
	memcpy(&dbits, &d, sizeof(dbits));
	const float fl = 1.5f;
	uint32_t fbits;
	memcpy(&fbits, &fl, sizeof(fbits));
	*low = 5;
	const int r = f(-5, low, d, 0x1122334455667788ll, fl, (short)-7);
	check(r == -123, "an int result comes back in the integer result register");
	check(g_seen.fn == FN_MIXED && g_seen.nargs == 6 && g_seen.nwords == 8, "the guest function and the argument count");
	check(word_at(0) == 0xfffffffbu, "an int in the first integer register");
	check(word_at(1) == (uint32_t)(uintptr_t)low, "a pointer in the second integer register");
	check(word_at(2) == (uint32_t)dbits && word_at(3) == (uint32_t)(dbits >> 32), "a double in the first floating-point register");
	check(word_at(4) == 0x55667788u && word_at(5) == 0x11223344u, "a 64-bit integer in the third integer register");
	check(word_at(6) == fbits, "a float in the second floating-point register");
	check(word_at(7) == 0xfffffff9u, "a short is passed to the guest sign-extended");
	check(g_seen.fp_args == ((1ull << 2) | (1ull << 4)), "the floating-point arguments are marked");
	check(g_seen.arg_words[2] == 2 && g_seen.arg_words[3] == 2 && g_seen.arg_words[0] == 1, "the words of each argument");
}

// Ten integers and ten doubles, interleaved: eight of each go in registers and two of each on the stack, in order
static void test_many(void)
{
	int (*f)(int, double, int, double, int, double, int, double, int, double, int, double, int, double, int, double,
		int, double, int, double) = stub_for("cb_many", FN_MANY);
	const int r = f(100, 0.5, 101, 1.5, 102, 2.5, 103, 3.5, 104, 4.5, 105, 5.5, 106, 6.5, 107, 7.5, 108, 8.5, 109, 9.5);
	check(r == 0x7777 && g_seen.nargs == 20 && g_seen.nwords == 30, "more arguments than registers: the call");
	int ok = 1;
	uint64_t fp_expect = 0;
	for (int i = 0; i < 10; i++) {
		const double d = i + 0.5;
		uint64_t bits;
		memcpy(&bits, &d, sizeof(bits));
		ok &= word_at(3 * i) == (uint32_t)(100 + i) && word_at(3 * i + 1) == (uint32_t)bits &&
			word_at(3 * i + 2) == (uint32_t)(bits >> 32);
		if (!ok)
			printf("  pair %d: %u %08x %08x\n", i, word_at(3 * i), word_at(3 * i + 1), word_at(3 * i + 2));
		fp_expect |= 1ull << (2 * i + 1);
	}
	check(ok, "every integer and double arrives in order, the last two of each from the stack");
	check(g_seen.fp_args == fp_expect, "the floating-point arguments are marked");
}

static void test_fp_results(void)
{
	double (*fd)(double, float) = stub_for("cb_double", FN_DOUBLE);
	const double rd = fd(3.0, 0.25f);
	check(rd == 6.25 && g_seen.nwords == 3 && g_seen.fp_args == 3, "a double result comes back in the first floating-point register");
	float (*ff)(float) = stub_for("cb_float", FN_FLOAT);
	const float rf = ff(2.0f);
	check(rf == 0.75f && g_seen.nwords == 1 && g_seen.fp_args == 1, "a float result comes back in the first floating-point register");
}

static void test_wide_result(void)
{
	emu_hostlib32_set_guest(EMU_HL_ABI_PPC32, fake_guest);
	long long (*f)(long long) = stub_for("cb_ll", FN_LL);
	const long long r = f(0x0102030405060708ll);
	check(r == 0x1122334455667788ll && word_at(0) == 0x05060708u && word_at(1) == 0x01020304u,
		"a 64-bit integer result of a ppc guest comes back whole");
	emu_hostlib32_set_guest(EMU_HL_ABI_I386, fake_guest);
}

// A buffer above 4 GiB, as on the host stack, is lent to the guest as a copy for the call, and what the guest stores
// there goes back to it
static void test_lent_buffer(void)
{
	int (*f)(int*) = stub_for("cb_ptr", FN_PTR);
	int* host = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(host != MAP_FAILED && (uintptr_t)host >= EMU_GUEST32_TOP, "a host buffer above 4 GiB");
	*host = 41;
	const int r = f(host);
	check(r == 42 && *host == 99, "the guest reads the lent copy and its store reaches the host buffer");
	check(word_at(0) != (uint32_t)(uintptr_t)host, "the guest was given its own copy");
}

// 300 callbacks span three pages of stubs; each calls its own guest function
static void test_many_stubs(void)
{
	void* stubs[300];
	int ok = 1;
	for (uint32_t i = 0; i < 300; i++) {
		stubs[i] = emu_hostlib32_host_callback(&g_lib, "cb_ptr", FN_PAGES + i);
		ok &= stubs[i] != NULL;
		for (uint32_t j = 0; j < i; j++)
			ok &= stubs[j] != stubs[i];
	}
	check(ok, "300 guest functions get 300 distinct stubs");
	ok = 1;
	const int calls = g_seen.calls;
	for (uint32_t i = 0; i < 300; i += 37) {
		const int r = ((int (*)(int*))stubs[i])(NULL);
		ok &= (uint32_t)r == FN_PAGES + i && g_seen.fn == FN_PAGES + i;
	}
	check(ok && g_seen.calls == calls + 9, "each stub, across the page boundaries, calls its own guest function");
	check(emu_hostlib32_host_callback(&g_lib, "cb_ptr", FN_PAGES + 5) == stubs[5], "the same guest function gets the same stub");
}

int main(void)
{
	emu_hostlib32_set_guest(EMU_HL_ABI_I386, fake_guest);
	int* low = (int*)(uintptr_t)emu_arena32_alloc(64, 0);
	check(low != NULL, "a guest buffer below 4 GiB");
	test_mixed(low);
	test_many();
	test_fp_results();
	test_wide_result();
	test_lent_buffer();
	test_many_stubs();
	check(emu_hostlib32_host_callback(&g_lib, "int", FN_MIXED) == NULL, "a type that is not a function pointer has no callback");
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
