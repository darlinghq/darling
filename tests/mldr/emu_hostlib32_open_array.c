/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Some host functions take an array whose length only the library knows (the row pointers of png_read_image, as many as
// the image is high): the bridge converts as much of it as is readable, which includes memory after the array that has
// nothing to do with the call. Another thread may unmap that memory while the bridge reads it, and may pass pointers
// into it to other host functions meanwhile. The same holds for what follows a host buffer that is lent to a guest
// callback. Here the memory after the array or buffer goes at the worst moment, each time: right after the bridge has
// read from its page for the first time. The library description is made by hand, for the i386 and the ppc32 layouts.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"

#define PAGE 4096u

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// The page that is unmapped as soon as something has been read from it
static uint8_t* g_going;
static int g_gone;

static int overlaps_going(const void* p, size_t len)
{
	return g_going != NULL && (const uint8_t*)p < g_going + PAGE && (const uint8_t*)p + len > g_going;
}

// Takes the place of the C library's, which the bridge reads memory with that may not be there
ssize_t process_vm_readv(pid_t pid, const struct iovec* local, unsigned long nlocal, const struct iovec* remote,
	unsigned long nremote, unsigned long flags)
{
	const ssize_t n = syscall(SYS_process_vm_readv, pid, local, nlocal, remote, nremote, flags);
	if (n > 0 && overlaps_going(remote->iov_base, remote->iov_len)) {
		munmap(g_going, PAGE);
		g_going = NULL;
		g_gone++;
	}
	return n;
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len)
{
	struct iovec local = { dst, len }, remote = { (void*)guest, len };
	return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == (ssize_t)len ? 0 : -EFAULT;
}
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void)guest_fn; (void)args; (void)nargs;
	abort();
}

enum { T_INT, T_CHAR, T_PCHAR, T_PPCHAR, T_S, T_PS, T_FN_ROWS, T_FN_S, T_CB, T_CB_S, T_CCHAR, T_PCCHAR, T_CB_IO, T_COUNT };

#define SZ(i386, host, ppc) { i386, host, ppc }
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char g_names[][NAME_SIZE] = {
	[T_INT] = "int",
	[T_CHAR] = "char",
	[T_PCHAR] = "char *",
	[T_PPCHAR] = "char **",
	[T_S] = "struct S",
	[T_PS] = "struct S *",
	[T_FN_ROWS] = "int (char **)",
	[T_FN_S] = "int (struct S *)",
	[T_CB] = "cb",
	[T_CB_S] = "cb_s",
	[T_CCHAR] = "const char",
	[T_PCCHAR] = "const char *",
	[T_CB_IO] = "cb_io",
	[T_COUNT + 0] = "a",
	[T_COUNT + 1] = "n",
	[T_COUNT + 2] = "s",
};

static const struct emu_hl_type g_types[T_COUNT] = {
	[T_INT] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME, .size = SZ(4, 4, 4), .align = SZ(4, 4, 4), .name = NAME(T_INT) },
	[T_CHAR] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32 | EMU_HL_F_CHAR, .size = SZ(1, 1, 1),
		.align = SZ(1, 1, 1), .name = NAME(T_CHAR) },
	[T_PCHAR] = { .kind = EMU_HL_POINTER, .ref = T_CHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PCHAR) },
	[T_PPCHAR] = { .kind = EMU_HL_POINTER, .ref = T_PCHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4),
		.name = NAME(T_PPCHAR) },
	// struct S { int a, n; char* s; }
	[T_S] = { .kind = EMU_HL_STRUCT, .first = 0, .count = 3, .size = SZ(12, 16, 12), .align = SZ(4, 8, 4), .name = NAME(T_S) },
	[T_PS] = { .kind = EMU_HL_POINTER, .ref = T_S, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PS) },
	[T_FN_ROWS] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 0, .count = 1, .name = NAME(T_FN_ROWS) },
	[T_FN_S] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 1, .count = 1, .name = NAME(T_FN_S) },
	[T_CB] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 2, .count = 1, .name = NAME(T_CB) },
	[T_CB_S] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 2, .count = 2, .name = NAME(T_CB_S) },
	[T_CCHAR] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32 | EMU_HL_F_CHAR, .size = SZ(1, 1, 1),
		.align = SZ(1, 1, 1), .name = NAME(T_CCHAR) },
	[T_PCCHAR] = { .kind = EMU_HL_POINTER, .flags = EMU_HL_F_CONST, .ref = T_CCHAR, .size = SZ(4, 8, 4),
		.align = SZ(4, 8, 4), .name = NAME(T_PCCHAR) },
	[T_CB_IO] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 4, .count = 2, .name = NAME(T_CB_IO) },
};

