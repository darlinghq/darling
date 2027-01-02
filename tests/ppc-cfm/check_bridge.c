/* SPDX-License-Identifier: GPL-3.0-only */
/* The bridge routines of LaunchCFMApp (cfm_bridge.c) for the classic initialization calls, run with a fake of the
   environment they reach: a guest memory of 256 bytes at a fixed address, a QuickDraw source and a cursor hook. */
#include "cfm_bridge.h"
#include "cfm_test.h"

enum { GUEST_BASE = 0x10000u, GUEST_SIZE = 256 };

struct fake {
	uint8_t mem[GUEST_SIZE];
	unsigned guest_calls, cursor_calls, source_calls;
	uint32_t asked_address, asked_length;
	uint32_t port;  /* Darling's current port, as the fake keeps it */
	unsigned change_calls;
	enum cfm_port_change change_how;
	uint32_t change_a, change_b;
	int cursor_changes_port;
};

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;

	f->guest_calls++;
	f->asked_address = address;
	f->asked_length = length;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return f->mem + (address - GUEST_BASE);
}

enum { CURSOR_PORT = 0x00C0FFEEu };

static void fake_init_cursor(void *ctx)
{
	struct fake *f = ctx;

	f->cursor_calls++;
	if (f->cursor_changes_port)
		f->port = CURSOR_PORT;
}

static void fake_change_port(void *ctx, enum cfm_port_change how, uint32_t a, uint32_t b)
{
	struct fake *f = ctx;

	f->change_calls++;
	f->change_how = how;
	f->change_a = a;
	f->change_b = b;
	f->port = a;
}

static uint32_t fake_port(void *ctx)
{
	struct fake *f = ctx;

	f->source_calls++;
	return f->port;
}

static void fake_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	((struct fake *)ctx)->source_calls++;
	memset(out, 0x40 + (int)which, CFM_QD_PATTERN_SIZE);
}

static void fake_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	((struct fake *)ctx)->source_calls++;
	memset(out, 0x70, CFM_QD_CURSOR_SIZE);
}

static void fake_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	((struct fake *)ctx)->source_calls++;
	memset(out, 0x80, CFM_QD_BITMAP_SIZE);
}

struct rig {
	struct fake f;
	struct cfm_qd_source qd;
	struct cfm_bridge_env env;
	uint32_t the_port_at;
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	g->f.port = 0x00BEEF00u;
	g->qd.ctx = &g->f;
	g->qd.the_port = fake_port;
	g->qd.pattern = fake_pattern;
	g->qd.arrow = fake_arrow;
	g->qd.screen_bits = fake_bits;
	g->env.ctx = &g->f;
	g->env.guest = fake_guest;
	g->env.qd = &g->qd;
	g->env.init_cursor = fake_init_cursor;
	g->env.change_port = fake_change_port;
	g->env.the_port_at = &g->the_port_at;
}

/* Calls the routine for name with r3 = arg0 and returns its message; *result starts as arg0 as a host sets it */
static const char *call(struct rig *g, const char *name, uint32_t arg0, uint32_t *result)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	uint32_t args[CFM_BRIDGE_ARGS] = { arg0 };

	*result = arg0;
	if (r == NULL)
		return "no such routine";
	return r->fn(&g->env, args, result);
}

