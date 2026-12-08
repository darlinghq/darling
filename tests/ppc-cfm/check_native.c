/* SPDX-License-Identifier: GPL-3.0-only */
/* The environment of the bridge routines in the real LaunchCFMApp (cfm_native.c) on the build machine: QuickDraw from routines
   that a fake find returns, in place of the QD ppc slice, and the host's lookup walk over the images of InterfaceLib. What a
   routine does with the environment is check_bridge.c's. */
#include "cfm_native.h"
#include "cfm_libmap.h"
#include "cfm_qd.h"
#include "cfm_test.h"

enum { GUEST_BASE = 0x30000000, PAGES = 2 };

static uint8_t arena[PAGES * CFM_PAGE_SIZE];

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (length != CFM_PAGE_SIZE)
		return 0;
	*host = arena;
	*address = GUEST_BASE;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

/* ---- the fake QD: every record has bytes of its own ---- */

static unsigned cursor_calls;

static void fill(void *record, size_t size, unsigned seed)
{
	size_t i;

	for (i = 0; i < size; i++)
		((uint8_t *)record)[i] = (uint8_t)(seed + i);
}

static void fake_get_port(uint32_t *port) { *port = 0x0BADF00Du; }
static void *fake_white(void *r) { fill(r, 8, 0x10); return r; }
static void *fake_black(void *r) { fill(r, 8, 0x20); return r; }
static void *fake_gray(void *r) { fill(r, 8, 0x30); return r; }
static void *fake_ltgray(void *r) { fill(r, 8, 0x40); return r; }
static void *fake_dkgray(void *r) { fill(r, 8, 0x50); return r; }
static void *fake_arrow(void *r) { fill(r, 68, 0x60); return r; }
static void *fake_bits(void *r) { fill(r, 14, 0xB0); return r; }
static void fake_init_cursor(void) { cursor_calls++; }

/* what the port routines were called with, by routine: SetPort, SetGWorld, SetPortWindowPort, SetPortDialogPort */
static unsigned port_calls[4];
static void *port_arg[4], *gworld_device;
static void fake_set_port(void *p) { port_calls[0]++; port_arg[0] = p; }
static void fake_set_gworld(void *p, void *d) { port_calls[1]++; port_arg[1] = p; gworld_device = d; }
static void fake_set_window_port(void *p) { port_calls[2]++; port_arg[2] = p; }
static void fake_set_dialog_port(void *p) { port_calls[3]++; port_arg[3] = p; }

#define FN(f) ((cfm_native_fn)(f))
static const struct { const char *name; cfm_native_fn fn; } qd[] = {
	{ "GetPort", FN(fake_get_port) }, { "GetQDGlobalsWhite", FN(fake_white) },
	{ "GetQDGlobalsBlack", FN(fake_black) }, { "GetQDGlobalsGray", FN(fake_gray) },
	{ "GetQDGlobalsLightGray", FN(fake_ltgray) }, { "GetQDGlobalsDarkGray", FN(fake_dkgray) },
	{ "GetQDGlobalsArrow", FN(fake_arrow) }, { "GetQDGlobalsScreenBits", FN(fake_bits) },
	{ "InitCursor", FN(fake_init_cursor) },
	{ "SetPort", FN(fake_set_port) }, { "SetGWorld", FN(fake_set_gworld) },
	{ "SetPortWindowPort", FN(fake_set_window_port) }, { "SetPortDialogPort", FN(fake_set_dialog_port) },
};
enum { QD_COUNT = sizeof qd / sizeof qd[0] };

static const char *missing;  /* the name that find does not have */
static unsigned find_calls;

static cfm_native_fn fake_find(void *ctx, const char *name)
{
	unsigned i;

	(void)ctx;
	find_calls++;
	for (i = 0; i < QD_COUNT; i++)
		if (strcmp(name, qd[i].name) == 0 && (missing == NULL || strcmp(name, missing) != 0))
			return qd[i].fn;
	return NULL;
}

static int bytes_are(const uint8_t *p, size_t n, unsigned seed)
{
	size_t i;

	for (i = 0; i < n; i++)
		if (p[i] != (uint8_t)(seed + i))
			return 0;
	return 1;
}