static const struct emu_hl_field g_fields[] = {
	{ .type = T_INT, .offset_bits = SZ(0, 0, 0), .name = NAME(T_COUNT + 0) },
	{ .type = T_INT, .offset_bits = SZ(32, 32, 32), .name = NAME(T_COUNT + 1) },
	{ .type = T_PCHAR, .offset_bits = SZ(64, 64, 64), .name = NAME(T_COUNT + 2) },
};

static const uint16_t g_params[] = { T_PPCHAR, T_PS, T_PCHAR, T_PS, T_PCCHAR, T_PCHAR };

static const struct emu_hl_ann g_rows_anns[] = { { 1, EMU_HL_A_COUNT_UPTO, 1048576 } };

static const struct emu_hl_library g_lib = {
	.name = "open_array_test", .soname = "libtest.so", .strings = g_names[0], .types = g_types, .ntypes = T_COUNT,
	.fields = g_fields, .params = g_params,
};

static int g_abi;

static uint32_t swapped(uint32_t v) { return g_abi == EMU_HL_ABI_PPC32 ? __builtin_bswap32(v) : v; }
static uint32_t rd32(const void* at) { uint32_t v; memcpy(&v, at, 4); return swapped(v); }
static void wr32(void* at, uint32_t v) { v = swapped(v); memcpy(at, &v, 4); }

// Calls a host function of one pointer argument as the guest would
static int call_host(uint16_t type, const struct emu_hl_ann* anns, size_t nanns, void* fn, const void* arg, int* result)
{
	const uint32_t stack = emu_arena32_alloc(16, 0);
	if (stack == 0)
		return -ENOMEM;
	const uint32_t word = (uint32_t)(uintptr_t)arg; // the arguments come in the host's byte order
	memcpy((void*)(uintptr_t)(stack + 4), &word, 4);
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.esp = stack;
	const int rc = emu_hostlib32_call(&g_lib, type, anns, nanns, "a test function", fn, &st);
	*result = (int)st.eax;
	(void)emu_arena32_free(stack, true);
	return rc;
}

enum { ROWS = 3 };
struct host_s { int a, n; char* s; };

static uint8_t* g_neighbour; // a guest struct S right after the array, which another thread would use
static int g_neighbour_ok;

static int host_takes_s(struct host_s* s)
{
	if (s->a != 4 || s->n != 5 || strcmp(s->s, "neighbour") != 0)
		return 0;
	s->n = 6;
	return 1;
}

static int host_rows(char** rows)
{
	if (g_neighbour != NULL) {
		int r = 0;
		const int rc = call_host(T_FN_S, NULL, 0, (void*)host_takes_s, g_neighbour, &r);
		g_neighbour_ok = rc == 0 && r == 1 && rd32(g_neighbour + 4) == 6;
	}
	int same = 1;
	for (int i = 0; i < ROWS; i++) {
		same = same && rows[i][0] == 'a' + i;
		rows[i][1] = (char)('0' + i); // the rows are the guest's own memory
	}
	return same;
}

static int host_null(char** rows)
{
	return rows == NULL;
}