/* Like call, through cfm_bridge_call: the routine and then the refresh of thePort */
static const char *call_through(struct rig *g, const char *library, const char *name, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find(library, name);

	*result = args[0];
	return r == NULL ? "no such routine" : cfm_bridge_call(&g->env, r, args, result);
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void test_table(void)
{
	static const char *const names[] = { "InitGraf", "InitFonts", "InitWindows", "InitMenus", "InitDialogs",
		"InitCursor", "MaxApplZone", "LMGetTicks", "DeviceLoop", "LMGetMBarHeight", "LMGetMainDevice",
		"SetA5", "SetCurrentA5", "FlushFonts", "SystemEvent", "LMSetMBarHeight", "LMGetSysEvtMask", "LMSetSysEvtMask", "GetOSEvent", "OSEventAvail", "HandleZone", "PBStatusSync", "LMGetKeyThresh", "LMGetKeyRepThresh", "LMGetApplZone", "SlotVInstall", "SlotVRemove", "PtrZone", "CustomGetFile", "CustomPutFile", "Rename", "SetFLock", "RstFLock" };
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		CHECK(names[i], cfm_bridge_find("InterfaceLib", names[i]) != NULL
			&& cfm_bridge_find("InterfaceLib", names[i])->fn != NULL);
}

/* SetControlFontStyle is an Appearance Manager call that CarbonLib exports too: a Carbon program imports it from CarbonLib. */
static void test_carbonlib_set_control_font_style(void)
{
	CHECK("CarbonLib has SetControlFontStyle", cfm_bridge_find("CarbonLib", "SetControlFontStyle") != NULL
		&& cfm_bridge_find("CarbonLib", "SetControlFontStyle")->fn != NULL);
	CHECK("AppearanceLib still has it", cfm_bridge_find("AppearanceLib", "SetControlFontStyle") != NULL);
}

/* The keyboard repeat globals: 30 ticks of delay and 5 between repeats (observed on Mac OS X 10.14.4) */
static void test_key_thresholds(void)
{
	struct rig g;
	uint32_t result = 0;

	rig_init(&g);
	CHECK("LMGetKeyThresh succeeds", call(&g, "LMGetKeyThresh", 0, &result) == NULL);
	CHECK("and answers 30", result == 30);
	CHECK("LMGetKeyRepThresh succeeds", call(&g, "LMGetKeyRepThresh", 0, &result) == NULL);
	CHECK("and answers 5", result == 5);
	CHECK("CarbonLib has them too", cfm_bridge_find("CarbonLib", "LMGetKeyThresh") != NULL && cfm_bridge_find("CarbonLib", "LMGetKeyRepThresh") != NULL);
}

static uint32_t flushed_at, flushed_size;
static int flushes;

static void note_flush(void *ctx, uint32_t address, uint32_t size)
{
	(void)ctx;
	flushed_at = address;
	flushed_size = size;
	flushes++;
}

/* MakeDataExecutable(baseAddress, length): both libraries have it, and it tells the host about the new code */
static void test_make_data_executable(void)
{
	static const char *const libraries[] = { "InterfaceLib", "CarbonLib" };
	const uint32_t args[CFM_BRIDGE_ARGS] = { 0x00123450u, 64 }, none[CFM_BRIDGE_ARGS] = { 0x00123450u, 0 };
	struct cfm_host host;
	struct rig g;
	uint32_t result;
	size_t i;

	memset(&host, 0, sizeof host);
	host.flush = note_flush;
	for (i = 0; i < sizeof libraries / sizeof libraries[0]; i++) {
		rig_init(&g);
		g.env.host = &host;
		flushes = 0;
		CHECK("MakeDataExecutable succeeds", call_through(&g, libraries[i], "MakeDataExecutable", args, &result) == NULL);
		CHECK("it flushes the bytes it was given", flushes == 1 && flushed_at == 0x00123450u && flushed_size == 64);
		CHECK("a length of 0 is no error", call_through(&g, libraries[i], "MakeDataExecutable", none, &result) == NULL && flushes == 1);
	}
}

static void test_init_graf(void)
{
	struct rig g;
	uint32_t result;
	uint32_t the_port = GUEST_BASE + 200;  /* thePort at +200: randSeed at +74 */
	const uint8_t *p;

	rig_init(&g);
	memset(g.f.mem, 0xEE, sizeof g.f.mem);
	CHECK("InitGraf succeeds", call(&g, "InitGraf", the_port, &result) == NULL);
	CHECK("it asked for the 130 bytes that end after thePort", g.f.guest_calls == 1
		&& g.f.asked_address == the_port - 126 && g.f.asked_length == 130);
	p = g.f.mem + 200;
	CHECK("thePort holds the port the source gave", be32(p) == 0x00BEEF00u);
	CHECK("white is 8 below it", p[-8] == 0x40 && p[-1] == 0x40);
	CHECK("black is 16 below", p[-16] == 0x41 && p[-9] == 0x41);
	CHECK("randSeed is 126 below and is 1", be32(p - 126) == 1);
	CHECK("the screen bit map is 122 below", p[-122] == 0x80 && p[-109] == 0x80);
	CHECK("the arrow is 108 below", p[-108] == 0x70 && p[-41] == 0x70);
	CHECK("bytes before randSeed are left alone: the private variables", g.f.mem[74 - 1] == 0xEE && g.f.mem[0] == 0xEE);
	CHECK("and the bytes after thePort", g.f.mem[204] == 0xEE && g.f.mem[255] == 0xEE);
	CHECK("a procedure leaves r3 alone", result == the_port);
	CHECK("it did not touch the cursor", g.f.cursor_calls == 0);
}

static void test_init_graf_failures(void)
{
	struct rig g;
	uint32_t result;
	const char *m;

	rig_init(&g);
	m = call(&g, "InitGraf", 0, &result);
	CHECK("a NIL pointer is refused with a message that names InitGraf", m != NULL && strstr(m, "InitGraf") != NULL);
	CHECK("without asking for memory below address 0", g.f.guest_calls == 0 && g.f.source_calls == 0);
	rig_init(&g);
	m = call(&g, "InitGraf", 125, &result);
	CHECK("a pointer under 126 would wrap below 0: refused", m != NULL && g.f.guest_calls == 0);
	rig_init(&g);
	CHECK("a pointer whose block is not guest memory is refused", call(&g, "InitGraf", GUEST_BASE + 10, &result) != NULL
		&& g.f.source_calls == 0);
	rig_init(&g);
	CHECK("so is one whose last byte is past the end", call(&g, "InitGraf", GUEST_BASE + 253, &result) != NULL);
	rig_init(&g);
	CHECK("a pointer whose block would wrap past 4 GiB is refused", call(&g, "InitGraf", 0xFFFFFFFEu, &result) != NULL);
	rig_init(&g);
	CHECK("the first pointer that fits is accepted", call(&g, "InitGraf", GUEST_BASE + 126, &result) == NULL);
	rig_init(&g);
	CHECK("so is the last one", call(&g, "InitGraf", GUEST_BASE + 252, &result) == NULL);
}

static void test_others(void)
{
	static const char *const nothing[] = { "InitFonts", "InitWindows", "InitMenus", "InitDialogs", "MaxApplZone" };
	struct rig g;
	uint32_t result;
	unsigned i;

	for (i = 0; i < sizeof nothing / sizeof nothing[0]; i++) {
		rig_init(&g);
		memset(g.f.mem, 0xEE, sizeof g.f.mem);
		CHECK(nothing[i], call(&g, nothing[i], 0x12345678u, &result) == NULL && g.f.guest_calls == 0 && g.f.cursor_calls == 0
			&& g.f.source_calls == 0 && g.f.mem[0] == 0xEE && result == 0x12345678u);
	}
	rig_init(&g);
	CHECK("InitCursor is Darling's", call(&g, "InitCursor", 0, &result) == NULL && g.f.cursor_calls == 1
		&& g.f.guest_calls == 0 && g.f.source_calls == 0);
	CHECK("SysBeep is not bridged: CarbonSound provides it", cfm_bridge_find("InterfaceLib", "SysBeep") == NULL);
}

static void test_port_table(void)
{
	static const struct { const char *library, *name; } rows[] = { { "InterfaceLib", "SetPort" },
		{ "InterfaceLib", "SetGWorld" }, { "CarbonLib", "SetPort" }, { "CarbonLib", "SetGWorld" },
		{ "CarbonLib", "SetPortWindowPort" }, { "CarbonLib", "SetPortDialogPort" } };
	unsigned i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++)
		CHECK(rows[i].name, cfm_bridge_find(rows[i].library, rows[i].name) != NULL);
	CHECK("SetPortWindowPort is a Carbon call: not in InterfaceLib", cfm_bridge_find("InterfaceLib", "SetPortWindowPort")
		== NULL && cfm_bridge_find("InterfaceLib", "SetPortDialogPort") == NULL);
}

