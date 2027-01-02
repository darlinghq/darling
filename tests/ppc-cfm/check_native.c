/* SPDX-License-Identifier: GPL-3.0-only */
/* The environment of the bridge routines in the real LaunchCFMApp (cfm_native.c) on the build machine: QuickDraw from routines
   that a fake find returns, in place of the QD ppc slice, and the host's lookup walk over the images of InterfaceLib. What a
   routine does with the environment is check_bridge.c's. */
#include "cfm_native.h"
#include "classic_toolbox.h"
#include "cfm_libmap.h"
#include "cfm_qd.h"
#include "cfm_test.h"
#include "cfm_toolbox.h"

enum { GUEST_BASE = 0x30000000, PAGES = 4, TB_CODE = 0x50000000 };

static uint8_t arena[PAGES * CFM_PAGE_SIZE];
static unsigned pages_given;
static int map_fails;

/* the pages of the arena in turn: the first is the one that cfm_native_init keeps for the Toolbox calls */
static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (length != CFM_PAGE_SIZE || map_fails || pages_given == PAGES)
		return 0;
	*host = arena + pages_given * CFM_PAGE_SIZE;
	memset(*host, 0, CFM_PAGE_SIZE);  /* a map is zeroed */
	*address = GUEST_BASE + pages_given * CFM_PAGE_SIZE;
	pages_given++;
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

/* HSetVol: what it was last called with */
static char default_dir_name[300];
static int default_dir_calls, default_dir_vref, default_dir_dir;
static unsigned gestalt_installs;
static int16_t fake_set_gestalt_value(uint32_t selector, int32_t value)
{
	(void)selector; (void)value;
	gestalt_installs++;
	return 0;
}

/* the folder: the path that the file reference was made from, then the volume -100 and the directory 77 of that reference */
static int32_t fake_path_make_ref(const uint8_t *path, void *ref, void *is_directory)
{
	(void)is_directory;
	snprintf(default_dir_name, sizeof default_dir_name, "%s", (const char *)path);
	memset(ref, 0x5A, 80);
	return strcmp(default_dir_name, "/Gone") == 0 ? -43 : 0;
}

static int16_t fake_catalog_info(const uint8_t *ref, uint32_t which, uint8_t *info, void *name, void *spec, void *parent)
{
	int16_t volume = -100;
	int32_t node = 77;

	(void)name; (void)spec; (void)parent;
	if (ref[0] != 0x5A || ref[79] != 0x5A || which != (0x4 | 0x10))
		return -50;
	memcpy(info + 2, &volume, sizeof volume);
	memcpy(info + 8, &node, sizeof node);
	return 0;
}

static int16_t fake_hsetvol(const uint8_t *name, int16_t vref, int32_t dir)
{
	default_dir_calls++;
	default_dir_vref = vref;
	default_dir_dir = dir;
	return name == NULL ? 0 : -50;
}

static const char *missing;  /* the name that find does not have */
static unsigned find_calls;

/* the stub dlsym table: QD's routines are functions of this process, each Carbon routine of cfm_toolbox_carbon_names has an
   address of its own that is never called (TB_CODE + 16 * its place in the list) */
static cfm_native_fn fake_find(void *ctx, const char *name)
{
	unsigned i;

	(void)ctx;
	find_calls++;
	if (missing != NULL && strcmp(name, missing) == 0)
		return NULL;
	for (i = 0; i < QD_COUNT; i++)
		if (strcmp(name, qd[i].name) == 0)
			return qd[i].fn;
	if (strcmp(name, "HSetVol") == 0)
		return FN(fake_hsetvol);
	if (strcmp(name, "SetGestaltValue") == 0)
		return FN(fake_set_gestalt_value);
	if (strcmp(name, "FSPathMakeRef") == 0)
		return FN(fake_path_make_ref);
	if (strcmp(name, "FSGetCatalogInfo") == 0)
		return FN(fake_catalog_info);
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++)
		if (strcmp(name, cfm_toolbox_carbon_names[i]) == 0)
			return (cfm_native_fn)(uintptr_t)(TB_CODE + 16 * i);
	return NULL;
}

/* cfm_native_init with the pages of the arena free again, as in a new process */
static const char *init_native(struct cfm_native *n, const struct cfm_host *h, cfm_native_find find, const char *app_path)
{
	pages_given = 0;
	return cfm_native_init(n, h, find, NULL, app_path);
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

static const char *fake_library_error(void *ctx)
{
	(void)ctx;
	return "no matching architecture in the universal file";
}

static struct cfm_host fake_host(void)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.open_library = fake_open;
	h.map = fake_map;
	h.flush = fake_flush;
	pages_given = 0;
	map_fails = 0;
	return h;
}

