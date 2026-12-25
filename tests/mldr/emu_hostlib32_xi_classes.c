#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Regression test for i386 under FEX on aarch64 (emu_lowheap32 disabled):
// host libXi allocates XIDeviceInfo and its polymorphic XIAnyClassInfo entries
// above 4 GiB. Verifies that XIQueryDevice returns non-NULL < 4 GiB guest
// pointers for every device class and that XIFreeDeviceInfo receives the
// exact original host XIDeviceInfo pointer back.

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

static uint32_t rd32(uint32_t addr)
{
	uint32_t v;
	memcpy(&v, (const void*)(uintptr_t)addr, sizeof(v));
	return v;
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
	unsigned long* labels = (unsigned long*)(high + off); off += 32;
	unsigned char* mask = (unsigned char*)(high + off); off += 16;
	struct host_xi_key_class* kc = (struct host_xi_key_class*)(high + off); off += 64;
	int* keycodes = (int*)(high + off); off += 32;
	struct host_xi_touch_class* tc = (struct host_xi_touch_class*)(high + off); off += 32;
	char* dev_name = (char*)(high + off);

	strcpy(dev_name, "mock-pointer");

	sc->type = 3; sc->sourceid = 7; sc->number = 2; sc->scroll_type = 1; sc->increment = 120.0; sc->flags = 1;

	labels[0] = 0x101UL; labels[1] = 0x202UL;
	mask[0] = 0x00; mask[1] = 0x55;
	bc->type = 1; bc->sourceid = 7; bc->num_buttons = 2; bc->labels = labels; bc->state.mask_len = 2; bc->state.mask = mask;

	keycodes[0] = 38; keycodes[1] = 39;
	kc->type = 0; kc->sourceid = 8; kc->num_keycodes = 2; kc->keycodes = keycodes;

	tc->type = 8; tc->sourceid = 9; tc->mode = 1; tc->num_touches = 10;

	cls_arr[0] = sc; cls_arr[1] = bc; cls_arr[2] = kc; cls_arr[3] = tc;

	dev->deviceid = 5; dev->name = dev_name; dev->use = 4; dev->attachment = 2; dev->enabled = 1;
	dev->num_classes = 4; dev->classes = cls_arr;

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
	check(rd32(gdev + 20) == 4, "num_classes == 4");
	uint32_t gcls_arr = rd32(gdev + 24);
	check(gcls_arr != 0, "guest classes array is non-NULL");
	if (gcls_arr == 0)
		goto out;

	uint32_t gsc = rd32(gcls_arr + 0);
	uint32_t gbc = rd32(gcls_arr + 4);
	uint32_t gkc = rd32(gcls_arr + 8);
	uint32_t gtc = rd32(gcls_arr + 12);
	check(gsc != 0, "classes[0] (XIScrollClassInfo) is non-NULL");
	check(gbc != 0, "classes[1] (XIButtonClassInfo) is non-NULL");
	check(gkc != 0, "classes[2] (XIKeyClassInfo) is non-NULL");
	check(gtc != 0, "classes[3] (XITouchClassInfo, EMU_HL_F_SAME) is non-NULL");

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