/* Each routine passes its arguments to Darling's call for it and nothing else */
static void test_port_wrappers(void)
{
	static const struct { const char *library, *name; enum cfm_port_change how; uint32_t b; } rows[] = {
		{ "InterfaceLib", "SetPort", CFM_PORT_SET_PORT, 0 }, { "CarbonLib", "SetPort", CFM_PORT_SET_PORT, 0 },
		{ "InterfaceLib", "SetGWorld", CFM_PORT_SET_GWORLD, 0x5555 }, { "CarbonLib", "SetGWorld", CFM_PORT_SET_GWORLD, 0x5555 },
		{ "CarbonLib", "SetPortWindowPort", CFM_PORT_SET_WINDOW_PORT, 0 },
		{ "CarbonLib", "SetPortDialogPort", CFM_PORT_SET_DIALOG_PORT, 0 } };
	unsigned i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		struct rig g;
		uint32_t args[CFM_BRIDGE_ARGS] = { 0x1111, 0x5555, 0x9999 }, result;
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		rig_init(&g);
		result = args[0];
		CHECK(rows[i].name, r != NULL && r->fn(&g.env, args, &result) == NULL && g.f.change_calls == 1
			&& g.f.change_how == rows[i].how && g.f.change_a == 0x1111 && g.f.change_b == rows[i].b
			&& result == 0x1111 && g.f.source_calls == 0 && g.f.guest_calls == 0);
	}
}

