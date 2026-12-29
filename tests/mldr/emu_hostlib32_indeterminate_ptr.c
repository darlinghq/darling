#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// A host library's own memory holds pointers that point at nothing: a field the library has not set yet in a struct it
// allocated (what the allocator's last user left there), or a sentinel such as (void *)1. The bridge converts a struct
// the library hands to the guest field by field, and used to make a copy of whatever a pointer field pointed at,
// reading the memory at that address: it crashed in the host for such a field. These check that the guest gets the low
// 32 bits of the pointer (the value itself for a sentinel) and that ordinary pointer fields still convert. The host
// function is a guest callback called through its stub (as in emu_hostlib32_callbacks.c), with a library description
// made by hand, for the i386 and the ppc32 layouts.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <unistd.h>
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

int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void)guest_fn; (void)args; (void)nargs;
	abort();
}

enum { T_VOID, T_INT, T_CHAR, T_PCHAR, T_T, T_PT, T_S, T_PS, T_CB, T_COUNT };

#define SZ(i386, host, ppc) { i386, host, ppc }
// not flagged as the same bytes for a ppc guest: its integers are big-endian
#define INT_TYPE(slot) { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME, .size = SZ(4, 4, 4), .align = SZ(4, 4, 4), .name = NAME(slot) }

// The names of the description, each in a slot of its own; a name is the offset of its slot
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char g_names[][NAME_SIZE] = {
	[T_VOID] = "void",
	[T_INT] = "int",
	[T_CHAR] = "char",
	[T_PCHAR] = "char *",
	[T_T] = "struct T",
	[T_PT] = "struct T *",
	[T_S] = "struct S",
	[T_PS] = "struct S *",
	[T_CB] = "cb_s",
	[T_COUNT + 0] = "a",
	[T_COUNT + 1] = "b",
	[T_COUNT + 2] = "p",
	[T_COUNT + 3] = "s",
	[T_COUNT + 4] = "n",
};

static const struct emu_hl_type g_types[T_COUNT] = {
	[T_VOID] = { .kind = EMU_HL_VOID, .name = NAME(T_VOID) },
	[T_INT] = INT_TYPE(T_INT),
	[T_CHAR] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32 | EMU_HL_F_CHAR, .size = SZ(1, 1, 1),
		.align = SZ(1, 1, 1), .name = NAME(T_CHAR) },
	[T_PCHAR] = { .kind = EMU_HL_POINTER, .ref = T_CHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PCHAR) },
	// struct T { int a, b; }: converted field by field
	[T_T] = { .kind = EMU_HL_STRUCT, .first = 0, .count = 2, .size = SZ(8, 8, 8), .align = SZ(4, 4, 4), .name = NAME(T_T) },
	[T_PT] = { .kind = EMU_HL_POINTER, .ref = T_T, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PT) },
	// struct S { struct T *p; char *s; int n; }
	[T_S] = { .kind = EMU_HL_STRUCT, .first = 2, .count = 3, .size = SZ(12, 24, 12), .align = SZ(4, 8, 4),
		.name = NAME(T_S) },
	[T_PS] = { .kind = EMU_HL_POINTER, .ref = T_S, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PS) },
	[T_CB] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 0, .count = 1, .name = NAME(T_CB) },
};

static const struct emu_hl_field g_fields[] = {
	{ .type = T_INT, .offset_bits = SZ(0, 0, 0), .name = NAME(T_COUNT + 0) },
	{ .type = T_INT, .offset_bits = SZ(32, 32, 32), .name = NAME(T_COUNT + 1) },
	{ .type = T_PT, .offset_bits = SZ(0, 0, 0), .name = NAME(T_COUNT + 2) },
	{ .type = T_PCHAR, .offset_bits = SZ(32, 64, 32), .name = NAME(T_COUNT + 3) },
	{ .type = T_INT, .offset_bits = SZ(64, 128, 64), .name = NAME(T_COUNT + 4) },
};

static const uint16_t g_params[] = { T_PS };

static const struct emu_hl_library g_lib = {
	.name = "indeterminate_test", .soname = "libtest.so", .strings = g_names[0], .types = g_types, .ntypes = T_COUNT, .fields = g_fields,
	.params = g_params,
};

enum { FN_S = 0x1000 };

// the host's struct S, as the library has it
struct host_t { int a, b; };
struct host_s { struct host_t* p; const char* s; int n; };

static int g_abi;
static int g_follow; // the pointers of the struct are real: the guest follows them

static uint32_t rd32(const void* at)
{
	uint32_t v;
	memcpy(&v, at, sizeof(v));
	return g_abi == EMU_HL_ABI_PPC32 ? __builtin_bswap32(v) : v;
}

// what the guest saw of the struct it was called with
static struct {
	int calls;
	uint32_t p, s, n;
	int t_a, t_b;
	char text[16];
} g_seen;

