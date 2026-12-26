#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// A host function returns a string through an `unsigned char **` argument, as FcPatternGetString and FT_New_Face's
// family names do, and the string lies above 4 GiB (a host library's own memory). On an x86_64 host, where the low heap
// is on, the i386 guest gets an interned copy. The function type and the library description are made by hand.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_bridge.h"
#include "emu/emu_lowheap32.h"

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

enum { T_VOID, T_INT, T_UCHAR, T_PUCHAR, T_PPUCHAR, T_FN, T_COUNT };

#define SZ(i386, host, ppc) { i386, host, ppc }

// The names of the description, each in a slot of its own; a name is the offset of its slot
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char g_names[][NAME_SIZE] = {
	[T_VOID] = "void",
	[T_INT] = "int",
	[T_UCHAR] = "unsigned char",
	[T_PUCHAR] = "unsigned char *",
	[T_PPUCHAR] = "unsigned char **",
	[T_FN] = "get_string",
};

static const struct emu_hl_type g_types[T_COUNT] = {
	[T_VOID] = { .kind = EMU_HL_VOID, .name = NAME(T_VOID) },
	[T_INT] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME, .size = SZ(4, 4, 4), .align = SZ(4, 4, 4), .name = NAME(T_INT) },
	[T_UCHAR] = { .kind = EMU_HL_UINT, .flags = EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32 | EMU_HL_F_CHAR, .size = SZ(1, 1, 1),
		.align = SZ(1, 1, 1), .name = NAME(T_UCHAR) },
	[T_PUCHAR] = { .kind = EMU_HL_POINTER, .ref = T_UCHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PUCHAR) },
	[T_PPUCHAR] = { .kind = EMU_HL_POINTER, .ref = T_PUCHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4),
		.name = NAME(T_PPUCHAR) },
	[T_FN] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 0, .count = 1, .name = NAME(T_FN) },
};

static const uint16_t g_params[] = { T_PPUCHAR };

static const struct emu_hl_library g_lib = {
	.name = "string_out_test", .soname = "libtest.so", .strings = g_names[0], .types = g_types, .ntypes = T_COUNT, .params = g_params,
};

static unsigned char* g_text;

static int host_get_string(unsigned char** out)
{
	*out = g_text;
	return 0;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	emu_lowheap32_enable();
	emu_hostlib32_set_guest(EMU_HL_ABI_I386, NULL);

	g_text = mmap((void*)0x200000000ULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (g_text == MAP_FAILED || (uintptr_t)g_text < EMU_GUEST32_TOP) {
		printf("FAIL: cannot map memory above 4 GiB\n");
		return 1;
	}
	strcpy((char*)g_text, "DejaVu Sans");

	const uint32_t stack = emu_arena32_alloc(64, 0), out = emu_arena32_alloc(4, 0);
	if (!stack || !out)
		return 1;
	memcpy((void*)(uintptr_t)(stack + 4), &out, sizeof(out)); // above the return address
	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.esp = stack;
	state.eax = 0xdead;

	const int rc = emu_hostlib32_call(&g_lib, T_FN, NULL, 0, "get_string", (void*)host_get_string, &state);
	check(rc == 0 && state.eax == 0, "the call is made");
	uint32_t text = 0;
	memcpy(&text, (const void*)(uintptr_t)out, sizeof(text));
	check(text != 0 && strcmp((const char*)(uintptr_t)text, "DejaVu Sans") == 0,
		"the guest reads the string through the pointer it got");

	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