static void test_init(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	uint8_t rec[CFM_QD_CURSOR_SIZE];
	const char *why;

	gestalt_installs = 0;
	why = init_native(&n, &h, fake_find, "/Apps/Fixture");
	CHECK("every routine is found", why == NULL);
	if (why != NULL)
		return;
	CHECK("the Gestalt answers of a classic program are installed (appr, proc and mach)", gestalt_installs == 3);
	CHECK("SetGestaltValue is kept for cfm_main (the host's set_gestalt)", n.set_gestalt != NULL
		&& (uintptr_t)n.set_gestalt == (uintptr_t)fake_find(NULL, "SetGestaltValue"));
	CHECK("the environment has the transition vectors of Mach-O function pointers, empty", n.env.vectors == &n.vectors
		&& n.vectors.used == 0);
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
		why = init_native(&n, &h, fake_find, "/Apps/Fixture");
		CHECK("a routine that is not found is named", why != NULL && strstr(why, qd[i].name) != NULL
			&& strstr(why, "InterfaceLib") != NULL);
	}
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++) {
		const char *why;

		h = fake_host();
		missing = cfm_toolbox_carbon_names[i];
		why = init_native(&n, &h, fake_find, "/Apps/Fixture");
		CHECK("a Carbon routine that is not found is named at start", why != NULL && strstr(why, missing) != NULL
			&& strstr(why, "InterfaceLib") != NULL);
	}
	missing = "SetGestaltValue";
	h = fake_host();
	{
		const char *why = init_native(&n, &h, fake_find, "/Apps/Fixture");

		CHECK("a Gestalt installer that is not found is named at start", why != NULL && strstr(why, missing) != NULL
			&& strstr(why, "InterfaceLib") != NULL && pages_given == 0);
	}
	missing = NULL;
	h = fake_host();
	h.map = fake_map;
	map_fails = 1;
	CHECK("a host with no page for the Toolbox calls says so", init_native(&n, &h, fake_find, "/Apps/Fixture") != NULL);
	map_fails = 0;
	refused_image = cfm_library_group("InterfaceLib")->images[1];
	{
		const char *why = init_native(&n, &h, fake_find, "/Apps/Fixture");

		CHECK("an image that does not load is named, with its path", why != NULL && strstr(why, refused_image) != NULL);
		h.library_error = fake_library_error;
		why = init_native(&n, &h, fake_find, "/Apps/Fixture");
		CHECK("and with the host's reason when the host has one", why != NULL && strstr(why, refused_image) != NULL
			&& strstr(why, ": no matching architecture in the universal file") != NULL);
		h.library_error = NULL;
	}
	refused_image = NULL;
	h.flush = NULL;
	CHECK("a host that cannot flush has no descriptor pool, and says so, without mapping a page",
		init_native(&n, &h, fake_find, "/Apps/Fixture") != NULL && pages_given == 0);
}

/* every member of struct cfm_toolbox_source is filled from what the stub table gave, and in the page the host mapped */
/* the host address of a guest address in the page that cfm_native_init kept (a guest address here is not a pointer) */
static const uint8_t *in_block(const struct cfm_native *n, uint32_t address)
{
	return address >= n->block_at && address < n->block_at + CFM_PAGE_SIZE ? n->block + (address - n->block_at) : NULL;
}