static struct emu_hl_guest_result fake_guest(const struct emu_hl_guest_call* call)
{
	struct emu_hl_guest_result r = { 0 };
	const uint8_t* guest_s = (const uint8_t*)(uintptr_t)call->words[0];
	memset(&g_seen.p, 0, sizeof(g_seen) - offsetof(typeof(g_seen), p));
	g_seen.calls++;
	g_seen.p = rd32(guest_s);
	g_seen.s = rd32(guest_s + 4);
	g_seen.n = rd32(guest_s + 8);
	if (g_follow) {
		const uint8_t* guest_t = (const uint8_t*)(uintptr_t)g_seen.p;
		g_seen.t_a = (int)rd32(guest_t);
		g_seen.t_b = (int)rd32(guest_t + 4);
	}
	if (g_follow)
		snprintf(g_seen.text, sizeof(g_seen.text), "%s", (const char*)(uintptr_t)g_seen.s);
	r.integer = 1;
	return r;
}

static int call_with(struct host_s* s)
{
	int (*f)(struct host_s*) = (int (*)(struct host_s*))emu_hostlib32_host_callback(&g_lib, "cb_s", FN_S);
	if (f == NULL) {
		printf("FAIL: no callback for cb_s\n");
		failures++;
		return -1;
	}
	return f(s);
}

static int unreadable(const void* p)
{
	char probe;
	struct iovec local = { &probe, 1 }, remote = { (void*)p, 1 };
	return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != 1;
}

// An address that nothing maps and that no 32-bit value reaches
static void* pick_unmapped(void)
{
	for (uintptr_t a = 0x123456789abcULL; a < 0x7f0000000000ULL; a += 0x10000000000ULL)
		if (unreadable((void*)a))
			return (void*)a;
	return NULL;
}

static void run(const char* abi_name, int abi)
{
	char what[160];
	g_abi = abi;
	emu_hostlib32_set_guest(abi, fake_guest);

	struct host_s* s = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct host_t* t = (struct host_t*)(s + 1);
	char* text = (char*)(t + 1);
	if (s == MAP_FAILED) {
		printf("FAIL: cannot map the host's memory\n");
		failures++;
		return;
	}
	t->a = 11;
	t->b = -22;
	strcpy(text, "hello");
	void* nowhere = pick_unmapped();
	check(nowhere != NULL && (uintptr_t)nowhere >= EMU_GUEST32_TOP, "an address with nothing mapped above 4 GiB");

	// pointers to structs and to strings that are as they should be
	s->p = t;
	s->s = text;
	s->n = 7;
	g_follow = 1;
	snprintf(what, sizeof(what), "%s: a call with set pointers", abi_name);
	g_seen.calls = 0;
	check(call_with(s) == 1 && g_seen.calls == 1, what);
	check(g_seen.n == 7 && g_seen.t_a == 11 && g_seen.t_b == -22 && strcmp(g_seen.text, "hello") == 0,
		"a pointer to a struct and one to a string still reach the guest with what they point to");

	g_follow = 0;
	// a small value below the first page, as a sentinel or what an allocator's last user left
	s->p = (struct host_t*)(uintptr_t)4;
	s->s = (const char*)(uintptr_t)1;
	snprintf(what, sizeof(what), "%s: a call with pointers of small values", abi_name);
	check(call_with(s) == 1, what);
	check(g_seen.p == 4 && g_seen.s == 1 && g_seen.n == 7, "pointers of small values reach the guest as their values");

	// all ones, as (void *)-1
	s->p = (struct host_t*)(uintptr_t)-1;
	s->s = (const char*)(uintptr_t)-1;
	check(call_with(s) == 1 && g_seen.p == 0xffffffffu && g_seen.s == 0xffffffffu,
		"pointers of all ones reach the guest as 0xffffffff");

	// pointers above 4 GiB that point at nothing: the guest gets the low 32 bits
	s->p = nowhere;
	s->s = nowhere;
	snprintf(what, sizeof(what), "%s: a call with pointers that point at nothing mapped", abi_name);
	check(call_with(s) == 1, what);
	check(g_seen.p == (uint32_t)(uintptr_t)nowhere && g_seen.s == (uint32_t)(uintptr_t)nowhere,
		"a pointer at nothing mapped reaches the guest as its low 32 bits");

	// and a set pointer after those calls
	g_follow = 1;
	s->p = t;
	s->s = text;
	check(call_with(s) == 1 && g_seen.t_a == 11 && g_seen.t_b == -22 && strcmp(g_seen.text, "hello") == 0,
		"set pointers convert again after the unset ones");
	g_follow = 0;
	munmap(s, 4096);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	run("i386", EMU_HL_ABI_I386);
	run("ppc32", EMU_HL_ABI_PPC32);
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