// Guest memory, below 4 GiB
static uint8_t* two_pages(void)
{
	for (uintptr_t at = 0x40000000u; at < 0x80000000u; at += 0x100000u) {
		uint8_t* p = mmap((void*)at, 2 * PAGE, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (p == (uint8_t*)at)
			return p;
		if (p != MAP_FAILED)
			munmap(p, 2 * PAGE);
	}
	return NULL;
}

static void test_array(const char* abi_name)
{
	char what[160];
	char* text = (char*)two_pages();
	uint8_t* pages = two_pages();
	if (text == NULL || pages == NULL) {
		check(0, "memory for the guest");
		return;
	}
	for (int i = 0; i < ROWS; i++)
		text[i * 16] = (char)('a' + i);

	// the array is the last of its page, and the next page goes while the bridge reads
	uint8_t* array = pages + PAGE - ROWS * 4;
	for (int i = 0; i < ROWS; i++)
		wr32(array + 4 * i, (uint32_t)(uintptr_t)(text + i * 16));
	g_going = pages + PAGE;
	g_gone = 0;
	int r = 0;
	int rc = call_host(T_FN_ROWS, g_rows_anns, 1, (void*)host_rows, array, &r);
	snprintf(what, sizeof(what), "%s: the memory after an array goes while the array is converted", abi_name);
	check(rc == 0 && r == 1 && g_gone == 1, what);
	check(text[1] == '0' && text[17] == '1' && text[33] == '2', "the library wrote to the guest's rows");

	// nothing at all after it
	g_going = NULL;
	r = 0;
	rc = call_host(T_FN_ROWS, g_rows_anns, 1, (void*)host_rows, array, &r);
	check(rc == 0 && r == 1, "an array that ends where the memory ends");

	// a null array stays one
	rc = call_host(T_FN_ROWS, g_rows_anns, 1, (void*)host_null, NULL, &r);
	check(rc == 0 && r == 1, "a null array");

	// during the call, a struct right after the array is passed to another function
	strcpy(text + 64, "neighbour");
	array = pages;
	for (int i = 0; i < ROWS; i++)
		wr32(array + 4 * i, (uint32_t)(uintptr_t)(text + i * 16));
	g_neighbour = array + 4 * ROWS;
	wr32(g_neighbour, 4);
	wr32(g_neighbour + 4, 5);
	wr32(g_neighbour + 8, (uint32_t)(uintptr_t)(text + 64));
	g_neighbour_ok = 0;
	r = 0;
	rc = call_host(T_FN_ROWS, g_rows_anns, 1, (void*)host_rows, array, &r);
	check(rc == 0 && r == 1, "an array with other data after it");
	check(g_neighbour_ok, "the data after it is converted as what it is when it is passed during the call");
	check(rd32(g_neighbour + 4) == 6, "and what the library wrote there stays after the call");
	g_neighbour = NULL;
	munmap(pages, PAGE);
	munmap(text, 2 * PAGE);
}

enum { FN_LENT = 0x1000, FN_IO = 0x1010 };

static struct emu_hl_guest_result fake_guest(const struct emu_hl_guest_call* call)
{
	struct emu_hl_guest_result r = { 0 };
	char* p = (char*)(uintptr_t)call->words[0];
	if (call->fn == FN_IO) { // (const char* in, char* out)
		memcpy((char*)(uintptr_t)call->words[1], p, 4);
		return r;
	}
	r.integer = memcmp(p, "lent", 4) == 0;
	p[0] = 'L';
	if (call->nargs == 2) {
		uint8_t* s = (uint8_t*)(uintptr_t)call->words[1];
		r.integer = r.integer && rd32(s) == 7 && rd32(s + 4) == 8 && strcmp((char*)(uintptr_t)rd32(s + 8), "after") == 0;
		wr32(s + 4, 9);
	}
	return r;
}

static void test_lent(const char* abi_name)
{
	char what[160];
	uint8_t* pages = mmap(NULL, 2 * PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (pages == MAP_FAILED || (uintptr_t)pages < EMU_GUEST32_TOP) {
		check(0, "host memory above 4 GiB");
		return;
	}
	int (*cb)(char*) = (int (*)(char*))emu_hostlib32_host_callback(&g_lib, "cb", FN_LENT);
	check(cb != NULL, "a host function for a guest callback");
	if (cb == NULL)
		return;
	char* buffer = (char*)pages + PAGE - 4;
	memcpy(buffer, "lent", 4);
	g_going = pages + PAGE;
	g_gone = 0;
	const int r = cb(buffer);
	snprintf(what, sizeof(what), "%s: the memory after a buffer lent to a callback goes while it is copied", abi_name);
	check(r == 1 && g_gone == 1, what);
	check(memcmp(buffer, "Lent", 4) == 0, "what the callback wrote is in the host's buffer");
	g_going = NULL;

	// the host passes a struct that follows the buffer as well
	int (*cb_s)(char*, struct host_s*) =
		(int (*)(char*, struct host_s*))emu_hostlib32_host_callback(&g_lib, "cb_s", FN_LENT);
	struct host_s* s = (struct host_s*)(pages + 16);
	memcpy(pages, "lent", 4);
	strcpy((char*)pages + 64, "after");
	s->a = 7;
	s->n = 8;
	s->s = (char*)pages + 64;
	check(cb_s != NULL && cb_s((char*)pages, s) == 1, "a struct after the buffer is converted as what it is");
	check(s->a == 7 && s->n == 9 && s->s == (char*)pages + 64 && memcmp(pages, "Lent", 4) == 0,
		"and what the callback wrote in both is in the host's memory");

	// and a buffer the callback writes to that follows one it only reads
	int (*cb_io)(const char*, char*) = (int (*)(const char*, char*))emu_hostlib32_host_callback(&g_lib, "cb_io", FN_IO);
	if (cb_io != NULL)
		(void)cb_io((const char*)pages, (char*)pages + 8);
	check(cb_io != NULL && memcmp(pages + 8, "Lent", 4) == 0, "what the callback wrote to a buffer after a constant one");
	munmap(pages, PAGE);
}

int main(void)
{
	static const struct { const char* name; int abi; } abis[] = {
		{ "i386", EMU_HL_ABI_I386 }, { "ppc32", EMU_HL_ABI_PPC32 },
	};
	setvbuf(stdout, NULL, _IONBF, 0);
	for (size_t i = 0; i < sizeof(abis) / sizeof(abis[0]); i++) {
		g_abi = abis[i].abi;
		emu_hostlib32_set_guest(g_abi, fake_guest);
		test_array(abis[i].name);
		test_lent(abis[i].name);
	}
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