static void test_toolbox_source(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	uint32_t address, zone, name, scratch;
	unsigned i, found = 0;
	const uint8_t *p;

	CHECK("init", init_native(&n, &h, fake_find, "/Apps/Fixture") == NULL);
	CHECK("the environment carries the source", n.env.tb == &n.tb && n.tb.ctx == &n && n.tb.carbon != NULL
		&& n.tb.scratch != NULL && n.tb.application_zone != NULL && n.tb.application_name != NULL);
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++) {
		unsigned q;
		uint32_t want = TB_CODE + 16 * i;

		for (q = 0; q < QD_COUNT; q++)  /* a name that QuickDraw's list has too is the same routine: the stub table's one for QD */
			if (strcmp(cfm_toolbox_carbon_names[i], qd[q].name) == 0)
				want = (uint32_t)(uintptr_t)qd[q].fn;
		if (strcmp(cfm_toolbox_carbon_names[i], "HSetVol") == 0)  /* the recording one of test_default_directory */
			want = (uint32_t)(uintptr_t)FN(fake_hsetvol);
		if (strcmp(cfm_toolbox_carbon_names[i], "FSPathMakeRef") == 0)
			want = (uint32_t)(uintptr_t)FN(fake_path_make_ref);
		if (strcmp(cfm_toolbox_carbon_names[i], "FSGetCatalogInfo") == 0)
			want = (uint32_t)(uintptr_t)FN(fake_catalog_info);
		found += n.tb.carbon(n.tb.ctx, cfm_toolbox_carbon_names[i], &address) && address == want;
	}
	CHECK("every Carbon routine of the list is the stub table's", found == CFM_TOOLBOX_CARBON_COUNT);
	CHECK("a name that is not in the list is not Carbon's", !n.tb.carbon(n.tb.ctx, "GetPort", &address)
		&& !n.tb.carbon(n.tb.ctx, "", &address));
	{
		const uint8_t *f = in_block(&n, n.tb.finder_name(n.tb.ctx));

		CHECK("FinderName is the Pascal string Finder", f != NULL && f[0] == 6 && memcmp(f + 1, "Finder", 6) == 0);
	}
	zone = n.tb.application_zone(n.tb.ctx);
	name = n.tb.application_name(n.tb.ctx);
	scratch = n.tb.scratch(n.tb.ctx, 62);
	CHECK("the zone, the name and the scratch are in the page the host mapped, apart",
		zone >= GUEST_BASE && scratch >= GUEST_BASE && name >= GUEST_BASE && scratch + 62 <= GUEST_BASE + CFM_PAGE_SIZE
		&& zone + 52 <= name && name + 32 <= scratch);
	CHECK("the same address every call", n.tb.application_zone(n.tb.ctx) == zone && n.tb.scratch(n.tb.ctx, 8) == scratch);
	CHECK("a scratch of a page is more than there is", n.tb.scratch(n.tb.ctx, CFM_PAGE_SIZE) == 0
		&& n.tb.scratch(n.tb.ctx, CFM_PAGE_SIZE - (scratch - GUEST_BASE)) == scratch
		&& n.tb.scratch(n.tb.ctx, CFM_PAGE_SIZE - (scratch - GUEST_BASE) + 1) == 0);
	p = in_block(&n, name);
	CHECK("CurApName is the base name as a Pascal string", p != NULL && p[0] == 7 && memcmp(p + 1, "Fixture", 7) == 0);
	p = in_block(&n, zone);
	CHECK("the zone is zero", p != NULL && p[0] == 0 && memcmp(p, p + 1, 63) == 0);
	{
		uint32_t sys = n.tb.system_zone(n.tb.ctx), area = n.tb.trap_area(n.tb.ctx);

		CHECK("the system zone record is in the same page, apart from the application zone, the name and the scratch", sys >= GUEST_BASE
			&& sys + 64 <= GUEST_BASE + CFM_PAGE_SIZE && sys != zone && (sys >= zone + 64 || sys + 64 <= zone) && sys + 64 <= scratch
			&& (sys >= name + 32 || sys + 64 <= name));
		CHECK("the trap stub area is a page of its own that the host mapped", area >= GUEST_BASE && area % CFM_PAGE_SIZE == 0
			&& area != n.block_at && n.tb.vbl_timer != NULL);
		CHECK("the environment carries the process's classic Toolbox state, with the zones the page has", n.env.classic == classic_tb_process()
			&& classic_tb_system_zone(n.env.classic) == sys && classic_tb_get_zone(n.env.classic) == zone);
		CHECK("there is no timer without the event loop's functions (the fake process has none)", n.tb.vbl_timer(n.tb.ctx, 1) == 0
			&& n.tb.vbl_timer(n.tb.ctx, 0) == 0);
	}
	cfm_upp_destroy(&n.upp);
}

static void test_application_name(void)
{
	static struct cfm_native n;
	struct cfm_host h;
	const char *long_name = "/x/0123456789012345678901234567890123456789";
	const uint8_t *p;

	h = fake_host();
	CHECK("init with no path", init_native(&n, &h, fake_find, NULL) == NULL);
	CHECK("a host that was not told the application has no CurApName", n.tb.application_name(n.tb.ctx) == 0
		&& n.tb.application_zone(n.tb.ctx) != 0);
	cfm_upp_destroy(&n.upp);
	h = fake_host();
	CHECK("init with a name that is not a path", init_native(&n, &h, fake_find, "Plain") == NULL);
	p = in_block(&n, n.tb.application_name(n.tb.ctx));
	CHECK("a path with no slash is its own name", p != NULL && p[0] == 5 && memcmp(p + 1, "Plain", 5) == 0);
	cfm_upp_destroy(&n.upp);
	h = fake_host();
	CHECK("init with a name of exactly 32 bytes", init_native(&n, &h, fake_find, "/x/01234567890123456789012345678912") == NULL);
	p = in_block(&n, n.tb.application_name(n.tb.ctx));
	CHECK("a name of 32 bytes is cut at 31", p != NULL && p[0] == 31 && p[31] == '1');
	cfm_upp_destroy(&n.upp);
	h = fake_host();
	CHECK("init with a long name", init_native(&n, &h, fake_find, long_name) == NULL);
	p = in_block(&n, n.tb.application_name(n.tb.ctx));
	CHECK("a name is cut at the 31 bytes of a Str31, and no byte after them is touched", p != NULL && p[0] == 31
		&& memcmp(p + 1, long_name + 3, 31) == 0);
	p = in_block(&n, n.tb.scratch(n.tb.ctx, 1));
	CHECK("and nothing after the 32 bytes of the name is written", p != NULL && p[0] == 0);
	cfm_upp_destroy(&n.upp);
}