/* InitGraf records where thePort is, and every call through cfm_bridge_call then writes Darling's current port there */
static void test_the_port_refresh(void)
{
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { 0 }, result;
	uint32_t the_port = GUEST_BASE + 200;
	const uint8_t *p;

	rig_init(&g);
	args[0] = the_port;
	CHECK("InitGraf records the address it was given", call_through(&g, "InterfaceLib", "InitGraf", args, &result) == NULL
		&& g.the_port_at == the_port);
	p = g.f.mem + 200;
	CHECK("thePort holds the current port", be32(p) == 0x00BEEF00u);

	memset(g.f.mem + 204, 0xEE, sizeof g.f.mem - 204);
	g.f.cursor_changes_port = 1;
	args[0] = 0;
	CHECK("a call that does not name the port...", call_through(&g, "InterfaceLib", "InitCursor", args, &result) == NULL
		&& g.f.cursor_calls == 1 && g.f.change_calls == 0);
	CHECK("...still leaves thePort at the port it changed to", be32(p) == CURSOR_PORT);

	args[0] = 0x1234;
	CHECK("SetPort", call_through(&g, "InterfaceLib", "SetPort", args, &result) == NULL && be32(p) == 0x1234);
	args[0] = 0x2345; args[1] = 0x7777;
	CHECK("SetGWorld", call_through(&g, "CarbonLib", "SetGWorld", args, &result) == NULL && be32(p) == 0x2345
		&& g.f.change_b == 0x7777);
	args[0] = 0x3456;
	CHECK("SetPortWindowPort", call_through(&g, "CarbonLib", "SetPortWindowPort", args, &result) == NULL
		&& be32(p) == 0x3456);
	args[0] = 0x4567;
	CHECK("SetPortDialogPort", call_through(&g, "CarbonLib", "SetPortDialogPort", args, &result) == NULL
		&& be32(p) == 0x4567);
	CHECK("a routine that returns nothing leaves r3 alone", result == 0x4567);

	g.f.port = 0;
	args[0] = 0;
	CHECK("the refresh wrote the 4 bytes of thePort and no more", g.f.mem[204] == 0xEE && g.f.mem[255] == 0xEE);
	CHECK("a NIL current port is stored too", call_through(&g, "InterfaceLib", "InitFonts", args, &result) == NULL
		&& be32(p) == 0);
}

