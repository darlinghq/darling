#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Regression test for i386 under FEX on aarch64 (emu_lowheap32 disabled):
// host libXi allocates XIDeviceInfo and its polymorphic XIAnyClassInfo entries
// above 4 GiB. Verifies that XIQueryDevice returns non-NULL < 4 GiB guest
// pointers for every device class, preserves non-string byte masks (including
// mask_len 0 and 1), distinguishes .rodata from .data host globals, preserves
// uncounted const unsigned char* strings, and resolves/syncs mutable TWIN_HOST
// pointers first exposed as const.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"
#include "emu/emu_lowheap32.h"

extern const struct emu_hl_library emu_hl_lib_Xi;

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

struct host_xi_button_state {
	int mask_len;
	unsigned char* mask;
};

struct host_xi_button_class {
	int type;
	int sourceid;
	int num_buttons;
	unsigned long* labels;
	struct host_xi_button_state state;
};

struct host_xi_key_class {
	int type;
	int sourceid;
	int num_keycodes;
	int* keycodes;
};

struct host_xi_scroll_class {
	int type;
	int sourceid;
	int number;
	int scroll_type;
	double increment;
	int flags;
};

struct host_xi_touch_class {
	int type;
	int sourceid;
	int mode;
	int num_touches;
};

struct host_xi_device_info {
	int deviceid;
	char* name;
	int use;
	int attachment;
	int enabled;
	int num_classes;
	void** classes;
};

static struct host_xi_device_info* g_host_devices;
static int g_host_count;
static void* g_freed_ptr;
static int g_free_calls;

static struct host_xi_device_info* fake_xi_query_device(void* display, int deviceid, int* num_devices)
{
	(void)display;
	(void)deviceid;
	if (num_devices != NULL)
		*num_devices = g_host_count;
	return g_host_devices;
}

static void fake_xi_free_device_info(struct host_xi_device_info* info)
{
	g_freed_ptr = info;
	g_free_calls++;
}

// Custom descriptor for .rodata vs .data, uncounted const unsigned char*, and const->mut TWIN_HOST sync.
enum { T_INT, T_PINT, T_PCINT, T_UCHAR, T_PUCHAR, T_PCUCHAR, T_BOX, T_PBOX, T_FN_BOX, T_FN_CSTR, T_FN_CPINT, T_FN_MUTI, T_FN_MUTU, T_COUNT };
#define SZ(i386, host, ppc) { i386, host, ppc }

// The names of the description, each in a slot of its own; a name is the offset of its slot
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char g_names[][NAME_SIZE] = {
	[T_INT] = "int",
	[T_PINT] = "int *",
	[T_PCINT] = "const int *",
	[T_UCHAR] = "unsigned char",
	[T_PUCHAR] = "unsigned char *",
	[T_PCUCHAR] = "const unsigned char *",
	[T_BOX] = "struct box",
	[T_PBOX] = "struct box *",
	[T_FN_BOX] = "get_box",
	[T_FN_CSTR] = "get_cstr",
	[T_FN_CPINT] = "get_cpint",
	[T_FN_MUTI] = "check_mut_int",
	[T_FN_MUTU] = "check_mut_uchar",
	[T_COUNT + 0] = "ro",
	[T_COUNT + 1] = "rw",
};