static uint8_t sharedName[32];

static void fake_set_cur_ap_name(const uint8_t *name)
{
	memcpy(sharedName, name, 1 + name[0]);
}

static uint8_t *fake_get_cur_ap_name(void) { return sharedName; }

static uint8_t sharedFinderName[16];

static uint8_t *fake_get_finder_name(void) { return sharedFinderName; }

static cfm_native_fn find_with_shared_name(void *ctx, const char *name)
{
	if (strcmp(name, "LMGetFinderName") == 0)
		return FN(fake_get_finder_name);
	if (strcmp(name, "LMSetCurApName") == 0)
		return FN(fake_set_cur_ap_name);
	if (strcmp(name, "LMGetCurApName") == 0)
		return FN(fake_get_cur_ap_name);
	return fake_find(ctx, name);
}

static void test_shared_application_name(void)
{
	static struct cfm_native n;
	struct cfm_host h = fake_host();
	CHECK("init with CarbonCore name accessors", init_native(&n, &h, find_with_shared_name, "/tmp/\141") == NULL);
	CHECK("the CarbonCore setter receives the basename", sharedName[0] == 1 && sharedName[1] == 0x61);
	CHECK("the classic bridge returns the CarbonCore address",
		n.tb.application_name(n.tb.ctx) == (uint32_t)(uintptr_t)sharedName);
	CHECK("and the CarbonCore Finder name",
		n.tb.finder_name(n.tb.ctx) == (uint32_t)(uintptr_t)sharedFinderName);
	cfm_upp_destroy(&n.upp);
}

static void test_guest(void)
{
	struct cfm_host h = fake_host();
	static struct cfm_native n;
	uint8_t buffer[16];

	CHECK("init", init_native(&n, &h, fake_find, "/Apps/Fixture") == NULL);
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

static void test_default_directory(void)
{
	struct cfm_native n;
	struct cfm_host h = fake_host();

	CHECK("init", init_native(&n, &h, fake_find, "/Apps/Fixture") == NULL);
	default_dir_calls = 0;
	CHECK("the folder of the application becomes the default directory: HSetVol of its volume and directory ID, with no name",
		cfm_native_set_default_directory(&n, "/Apps/Fixture") == NULL && default_dir_calls == 1 && strcmp(default_dir_name, "/Apps") == 0
		&& default_dir_vref == -100 && default_dir_dir == 77);
	CHECK("an application in the root has the root", cfm_native_set_default_directory(&n, "/Fixture") == NULL && strcmp(default_dir_name, "/") == 0);
	CHECK("a deeper path", cfm_native_set_default_directory(&n, "/Volumes/Disk/My Folder/App") == NULL
		&& strcmp(default_dir_name, "/Volumes/Disk/My Folder") == 0);
	CHECK("a folder whose name is not ASCII: the path goes to FSPathMakeRef as it is, in UTF-8",
		cfm_native_set_default_directory(&n, "/Apps/Game \xC6\x92/App") == NULL && strcmp(default_dir_name, "/Apps/Game \xC6\x92") == 0
		&& default_dir_vref == -100 && default_dir_dir == 77);
	default_dir_calls = 0;
	CHECK("a folder that is not there is refused, and HSetVol is not called", cfm_native_set_default_directory(&n, "/Gone/App") != NULL
		&& default_dir_calls == 0);
	default_dir_calls = 0;
	CHECK("no path is refused, and HSetVol is not called", cfm_native_set_default_directory(&n, NULL) != NULL && default_dir_calls == 0);
	CHECK("a relative path that names nothing is refused", cfm_native_set_default_directory(&n, "no/such/file/anywhere") != NULL && default_dir_calls == 0);
}

int main(void)
{
	test_init();
	test_missing();
	test_toolbox_source();
	test_application_name();
	test_shared_application_name();
	test_guest();
	test_call();
	test_find();
	test_default_directory();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