static const char *refused_image;  /* the image that open_library refuses */

static int fake_open(void *ctx, const char *path)
{
	(void)ctx;
	return refused_image == NULL || strcmp(path, refused_image) != 0;
}

static struct cfm_host fake_host(void)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.open_library = fake_open;
	h.map = fake_map;
	h.flush = fake_flush;
	return h;
}

static void test_init(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	uint8_t rec[CFM_QD_CURSOR_SIZE];
	const char *why = cfm_native_init(&n, &h, fake_find, NULL);

	CHECK("every routine is found", why == NULL);
	if (why != NULL)
		return;
	CHECK("the environment has the source, the pool and the call", n.env.qd == &n.qd && n.env.upp == &n.upp
		&& n.env.call != NULL && n.env.guest != NULL && n.env.init_cursor != NULL && n.env.host == &h);
	CHECK("the current port is what GetPort answers", n.qd.the_port(n.qd.ctx) == 0x0BADF00Du);
	n.qd.pattern(n.qd.ctx, CFM_QD_WHITE, rec);
	CHECK("white is GetQDGlobalsWhite's", bytes_are(rec, 8, 0x10));
	n.qd.pattern(n.qd.ctx, CFM_QD_BLACK, rec);
	CHECK("black is GetQDGlobalsBlack's", bytes_are(rec, 8, 0x20));
	n.qd.pattern(n.qd.ctx, CFM_QD_GRAY, rec);
	CHECK("gray is GetQDGlobalsGray's", bytes_are(rec, 8, 0x30));
	n.qd.pattern(n.qd.ctx, CFM_QD_LTGRAY, rec);
	CHECK("light gray is GetQDGlobalsLightGray's", bytes_are(rec, 8, 0x40));
	n.qd.pattern(n.qd.ctx, CFM_QD_DKGRAY, rec);
	CHECK("dark gray is GetQDGlobalsDarkGray's", bytes_are(rec, 8, 0x50));
	n.qd.arrow(n.qd.ctx, rec);
	CHECK("the arrow is GetQDGlobalsArrow's, whole", bytes_are(rec, 68, 0x60));
	n.qd.screen_bits(n.qd.ctx, rec);
	CHECK("the screen bits are GetQDGlobalsScreenBits's, whole", bytes_are(rec, 14, 0xB0));
	n.env.init_cursor(n.env.ctx);
	CHECK("InitCursor is Darling's", cursor_calls == 1);
	n.env.change_port(n.env.ctx, CFM_PORT_SET_PORT, 0x30001000u, 0);
	n.env.change_port(n.env.ctx, CFM_PORT_SET_GWORLD, 0x30002000u, 0x30003000u);
	n.env.change_port(n.env.ctx, CFM_PORT_SET_WINDOW_PORT, 0x30004000u, 0);
	n.env.change_port(n.env.ctx, CFM_PORT_SET_DIALOG_PORT, 0x30005000u, 0);
	CHECK("each port change reaches its own routine, once", port_calls[0] == 1 && port_calls[1] == 1 && port_calls[2] == 1
		&& port_calls[3] == 1);
	CHECK("with its guest address as the pointer", port_arg[0] == (void *)(uintptr_t)0x30001000u
		&& port_arg[1] == (void *)(uintptr_t)0x30002000u && port_arg[2] == (void *)(uintptr_t)0x30004000u
		&& port_arg[3] == (void *)(uintptr_t)0x30005000u);
	CHECK("and SetGWorld the device too", gworld_device == (void *)(uintptr_t)0x30003000u);
	CHECK("thePort's address is kept in the environment, 0 until InitGraf says", n.env.the_port_at == &n.the_port_at
		&& n.the_port_at == 0);
	cfm_upp_destroy(&n.upp);
}