static const struct emu_hl_type g_types[T_COUNT] = {
	[T_INT] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_SAME, .size = SZ(4, 4, 4), .align = SZ(4, 4, 4), .name = NAME(T_INT) },
	[T_PINT] = { .kind = EMU_HL_POINTER, .ref = T_INT, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PINT) },
	[T_PCINT] = { .kind = EMU_HL_POINTER, .flags = EMU_HL_F_CONST, .ref = T_INT, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PCINT) },
	[T_UCHAR] = { .kind = EMU_HL_UINT, .flags = EMU_HL_F_CHAR | EMU_HL_F_SAME | EMU_HL_F_SAME_PPC32, .size = SZ(1, 1, 1), .align = SZ(1, 1, 1), .name = NAME(T_UCHAR) },
	[T_PUCHAR] = { .kind = EMU_HL_POINTER, .ref = T_UCHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PUCHAR) },
	[T_PCUCHAR] = { .kind = EMU_HL_POINTER, .flags = EMU_HL_F_CONST, .ref = T_UCHAR, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PCUCHAR) },
	[T_BOX] = { .kind = EMU_HL_STRUCT, .first = 0, .count = 2, .size = SZ(8, 16, 8), .align = SZ(4, 8, 4), .name = NAME(T_BOX) },
	[T_PBOX] = { .kind = EMU_HL_POINTER, .ref = T_BOX, .size = SZ(4, 8, 4), .align = SZ(4, 8, 4), .name = NAME(T_PBOX) },
	[T_FN_BOX] = { .kind = EMU_HL_FUNCTION, .ref = T_PBOX, .first = 0, .count = 0, .name = NAME(T_FN_BOX) },
	[T_FN_CSTR] = { .kind = EMU_HL_FUNCTION, .ref = T_PCUCHAR, .first = 0, .count = 0, .name = NAME(T_FN_CSTR) },
	[T_FN_CPINT] = { .kind = EMU_HL_FUNCTION, .ref = T_PCINT, .first = 0, .count = 0, .name = NAME(T_FN_CPINT) },
	[T_FN_MUTI] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 0, .count = 1, .name = NAME(T_FN_MUTI) },
	[T_FN_MUTU] = { .kind = EMU_HL_FUNCTION, .ref = T_INT, .first = 1, .count = 1, .name = NAME(T_FN_MUTU) },
};

static const struct emu_hl_field g_fields[] = {
	{ .type = T_PINT, .offset_bits = SZ(0, 0, 0), .name = NAME(T_COUNT + 0) },
	{ .type = T_PINT, .offset_bits = SZ(32, 64, 32), .name = NAME(T_COUNT + 1) },
};
static const uint16_t g_params[] = { T_PINT, T_PUCHAR };
static const struct emu_hl_library g_lib = {
	.name = "xi_extra_test", .soname = "libxiextra.so", .strings = g_names[0], .types = g_types, .ntypes = T_COUNT,
	.fields = g_fields, .params = g_params,
};

struct host_box { int* ro; int* rw; };
static const int g_ro_val = 0x11223344;
static int g_rw_val = 0x55667788;
static struct host_box* g_host_box;
static int* g_expected_mut_int;
static unsigned char* g_expected_mut_uchar;

static struct host_box* fake_get_box(void) { return g_host_box; }
static const unsigned char* fake_get_cstr(void) { return (const unsigned char*)"mock-gl-string"; }
static const int* fake_get_cpint(void) { return g_expected_mut_int; }
static int fake_check_mut_int(int* p) { return p == g_expected_mut_int && *p == 0x13579bdf; }
static int fake_check_mut_uchar(unsigned char* p) { return p == g_expected_mut_uchar && p[0] == 0xa5; }

static uint32_t rd32(uint32_t addr)
{
	uint32_t v;
	memcpy(&v, (const void*)(uintptr_t)addr, sizeof(v));
	return v;
}

static void wr32(uint32_t addr, uint32_t v)
{
	memcpy((void*)(uintptr_t)addr, &v, sizeof(v));
}

static double rd64f(uint32_t addr)
{
	double v;
	memcpy(&v, (const void*)(uintptr_t)addr, sizeof(v));
	return v;
}