/* A second InitGraf moves thePort: the old one is not written again */
static void test_second_init_graf(void)
{
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { GUEST_BASE + 252 }, result;

	rig_init(&g);
	call_through(&g, "InterfaceLib", "InitGraf", args, &result);
	args[0] = GUEST_BASE + 130;
	call_through(&g, "InterfaceLib", "InitGraf", args, &result);
	args[0] = 0x7777;
	call_through(&g, "InterfaceLib", "SetPort", args, &result);
	CHECK("thePort is where the last InitGraf said", g.the_port_at == GUEST_BASE + 130
		&& be32(g.f.mem + 130) == 0x7777 && be32(g.f.mem + 252) == 0x00BEEF00u);
}

static void test_the_port_refresh_limits(void)
{
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { 0x1234 }, result;
	const uint8_t *p;

	rig_init(&g);
	memset(g.f.mem, 0xEE, sizeof g.f.mem);
	CHECK("before InitGraf nothing knows where thePort is: no write, no ask", call_through(&g, "InterfaceLib", "SetPort",
		args, &result) == NULL && g.f.guest_calls == 0 && g.f.source_calls == 0 && g.f.mem[0] == 0xEE);

	rig_init(&g);
	args[0] = GUEST_BASE + 200;
	call_through(&g, "InterfaceLib", "InitGraf", args, &result);
	g.the_port_at = GUEST_BASE + 5000;  /* gone from guest memory */
	CHECK("a thePort that is no longer guest memory is an error", call_through(&g, "InterfaceLib", "InitFonts", args,
		&result) != NULL);

	rig_init(&g);
	args[0] = GUEST_BASE + 200;
	call_through(&g, "InterfaceLib", "InitGraf", args, &result);
	g.f.port = 0x4242;
	p = g.f.mem + 200;
	args[0] = 0;
	CHECK("a routine that fails does not refresh", call_through(&g, "InterfaceLib", "InitGraf", args, &result) != NULL
		&& be32(p) == 0x00BEEF00u);

	rig_init(&g);
	g.env.the_port_at = NULL;
	args[0] = GUEST_BASE + 200;
	CHECK("a host with no place for the address is refused by InitGraf", call(&g, "InitGraf", args[0], &result) != NULL
		&& g.f.source_calls == 0);
	CHECK("and calls through the others without a refresh", call_through(&g, "InterfaceLib", "SetPort", args, &result)
		== NULL);
}

/* a second name of a library, or of a manager that InterfaceLib has too, gets the same routines */
static void test_library_names(void)
{
	static const struct { const char *library, *name, *of; } same[] = {
		{ "ICAp;InternetConfigLib", "ICChooseConfig", "InternetConfigLib" }, { "InternetConfig", "ICChooseConfig", "InternetConfigLib" },
		{ "PowerMgrLib", "GetCPUSpeed", "InterfaceLib" }, { "Translation", "ExtendFileTypeList", "InterfaceLib" },
	};

	for (size_t i = 0; i < sizeof same / sizeof same[0]; i++)
		CHECK(same[i].library, cfm_bridge_find(same[i].of, same[i].name) != NULL
			&& cfm_bridge_find(same[i].library, same[i].name) == cfm_bridge_find(same[i].of, same[i].name));
	CHECK("a library of other managers does not get them", cfm_bridge_find("AppleScriptLib", "InitGraf") == NULL
		&& cfm_bridge_find("MPLibrary", "InitGraf") == NULL);
}

int main(void)
{
	test_port_table();
	test_port_wrappers();
	test_the_port_refresh();
	test_second_init_graf();
	test_the_port_refresh_limits();
	test_table();
	test_library_names();
	test_carbonlib_set_control_font_style();
	test_key_thresholds();
	test_make_data_executable();
	test_init_graf();
	test_init_graf_failures();
	test_others();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