static void test_missing(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	unsigned i;

	for (i = 0; i < QD_COUNT; i++) {
		const char *why;

		missing = qd[i].name;
		why = cfm_native_init(&n, &h, fake_find, NULL);
		CHECK("a routine that is not found is named", why != NULL && strstr(why, qd[i].name) != NULL
			&& strstr(why, "InterfaceLib") != NULL);
	}
	missing = NULL;
	refused_image = cfm_library_group("InterfaceLib")->images[1];
	{
		const char *why = cfm_native_init(&n, &h, fake_find, NULL);

		CHECK("an image that does not load is named, with its path", why != NULL && strstr(why, refused_image) != NULL);
	}
	refused_image = NULL;
	h.flush = NULL;
	CHECK("a host that cannot flush has no descriptor pool, and says so", cfm_native_init(&n, &h, fake_find, NULL) != NULL);
}

static void test_guest(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	uint8_t buffer[16];

	CHECK("init", cfm_native_init(&n, &h, fake_find, NULL) == NULL);
	CHECK("a guest address is the host address", n.env.guest(n.env.ctx, (uint32_t)(uintptr_t)buffer & 0xFFFFFFFFu, 1)
		== (uint8_t *)(uintptr_t)((uint32_t)(uintptr_t)buffer & 0xFFFFFFFFu));
	CHECK("a range up to the end of the 32 bit space is guest memory", n.env.guest(n.env.ctx, 0xFFFFFFF0u, 16) != NULL);
	CHECK("the first page ends where the second begins", n.env.guest(n.env.ctx, CFM_PAGE_SIZE, 1) != NULL
		&& n.env.guest(n.env.ctx, CFM_PAGE_SIZE - 1, 1) == NULL);
	CHECK("an address in the first page is not guest memory", n.env.guest(n.env.ctx, 0x10, 4) == NULL
		&& n.env.guest(n.env.ctx, 0, 1) == NULL);
	CHECK("a range that wraps past it is not", n.env.guest(n.env.ctx, 0xFFFFFFF1u, 16) == NULL);
	CHECK("not even by one byte", n.env.guest(n.env.ctx, 0xFFFFFFFFu, 2) == NULL);
	cfm_upp_destroy(&n.upp);
}

static uint32_t sum8(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h)
{
	return a + 10 * b + 100 * c + 1000 * d + 10000 * e + 100000 * f + 1000000 * g + 10000000 * h;
}

static void test_call(void)
{
	static const uint32_t args[CFM_INVOKE_ARGS] = { 1, 2, 3, 4, 5, 6, 7, 8 };

	CHECK("a guest routine gets the eight words as its parameters, r9 and r10 included", cfm_native_call(sum8, args) == 87654321u);
}

/* ---- the lookup walk ---- */

static const struct cfm_library_group *group;
static unsigned lookups;
static const char *asked[16];

/* the second image of the group has "second_only", every image has "everywhere" */
static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	unsigned i, index = 0;

	(void)ctx;
	for (i = 0; i < group->image_count; i++)
		if (strcmp(path, group->images[i]) == 0)
			index = i;
	if (lookups < 16)
		asked[lookups] = path;
	lookups++;
	if (strcmp(name, "second_only") == 0 && index == 1) {
		*address = 0x40001000u;
		return 1;
	}
	if (strcmp(name, "everywhere") == 0) {
		*address = 0x40002000u + index;
		return 1;
	}
	return 0;
}

static void test_find(void)
{
	struct cfm_host h = fake_host();

	group = cfm_library_group("InterfaceLib");
	CHECK("InterfaceLib has a group of images", group != NULL && group->image_count >= 2);
	h.lookup = fake_lookup;
	CHECK("the first image that has the name answers, as a pointer", cfm_native_find_in_toolbox(&h, "everywhere")
		== (cfm_native_fn)(uintptr_t)0x40002000u && lookups == 1 && asked[0] == group->images[0]);
	lookups = 0;
	CHECK("a name that a later image has is found there", cfm_native_find_in_toolbox(&h, "second_only")
		== (cfm_native_fn)(uintptr_t)0x40001000u && lookups == 2 && asked[0] == group->images[0] && asked[1] == group->images[1]);
	lookups = 0;
	CHECK("a name that no image has is NULL, after every image was asked", cfm_native_find_in_toolbox(&h, "nowhere") == NULL
		&& lookups == group->image_count);
}

int main(void)
{
	test_init();
	test_missing();
	test_guest();
	test_call();
	test_find();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