static uint8_t* map_above_4g(size_t size)
{
	static const uintptr_t hints[] = { 0x200000000ULL, 0x400000000ULL, 0x1000000000ULL, 0x2000000000ULL };
	for (size_t i = 0; i < sizeof(hints) / sizeof(hints[0]); i++) {
		void* p = mmap((void*)hints[i], size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (p != MAP_FAILED) {
			if ((uintptr_t)p >= EMU_GUEST32_TOP)
				return (uint8_t*)p;
			munmap(p, size);
		}
	}
	return NULL;
}

int main(void)
{
	int ret = 1;
	uint8_t* high = map_above_4g(4096);
	if (high == NULL) {
		fprintf(stderr, "FAIL: could not mmap anonymous page above 4 GiB\n");
		return 1;
	}
	check(!emu_lowheap32_enabled(), "emu_lowheap32 is disabled (matches aarch64 i386-under-FEX)");
	check((uintptr_t)high >= EMU_GUEST32_TOP, "mock host libXi structs mapped above 4 GiB");

	size_t off = 0;
	struct host_xi_device_info* dev = (struct host_xi_device_info*)(high + off); off += 64;
	void** cls_arr = (void**)(high + off); off += 64;
	struct host_xi_scroll_class* sc = (struct host_xi_scroll_class*)(high + off); off += 64;
	struct host_xi_button_class* bc = (struct host_xi_button_class*)(high + off); off += 64;
	struct host_xi_button_class* bc1 = (struct host_xi_button_class*)(high + off); off += 64;
	struct host_xi_button_class* bc0 = (struct host_xi_button_class*)(high + off); off += 64;
	unsigned long* labels = (unsigned long*)(high + off); off += 32;
	unsigned char* mask = (unsigned char*)(high + off); off += 16;
	unsigned char* mask1 = (unsigned char*)(high + off); off += 16;
	unsigned char* mask0 = (unsigned char*)(high + off); off += 16;
	struct host_xi_key_class* kc = (struct host_xi_key_class*)(high + off); off += 64;
	int* keycodes = (int*)(high + off); off += 32;
	struct host_xi_touch_class* tc = (struct host_xi_touch_class*)(high + off); off += 32;
	int* mut_int = (int*)(high + off); off += 16;
	struct host_box* box = (struct host_box*)(high + off); off += 32;
	char* dev_name = (char*)(high + off);

	strcpy(dev_name, "mock-pointer");

	sc->type = 3; sc->sourceid = 7; sc->number = 2; sc->scroll_type = 1; sc->increment = 120.0; sc->flags = 1;

	labels[0] = 0x101UL; labels[1] = 0x202UL;
	mask[0] = 0x00; mask[1] = 0x55;
	bc->type = 1; bc->sourceid = 7; bc->num_buttons = 2; bc->labels = labels; bc->state.mask_len = 2; bc->state.mask = mask;

	mask1[0] = 0x5a; mask1[1] = 0x41; mask1[2] = 0x42; mask1[3] = 0x00;
	bc1->type = 1; bc1->sourceid = 7; bc1->num_buttons = 1; bc1->labels = labels; bc1->state.mask_len = 1; bc1->state.mask = mask1;

	mask0[0] = 0x77;
	bc0->type = 1; bc0->sourceid = 7; bc0->num_buttons = 0; bc0->labels = NULL; bc0->state.mask_len = 0; bc0->state.mask = mask0;

	keycodes[0] = 38; keycodes[1] = 39;
	kc->type = 0; kc->sourceid = 8; kc->num_keycodes = 2; kc->keycodes = keycodes;

	tc->type = 8; tc->sourceid = 9; tc->mode = 1; tc->num_touches = 10;

	cls_arr[0] = sc; cls_arr[1] = bc; cls_arr[2] = kc; cls_arr[3] = tc; cls_arr[4] = bc1; cls_arr[5] = bc0;

	dev->deviceid = 5; dev->name = dev_name; dev->use = 4; dev->attachment = 2; dev->enabled = 1;
	dev->num_classes = 6; dev->classes = cls_arr;

	g_host_devices = dev;
	g_host_count = 1;

	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* qfn = emu_hl_find("XIQueryDevice", &lib);
	check(qfn != NULL && lib == &emu_hl_lib_Xi, "found XIQueryDevice in Xi hostlib description");
	const struct emu_hl_library* flib = NULL;
	const struct emu_hl_func* ffn = emu_hl_find("XIFreeDeviceInfo", &flib);
	check(ffn != NULL && flib == &emu_hl_lib_Xi, "found XIFreeDeviceInfo in Xi hostlib description");
	if (qfn == NULL || ffn == NULL)
		goto out;

	emu_hostlib32_set_guest(EMU_HL_ABI_I386, NULL);

	uint32_t gcount_slot = emu_arena32_alloc(4, 0);
	uint32_t gstack_mem = emu_arena32_alloc(64, 0);
	check(gcount_slot != 0 && gstack_mem != 0, "allocated guest stack and count slots below 4 GiB");
	if (gcount_slot == 0 || gstack_mem == 0)
		goto out;
	memset((void*)(uintptr_t)gcount_slot, 0, 4);

	uint32_t qargs[4] = { 0, 0, 0, gcount_slot };
	memcpy((void*)(uintptr_t)gstack_mem, qargs, sizeof(qargs));
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.esp = gstack_mem;

	int rc = emu_hostlib32_call(lib, qfn->type, &lib->anns[qfn->ann_first], qfn->ann_count,
		"XIQueryDevice", (void*)fake_xi_query_device, &st);
	check(rc == 0, "XIQueryDevice call succeeded");

	uint32_t gdev = st.eax;
	check(gdev != 0 && gdev < (uint32_t)0xffffffffU, "guest XIDeviceInfo* is non-NULL below 4 GiB");
	check(rd32(gcount_slot) == 1, "guest num_devices is 1");
	if (gdev == 0)
		goto out;

	check(rd32(gdev + 0) == 5, "deviceid == 5");
	uint32_t gname = rd32(gdev + 4);
	check(gname != 0 && strcmp((const char*)(uintptr_t)gname, "mock-pointer") == 0, "dev->name == mock-pointer");
	check(rd32(gdev + 8) == 4 && rd32(gdev + 12) == 2 && rd32(gdev + 16) == 1, "use/attachment/enabled preserved");
	check(rd32(gdev + 20) == 6, "num_classes == 6");
	uint32_t gcls_arr = rd32(gdev + 24);
	check(gcls_arr != 0, "guest classes array is non-NULL");
	if (gcls_arr == 0)
		goto out;

	uint32_t gsc = rd32(gcls_arr + 0);
	uint32_t gbc = rd32(gcls_arr + 4);
	uint32_t gkc = rd32(gcls_arr + 8);
	uint32_t gtc = rd32(gcls_arr + 12);
	uint32_t gbc1 = rd32(gcls_arr + 16);
	uint32_t gbc0 = rd32(gcls_arr + 20);
	check(gsc != 0, "classes[0] (XIScrollClassInfo) is non-NULL");
	check(gbc != 0, "classes[1] (XIButtonClassInfo) is non-NULL");
	check(gkc != 0, "classes[2] (XIKeyClassInfo) is non-NULL");
	check(gtc != 0, "classes[3] (XITouchClassInfo, EMU_HL_F_SAME) is non-NULL");
	check(gbc1 != 0, "classes[4] (XIButtonClassInfo mask_len=1) is non-NULL");
	check(gbc0 != 0, "classes[5] (XIButtonClassInfo mask_len=0) is non-NULL");

	if (gsc != 0) {
		check(rd32(gsc + 0) == 3 && rd32(gsc + 4) == 7 && rd32(gsc + 8) == 2 && rd32(gsc + 12) == 1,
			"XIScrollClassInfo header fields preserved");
		check(rd64f(gsc + 16) == 120.0, "XIScrollClassInfo.increment == 120.0");
		check(rd32(gsc + 24) == 1, "XIScrollClassInfo.flags == 1");
	}
	if (gbc != 0) {
		check(rd32(gbc + 0) == 1 && rd32(gbc + 8) == 2, "XIButtonClassInfo type/num_buttons");
		uint32_t glabels = rd32(gbc + 12);
		check(glabels != 0 && rd32(glabels + 0) == 0x101U && rd32(glabels + 4) == 0x202U,
			"XIButtonClassInfo.labels[0..1] preserved");
		uint32_t gmask = rd32(gbc + 20);
		check(rd32(gbc + 16) == 2 && gmask != 0 &&
			((const uint8_t*)(uintptr_t)gmask)[0] == 0x00 && ((const uint8_t*)(uintptr_t)gmask)[1] == 0x55,
			"XIButtonClassInfo.state.mask preserves leading NUL and byte 1");
	}
	if (gkc != 0) {
		uint32_t gkeys = rd32(gkc + 12);
		check(rd32(gkc + 0) == 0 && rd32(gkc + 8) == 2 && gkeys != 0 && rd32(gkeys + 0) == 38,
			"XIKeyClassInfo fields and keycodes[0] == 38");
	}
	if (gtc != 0) {
		check(rd32(gtc + 0) == 8 && rd32(gtc + 4) == 9 && rd32(gtc + 8) == 1 && rd32(gtc + 12) == 10,
			"XITouchClassInfo (EMU_HL_F_SAME) fields preserved");
	}

	uint32_t gmask1 = 0;
	if (gbc1 != 0) {
		gmask1 = rd32(gbc1 + 20);
		check(rd32(gbc1 + 16) == 1 && gmask1 != 0 && ((uint8_t*)(uintptr_t)gmask1)[0] == 0x5a,
			"XIButtonClassInfo mask_len=1 preserves byte 0 (0x5a)");
	}
	if (gbc0 != 0) {
		uint32_t gmask0 = rd32(gbc0 + 20);
		check(rd32(gbc0 + 16) == 0 && gmask0 != 0, "XIButtonClassInfo mask_len=0 yields non-NULL twin");
	}

	// Custom descriptor checks: .rodata vs .data, uncounted const unsigned char*, const->mut TWIN_HOST sync.
	check((uintptr_t)&g_ro_val >= EMU_GUEST32_TOP && (uintptr_t)&g_rw_val >= EMU_GUEST32_TOP,
		"static .rodata and .data globals sit above 4 GiB");
	box->ro = (int*)&g_ro_val;
	box->rw = &g_rw_val;
	g_host_box = box;
	*mut_int = 0x01020304;
	g_expected_mut_int = mut_int;
	g_expected_mut_uchar = mask1;

	uint32_t args0[1] = { 0 };
	memcpy((void*)(uintptr_t)gstack_mem, args0, sizeof(args0));
	memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
	rc = emu_hostlib32_call(&g_lib, T_FN_BOX, NULL, 0, "get_box", (void*)fake_get_box, &st);
	check(rc == 0 && st.eax != 0, "get_box succeeded");
	if (st.eax != 0) {
		check(rd32(st.eax + 0) == 0, ".rodata global field nulled by in_host_rodata");
		uint32_t grw = rd32(st.eax + 4);
		check(grw != 0 && rd32(grw) == 0x55667788U, ".data global field NOT nulled and value preserved");
	}

	memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
	rc = emu_hostlib32_call(&g_lib, T_FN_CSTR, NULL, 0, "get_cstr", (void*)fake_get_cstr, &st);
	check(rc == 0 && st.eax != 0 && strcmp((const char*)(uintptr_t)st.eax, "mock-gl-string") == 0,
		"uncounted const unsigned char* string preserved");

	memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
	rc = emu_hostlib32_call(&g_lib, T_FN_CPINT, NULL, 0, "get_cpint", (void*)fake_get_cpint, &st);
	uint32_t gcp = st.eax;
	check(rc == 0 && gcp != 0 && rd32(gcp) == 0x01020304U, "const int* heap twin created");
	if (gcp != 0) {
		wr32(gcp, 0x13579bdfU);
		uint32_t margs[2] = { 0, gcp };
		memcpy((void*)(uintptr_t)gstack_mem, margs, sizeof(margs));
		memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
		rc = emu_hostlib32_call(&g_lib, T_FN_MUTI, NULL, 0, "check_mut_int", (void*)fake_check_mut_int, &st);
		check(rc == 0 && st.eax == 1 && *mut_int == 0x13579bdf,
			"const->mutable TWIN_HOST returns original host ptr and syncs guest write");
	}

	if (gmask1 != 0) {
		((uint8_t*)(uintptr_t)gmask1)[0] = 0xa5;
		uint32_t uargs[2] = { 0, gmask1 };
		memcpy((void*)(uintptr_t)gstack_mem, uargs, sizeof(uargs));
		memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
		rc = emu_hostlib32_call(&g_lib, T_FN_MUTU, NULL, 0, "check_mut_uchar", (void*)fake_check_mut_uchar, &st);
		check(rc == 0 && st.eax == 1 && mask1[0] == 0xa5,
			"mask_len=1 unsigned char* is a mutable TWIN_HOST (not interned string)");
	}

	uint32_t fargs[2] = { 0, gdev };
	memcpy((void*)(uintptr_t)gstack_mem, fargs, sizeof(fargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack_mem;
	rc = emu_hostlib32_call(flib, ffn->type, &flib->anns[ffn->ann_first], ffn->ann_count,
		"XIFreeDeviceInfo", (void*)fake_xi_free_device_info, &st);
	check(rc == 0 && g_free_calls == 1 && g_freed_ptr == dev,
		"XIFreeDeviceInfo received exact original host XIDeviceInfo*");

	ret = failures ? 1 : 0;
out:
	munmap(high, 4096);
	printf("%d failure(s)\n", failures);
	return ret;
}
