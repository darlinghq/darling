/* SPDX-License-Identifier: GPL-3.0-only */
#define _POSIX_C_SOURCE 200809L  /* clock_gettime, under -std=c11 */
/* The classic Toolbox bridge routines of cfm_toolbox.c, run with a fake of Darling's Carbon: a recorder of the
   Carbon calls (which routine, which r3 to r10) and a guest memory of 512 bytes at a fixed address. */
#include "cfm_bridge.h"
#include "cfm_test.h"

#include <time.h>

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 0x20000, MAX_CALLS = 32, SCRATCH_AT = GUEST_BASE + 256 };

/* The Carbon routines the fake knows; a name not in the list does not exist. The code address is CODE_BASE + 16 * index. */
static const char *const known[] = { "EnableMenuItem", "DisableMenuItem", "CheckMenuItem", "CountMenuItems",
	"GetWindowFromPort", "GetWindowPort", "InvalWindowRect", "ValidWindowRect", "PBGetFCBInfoSync", "TextWidth",
	"GetCurrentScrap", "GetScrapFlavorSize", "GetScrapFlavorData", "PutScrapFlavor", "ClearCurrentScrap", "SetHandleSize",
	"MemError", "TickCount", "CopyWindowTitleAsCFString", "CFStringGetPascalString", "CFRelease", "DrawDialog",
	"SetControlFontStyle", "InitOpenTransportInContext", "CloseOpenTransportInContext", "OTOpenEndpointInContext", "OTCloseProvider",
	"OTAllocMemInContext", "SndSoundManagerVersion", "SPBVersion", "TextOrder", "CloseDialog",
	"GetMCInfo", "SetMCInfo", "DisposeMCInfo", "FreeMem", "MaxBlock", "MaxMem", "PurgeSpace", "CompactMem", "NewGWorld" };
enum { CODE_BASE = 0x7000u, I_ENABLE = 0, I_DISABLE, I_CHECK, I_COUNT, I_WINDOW_OF_PORT, I_WINDOW_PORT, I_INVAL, I_VALID, I_PB_FCB, I_TEXTWIDTH,
	I_CUR_SCRAP, I_SCRAP_SIZE, I_SCRAP_DATA, I_PUT_FLAVOR, I_CLEAR_SCRAP, I_SET_HSIZE, I_MEM_ERROR, I_TICKCOUNT, I_COPY_TITLE, I_PASCAL_STRING, I_CF_RELEASE, I_DRAW_DIALOG, I_SET_CTL_STYLE, I_OT_INIT, I_OT_CLOSE, I_OT_OPEN, I_OT_CLOSE_PROV, I_OT_ALLOC, I_SND_VERSION, I_SPB_VERSION, I_TEXT_ORDER, I_CLOSE_DIALOG,
	I_GET_MCINFO, I_SET_MCINFO, I_DISPOSE_MCINFO,
	I_FREE_MEM, I_MAX_BLOCK, I_MAX_MEM, I_PURGE_SPACE, I_COMPACT_MEM, I_NEW_GWORLD };
enum { SCRAP_REF = 0x5C5C0001, SCRAP_TYPE = 0x54455854 /* 'TEXT' */ };
#define NO_TYPE_ERR 0xFFFFFF9Au
enum { FCB_SIZE = 62, FCB_AT_IOREFNUM = 24, FCB_AT_IOFCBVREFNUM = 52 };

struct fake {
	uint8_t mem[GUEST_SIZE];
	struct { uint32_t code; uint32_t args[CFM_INVOKE_ARGS]; } calls[MAX_CALLS];
	unsigned call_count;
	uint32_t returns;        /* what every Carbon routine returns in r3 */
	unsigned hidden;         /* the index of a routine that Carbon does not have, or 99 */
	unsigned scratch_asked;
	uint32_t scratch_length;
	unsigned scratch_fails;
	uint32_t port, window;   /* GetPort's answer and what GetWindowFromPort makes of it */
	uint32_t windowref;      /* the one WindowRef that GetWindowPort answers for (a port that is a window itself) */
	int16_t pb_err;          /* what PBGetFCBInfoSync answers, and the volume it reports when that is 0 */
	int16_t pb_vref;
	uint8_t pb_seen[FCB_SIZE];
	uint32_t zone, app_name;
	uint32_t cur_scrap_err, flavor_err;  /* what GetCurrentScrap and GetScrapFlavorData answer (OSStatus, all 32 bits) */
	int16_t mem_err;                     /* what MemError answers */
	uint32_t scrap_length;               /* the flavor 'TEXT' of the scrap: this many bytes of scrap_data */
	uint8_t scrap_data[16];
	uint32_t title_err;                  /* what CopyWindowTitleAsCFString answers; its string is TITLE_STRING unless it is 0 */
	uint32_t title_string;
	uint32_t pascal_ok;                  /* what CFStringGetPascalString answers */
};

static uint32_t get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;

	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return f->mem + (address - GUEST_BASE);
}

static unsigned char requested[sizeof known / sizeof known[0]];  /* the names the routines asked for, by index of known */

static int fake_carbon(void *ctx, const char *name, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned i;

	for (i = 0; i < sizeof known / sizeof known[0]; i++)
		if (strcmp(known[i], name) == 0)
			requested[i] = 1;
	for (i = 0; i < sizeof known / sizeof known[0]; i++)
		if (strcmp(known[i], name) == 0 && i != f->hidden) {
			*address = CODE_BASE + 16 * i;
			return 1;
		}
	return 0;
}

static uint32_t fake_scratch(void *ctx, uint32_t length)
{
	struct fake *f = ctx;

	f->scratch_asked++;
	f->scratch_length = length;
	return f->scratch_fails ? 0 : SCRATCH_AT;
}

static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	struct fake *f = ctx;

	if (f->call_count < MAX_CALLS) {
		f->calls[f->call_count].code = code;
		memcpy(f->calls[f->call_count].args, args, sizeof f->calls[0].args);
	}
	f->call_count++;
	if (code == CODE_BASE + 16 * I_WINDOW_OF_PORT)
		return f->window;
	if (code == CODE_BASE + 16 * I_WINDOW_PORT)
		return f->windowref != 0 && args[0] == f->windowref ? 0xD0 : 0;
	if (code == CODE_BASE + 16 * I_PB_FCB) {
		uint8_t *pb = fake_guest(ctx, args[0], FCB_SIZE);

		memcpy(f->pb_seen, pb, FCB_SIZE);
		if (f->pb_err == 0)
			put16(pb + FCB_AT_IOFCBVREFNUM, (uint16_t)f->pb_vref);
		return 0xABCD0000u | (uint16_t)f->pb_err;  /* an OSErr is a short: the upper half of r3 is not part of it */
	}
	if (code == CODE_BASE + 16 * I_TEXTWIDTH) {  /* the width of the bytes is their sum */
		uint8_t *text = fake_guest(ctx, args[0] + args[1], args[2]);
		uint32_t i, sum = 0;

		for (i = 0; text != NULL && i < args[2]; i++)
			sum += text[i];
		return 0x12340000u | sum;
	}
	if (code == CODE_BASE + 16 * I_CUR_SCRAP) {
		if (f->cur_scrap_err == 0)
			put32(fake_guest(ctx, args[0], 4), SCRAP_REF);
		return f->cur_scrap_err;
	}
	if (code == CODE_BASE + 16 * I_SCRAP_SIZE) {
		if (args[0] != SCRAP_REF || args[1] != SCRAP_TYPE)
			return NO_TYPE_ERR;
		put32(fake_guest(ctx, args[2], 4), f->scrap_length);
		return 0;
	}
	if (code == CODE_BASE + 16 * I_SCRAP_DATA) {
		uint32_t room = get32(fake_guest(ctx, args[2], 4));

		if (f->flavor_err == 0 && args[3] != 0 && room >= f->scrap_length)  /* *byteCount is the room, as for Carbon */
			memcpy(fake_guest(ctx, args[3], f->scrap_length), f->scrap_data, f->scrap_length);
		else if (f->flavor_err == 0)
			return 0xFFFFF01Du;
		return f->flavor_err;
	}
	if (code == CODE_BASE + 16 * I_SND_VERSION || code == CODE_BASE + 16 * I_SPB_VERSION) {
		/* a Mach-O routine returns a structure in memory at the address in r3, and returns that address */
		static const uint8_t sound[4] = { 0x03, 0x30, 0x80, 0x00 }, input[4] = { 0x01, 0x10, 0x80, 0x02 };

		memcpy(fake_guest(ctx, args[0], 4), code == CODE_BASE + 16 * I_SND_VERSION ? sound : input, 4);
		return args[0];
	}
	if (code == CODE_BASE + 16 * I_MEM_ERROR)
		return 0xABCD0000u | (uint16_t)f->mem_err;
	if (code == CODE_BASE + 16 * I_COPY_TITLE) {
		put32(fake_guest(ctx, args[1], 4), f->title_string);
		return f->title_err;
	}
	if (code == CODE_BASE + 16 * I_PASCAL_STRING) {
		memcpy(fake_guest(ctx, args[1], 6), (f->pascal_ok & 0xFFu) ? "\x05Hello" : "\x04Junk", 6);  /* a failed conversion leaves bytes */
		return f->pascal_ok;
	}
	return f->returns;
}

static uint32_t fake_zone(void *ctx)
{
	return ((struct fake *)ctx)->zone;
}

static uint32_t fake_app_name(void *ctx)
{
	return ((struct fake *)ctx)->app_name;
}

static uint32_t fake_finder_name(void *ctx)
{
	(void)ctx;
	return 0x00ABE000u;
}

static uint32_t fake_port(void *ctx)
{
	return ((struct fake *)ctx)->port;
}

struct rig {
	struct fake f;
	struct cfm_qd_source qd;
	struct cfm_toolbox_source tb;
	struct cfm_bridge_env env;
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	g->f.hidden = 99;
	g->tb.ctx = &g->f;
	g->tb.carbon = fake_carbon;
	g->tb.scratch = fake_scratch;
	g->tb.application_zone = fake_zone;
	g->tb.application_name = fake_app_name;
	g->tb.finder_name = fake_finder_name;
	g->qd.ctx = &g->f;
	g->qd.the_port = fake_port;
	g->env.qd = &g->qd;
	g->env.ctx = &g->f;
	g->env.guest = fake_guest;
	g->env.call = fake_call;
	g->env.tb = &g->tb;
}

/* The routine called name from InterfaceLib with r3 to r6 = a0 to a3; *result starts as a0, as the host sets it */
static const char *call(struct rig *g, const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *result)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2, a3 };

	*result = a0;
	if (r == NULL)
		return "no such routine";
	return r->fn(&g->env, args, result);
}

/* Whether the fake saw exactly the Carbon call number n (from 0) to routine i, with these r3 to r5 */
static int call_n(const struct rig *g, unsigned n, unsigned i, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const uint32_t *a;
	unsigned k;

	if (n >= g->f.call_count || n >= MAX_CALLS || g->f.calls[n].code != CODE_BASE + 16 * i)
		return 0;
	a = g->f.calls[n].args;
	for (k = 3; k < CFM_INVOKE_ARGS; k++)
		if (a[k] != 0)
			return 0;
	return a[0] == a0 && a[1] == a1 && a[2] == a2;
}

/* Whether the fake saw exactly one Carbon call: to routine index i, with these r3 to r5 and nothing after */
static int one_call(const struct rig *g, unsigned i, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const uint32_t *a;
	unsigned k;

	if (g->f.call_count != 1 || g->f.calls[0].code != CODE_BASE + 16 * i)
		return 0;
	a = g->f.calls[0].args;
	for (k = 3; k < CFM_INVOKE_ARGS; k++)
		if (a[k] != 0)
			return 0;
	return a[0] == a0 && a[1] == a1 && a[2] == a2;
}

/* A routine that returns a NumVersion gives it in r3 to a classic caller, from the structure that Mach-O code returns in memory */
static void test_struct_results(void)
{
	static const struct { const char *name; uint32_t version; } rows[] = {
		{ "SndSoundManagerVersion", 0x03308000u }, { "SPBVersion", 0x01108002u },
	};
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		rig_init(&g);
		result = 0xEEEEEEEEu;
		CHECK("the version is the result, not the address of the structure", call(&g, rows[i].name, 0x77, 0x88, 0, 0, &result) == NULL
			&& result == rows[i].version);
		CHECK("Carbon is given a block of four bytes to return the structure in", g.f.call_count == 1 && g.f.calls[0].args[0] == SCRATCH_AT
			&& g.f.scratch_asked == 1 && g.f.scratch_length == 4);
		rig_init(&g);
		g.f.hidden = strcmp(rows[i].name, "SndSoundManagerVersion") == 0 ? I_SND_VERSION : I_SPB_VERSION;
		m = call(&g, rows[i].name, 0, 0, 0, 0, &result);
		CHECK("without the Carbon routine it is refused by name", m != NULL && strstr(m, rows[i].name) != NULL && g.f.call_count == 0);
		rig_init(&g);
		g.f.scratch_fails = 1;
		m = call(&g, rows[i].name, 0, 0, 0, 0, &result);
		CHECK("without memory for the structure it is refused", m != NULL && g.f.call_count == 0);
		rig_init(&g);
		g.env.tb = NULL;
		m = call(&g, rows[i].name, 0, 0, 0, 0, &result);
		CHECK("an environment without Carbon is refused", m != NULL && strstr(m, rows[i].name) != NULL);
	}
}

static void test_menus(void)
{
	static const struct { const char *name; unsigned carbon; } both[] = { { "EnableItem", 0 }, { "DisableItem", 1 } };
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	for (i = 0; i < 2; i++) {
		rig_init(&g);
		/* the item is a short: the upper half of its register is not part of it (GUESS M2) */
		CHECK(both[i].name, call(&g, both[i].name, 0xA0, 0x00030003u, 0, 0, &result) == NULL
			&& one_call(&g, both[i].carbon, 0xA0, 3, 0) && result == 0xA0);
		rig_init(&g);
		CHECK("item 0 is the whole menu and is passed as it is", call(&g, both[i].name, 0xA0, 0, 0, 0, &result) == NULL
			&& one_call(&g, both[i].carbon, 0xA0, 0, 0));
		rig_init(&g);
		g.f.hidden = both[i].carbon;
		m = call(&g, both[i].name, 0xA0, 1, 0, 0, &result);
		CHECK("a Carbon without the routine is refused by name", m != NULL && strstr(m, both[i].name) != NULL
			&& strstr(m, i ? "DisableMenuItem" : "EnableMenuItem") != NULL && g.f.call_count == 0);
		rig_init(&g);
		g.env.tb = NULL;
		m = call(&g, both[i].name, 0xA0, 1, 0, 0, &result);
		CHECK("an environment without Carbon is refused by name", m != NULL && strstr(m, both[i].name) != NULL);
		rig_init(&g);
		g.tb.carbon = NULL;
		m = call(&g, both[i].name, 0xA0, 1, 0, 0, &result);
		CHECK("so is a seam with no lookup", m != NULL && strstr(m, both[i].name) != NULL && g.f.call_count == 0);
		rig_init(&g);
		g.env.call = NULL;
		m = call(&g, both[i].name, 0xA0, 1, 0, 0, &result);
		CHECK("and an environment that cannot call code", m != NULL && strstr(m, both[i].name) != NULL);
		rig_init(&g);
		CHECK("an item above 31 goes through as it is (GUESS T2)", call(&g, both[i].name, 0xA0, 40, 0, 0, &result) == NULL
			&& one_call(&g, both[i].carbon, 0xA0, 40, 0));
	}

	rig_init(&g);
	CHECK("CheckItem checks", call(&g, "CheckItem", 0xA0, 2, 1, 0, &result) == NULL && one_call(&g, 2, 0xA0, 2, 1));
	rig_init(&g);
	CHECK("CheckItem unchecks", call(&g, "CheckItem", 0xA0, 2, 0, 0, &result) == NULL && one_call(&g, 2, 0xA0, 2, 0));
	rig_init(&g);
	/* checked is a Boolean, a byte: 0x100 is false and 0x101 is true */
	CHECK("a Boolean is one byte", call(&g, "CheckItem", 0xA0, 0xFFFF0002u, 0x100, 0, &result) == NULL
		&& one_call(&g, 2, 0xA0, 2, 0));
	rig_init(&g);
	CHECK("whatever sits above it", call(&g, "CheckItem", 0xA0, 2, 0x101, 0, &result) == NULL && one_call(&g, 2, 0xA0, 2, 1));
	rig_init(&g);
	g.f.hidden = 2;
	m = call(&g, "CheckItem", 0xA0, 2, 1, 0, &result);
	CHECK("CheckItem without CheckMenuItem is refused by name", m != NULL && strstr(m, "CheckItem") != NULL
		&& strstr(m, "CheckMenuItem") != NULL);

	rig_init(&g);
	g.f.returns = 5;
	CHECK("CountMItems is CountMenuItems", call(&g, "CountMItems", 0xA0, 0, 0, 0, &result) == NULL
		&& one_call(&g, 3, 0xA0, 0, 0) && result == 5);
	rig_init(&g);
	g.f.returns = 0xABCD0007u;
	CHECK("as a short: the upper half of r3 is not the count", call(&g, "CountMItems", 0xA0, 0, 0, 0, &result) == NULL
		&& result == 7);
	rig_init(&g);
	g.f.returns = 0x0001FFFFu;
	CHECK("zero extended, not sign extended (GUESS M3)", call(&g, "CountMItems", 0xA0, 0, 0, 0, &result) == NULL
		&& result == 0xFFFF);
	rig_init(&g);
	g.f.hidden = 3;
	m = call(&g, "CountMItems", 0xA0, 0, 0, 0, &result);
	CHECK("CountMItems without CountMenuItems is refused by name", m != NULL && strstr(m, "CountMenuItems") != NULL
		&& result == 0xA0);
}

static void fill(struct rig *g, uint32_t at, uint8_t byte, uint32_t length)
{
	memset(g->f.mem + (at - GUEST_BASE), byte, length);
}

static int all_bytes(const struct rig *g, uint32_t at, uint8_t byte, uint32_t length)
{
	uint32_t i;

	for (i = 0; i < length; i++)
		if (g->f.mem[at - GUEST_BASE + i] != byte)
			return 0;
	return 1;
}

static void test_menu_colors(void)
{
	struct rig g;
	uint32_t result;

	rig_init(&g);
	fill(&g, GUEST_BASE, 0xEE, 64);
	g.f.returns = 0x4D43;
	CHECK("GetMCInfo gives what Darling's GetMCInfo returns", call(&g, "GetMCInfo", 0x1234, 0, 0, 0, &result) == NULL
		&& g.f.call_count == 1 && g.f.calls[0].code == CODE_BASE + 16 * I_GET_MCINFO && result == 0x4D43);
	CHECK("SetMCInfo passes the table to Darling's SetMCInfo and leaves r3", call(&g, "SetMCInfo", GUEST_BASE, 0, 0, 0, &result) == NULL
		&& result == GUEST_BASE && g.f.calls[1].code == CODE_BASE + 16 * I_SET_MCINFO && g.f.calls[1].args[0] == GUEST_BASE);
	CHECK("so does DisposeMCInfo", call(&g, "DisposeMCInfo", GUEST_BASE, 0, 0, 0, &result) == NULL
		&& result == GUEST_BASE && g.f.calls[2].code == CODE_BASE + 16 * I_DISPOSE_MCINFO && all_bytes(&g, GUEST_BASE, 0xEE, 64));
}

static void test_windows(void)
{
	static const struct { const char *name; unsigned carbon; } both[] = { { "InvalRect", I_INVAL }, { "ValidRect", I_VALID } };
	enum { RECT = GUEST_BASE + 40 };
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	for (i = 0; i < 2; i++) {
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.window = 0xC0;
		CHECK(both[i].name, call(&g, both[i].name, RECT, 0, 0, 0, &result) == NULL && g.f.call_count == 2
			&& call_n(&g, 0, I_WINDOW_OF_PORT, 0xB0, 0, 0) && call_n(&g, 1, both[i].carbon, 0xC0, RECT, 0)
			&& result == RECT);
		rig_init(&g);
		g.f.port = 0xB0;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("a port that is no window's port is refused by name", m != NULL && strstr(m, both[i].name) != NULL
			&& strstr(m, "not a window") != NULL && g.f.call_count == 2
			&& call_n(&g, 1, I_WINDOW_PORT, 0xB0, 0, 0));
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.windowref = 0xB0;
		CHECK("a current port that is a window itself (SetPort(theWindow)) is that window",
			call(&g, both[i].name, RECT, 0, 0, 0, &result) == NULL && g.f.call_count == 3
			&& call_n(&g, 0, I_WINDOW_OF_PORT, 0xB0, 0, 0) && call_n(&g, 1, I_WINDOW_PORT, 0xB0, 0, 0)
			&& call_n(&g, 2, both[i].carbon, 0xB0, RECT, 0));
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.windowref = 0xB1;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("but another window's ref is not the current port", m != NULL && strstr(m, "not a window") != NULL);
		rig_init(&g);
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("no current port is refused before Carbon is asked", m != NULL && strstr(m, both[i].name) != NULL
			&& g.f.call_count == 0);
		rig_init(&g);
		g.env.qd = NULL;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("so is an environment with no QuickDraw source", m != NULL && strstr(m, both[i].name) != NULL
			&& g.f.call_count == 0);
		rig_init(&g);
		g.qd.the_port = NULL;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("and a source with no GetPort", m != NULL && strstr(m, both[i].name) != NULL && g.f.call_count == 0);
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.window = 0xC0;
		g.f.hidden = i ? I_VALID : I_INVAL;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("a Carbon without the window routine is refused by name", m != NULL
			&& strstr(m, i ? "ValidWindowRect" : "InvalWindowRect") != NULL);
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.hidden = I_WINDOW_OF_PORT;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("and without GetWindowFromPort", m != NULL && strstr(m, "GetWindowFromPort") != NULL);
		rig_init(&g);
		g.f.port = 0xB0;
		g.f.hidden = I_WINDOW_PORT;
		m = call(&g, both[i].name, RECT, 0, 0, 0, &result);
		CHECK("and without GetWindowPort, once GetWindowFromPort found nothing", m != NULL
			&& strstr(m, "GetWindowPort") != NULL);
	}
}

static void test_files(void)
{
	enum { OUT = GUEST_BASE + 100, REPLY = GUEST_BASE + 120, TYPES = GUEST_BASE + 110 };
	struct rig g;
	uint32_t result, i;
	const char *m;
	int clean;

	rig_init(&g);
	g.f.pb_vref = -2;
	fill(&g, SCRATCH_AT, 0xEE, FCB_SIZE);
	fill(&g, OUT, 0x77, 8);
	CHECK("GetVRefNum succeeds", call(&g, "GetVRefNum", 0x00050007u, OUT, 0, 0, &result) == NULL && result == 0);
	CHECK("through PBGetFCBInfoSync on a block of 62 bytes", g.f.scratch_asked == 1 && g.f.scratch_length == FCB_SIZE
		&& g.f.call_count == 1 && call_n(&g, 0, I_PB_FCB, SCRATCH_AT, 0, 0));
	clean = g.f.pb_seen[FCB_AT_IOREFNUM] == 0 && g.f.pb_seen[FCB_AT_IOREFNUM + 1] == 7;
	for (i = 0; i < FCB_SIZE; i++)
		clean = clean && (i == FCB_AT_IOREFNUM + 1 || g.f.pb_seen[i] == 0);
	CHECK("whose only field is ioRefNum, a short, with ioFCBIndx 0 (the block is cleared)", clean);
	CHECK("the volume of ioFCBVRefNum is stored big endian in *vRefNum", g.f.mem[OUT - GUEST_BASE] == 0xFF
		&& g.f.mem[OUT - GUEST_BASE + 1] == 0xFE);
	CHECK("and nothing else is written", all_bytes(&g, OUT + 2, 0x77, 6) && g.f.mem[OUT - GUEST_BASE - 1] == 0);

	rig_init(&g);
	g.f.pb_err = -51;
	g.f.pb_vref = 9;
	fill(&g, OUT, 0x77, 2);
	CHECK("an error is the result, sign extended (rfNumErr)", call(&g, "GetVRefNum", 3, OUT, 0, 0, &result) == NULL
		&& result == 0xFFFFFFCDu);
	CHECK("and *vRefNum is left alone", g.f.mem[OUT - GUEST_BASE] == 0x77 && g.f.mem[OUT - GUEST_BASE + 1] == 0x77);
	rig_init(&g);
	g.f.pb_err = -51;
	CHECK("an error needs no valid *vRefNum", call(&g, "GetVRefNum", 3, 0, 0, 0, &result) == NULL && result == 0xFFFFFFCDu);
	rig_init(&g);
	m = call(&g, "GetVRefNum", 3, 0, 0, 0, &result);
	CHECK("but a success with no place to store the volume is refused by name", m != NULL && strstr(m, "GetVRefNum") != NULL);
	rig_init(&g);
	g.f.scratch_fails = 1;
	m = call(&g, "GetVRefNum", 3, OUT, 0, 0, &result);
	CHECK("no scratch memory is refused by name", m != NULL && strstr(m, "GetVRefNum") != NULL && g.f.call_count == 0);
	rig_init(&g);
	g.env.tb = NULL;
	m = call(&g, "GetVRefNum", 3, OUT, 0, 0, &result);
	CHECK("so is an environment without Carbon", m != NULL && strstr(m, "GetVRefNum") != NULL);
	rig_init(&g);
	g.f.hidden = I_PB_FCB;
	m = call(&g, "GetVRefNum", 3, OUT, 0, 0, &result);
	CHECK("a Carbon without PBGetFCBInfoSync is refused by name", m != NULL && strstr(m, "PBGetFCBInfoSync") != NULL);

	rig_init(&g);
	CHECK("OpenDeskAcc opens nothing and answers 0", call(&g, "OpenDeskAcc", GUEST_BASE, 0, 0, 0, &result) == NULL
		&& result == 0 && g.f.call_count == 0);

	rig_init(&g);
	fill(&g, GUEST_BASE, 0xEE, 256);
	CHECK("StandardGetFile cancels", call(&g, "StandardGetFile", 0xF1, 2, TYPES, REPLY, &result) == NULL && result == 0xF1);
	CHECK("by zeroing the 88 bytes of the reply, sfGood first", all_bytes(&g, REPLY, 0, 88)
		&& g.f.mem[REPLY - GUEST_BASE + 87] == 0);
	CHECK("and no more than that", g.f.mem[REPLY - GUEST_BASE - 1] == 0xEE && g.f.mem[REPLY - GUEST_BASE + 88] == 0xEE
		&& all_bytes(&g, TYPES, 0xEE, 4) && g.f.call_count == 0);
	rig_init(&g);
	fill(&g, GUEST_BASE, 0xEE, 256);
	CHECK("StandardPutFile cancels", call(&g, "StandardPutFile", 0, 0, REPLY, 0, &result) == NULL
		&& all_bytes(&g, REPLY, 0, 88) && g.f.mem[REPLY - GUEST_BASE - 1] == 0xEE && g.f.mem[REPLY - GUEST_BASE + 88] == 0xEE
		&& g.f.call_count == 0);
	rig_init(&g);
	m = call(&g, "StandardGetFile", 0xF1, 2, TYPES, 0, &result);
	CHECK("a reply that is not in guest memory is refused by name", m != NULL && strstr(m, "StandardGetFile") != NULL);
	rig_init(&g);
	m = call(&g, "StandardPutFile", 0xF2, 0xF3, GUEST_BASE + GUEST_SIZE - 87, 0, &result);
	CHECK("so is one that runs past its end", m != NULL && strstr(m, "StandardPutFile") != NULL);
}

static void test_memory_and_text(void)
{
	enum { TEXT = GUEST_BASE + 64, LOCS = GUEST_BASE + 200 };
	static const uint8_t expect[] = { 0, 0, 0, 1, 0, 3, 0, 6, 0, 10 };
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	rig_init(&g);
	g.f.zone = 0x00ABC000u;
	CHECK("ApplicationZone is the host's zone", call(&g, "ApplicationZone", 0, 0, 0, 0, &result) == NULL
		&& result == 0x00ABC000u);
	g.f.zone = 0;
	m = call(&g, "ApplicationZone", 0, 0, 0, 0, &result);
	CHECK("a host with no zone is refused by name", m != NULL && strstr(m, "ApplicationZone") != NULL);
	g.env.tb = NULL;
	CHECK("so is an environment without one", call(&g, "ApplicationZone", 0, 0, 0, 0, &result) != NULL);

	rig_init(&g);
	CHECK("the application heap has no limit to grow to: NIL", call(&g, "LMGetApplLimit", 0x1234, 0, 0, 0, &result) == NULL
		&& result == 0 && g.f.call_count == 0);

	rig_init(&g);
	g.f.app_name = 0x00ABD000u;
	CHECK("LMGetCurApName is the host's name", call(&g, "LMGetCurApName", 0, 0, 0, 0, &result) == NULL
		&& result == 0x00ABD000u);
	g.f.app_name = 0;
	m = call(&g, "LMGetCurApName", 0, 0, 0, 0, &result);
	CHECK("a host that does not know it is refused by name", m != NULL && strstr(m, "LMGetCurApName") != NULL);

	rig_init(&g);
	m = call(&g, "CustomGetFile", 0, 0, 0, 0, &result);
	CHECK("CustomGetFile of a caller without the parameters on the stack is refused by name", m != NULL && strstr(m, "CustomGetFile") != NULL);
	m = call(&g, "CustomPutFile", 0, 0, 0, 0, &result);
	CHECK("so is CustomPutFile", m != NULL && strstr(m, "CustomPutFile") != NULL);

	rig_init(&g);
	CHECK("LMGetFinderName is the host's FinderName", call(&g, "LMGetFinderName", 0, 0, 0, 0, &result) == NULL && result == 0x00ABE000u);
	g.tb.finder_name = NULL;
	m = call(&g, "LMGetFinderName", 0, 0, 0, 0, &result);
	CHECK("a host that has none is refused by name", m != NULL && strstr(m, "LMGetFinderName") != NULL);

	rig_init(&g);
	CHECK("GetDefFontSize is 12", call(&g, "GetDefFontSize", 0x1234, 0, 0, 0, &result) == NULL && result == 12);

	rig_init(&g);
	fill(&g, GUEST_BASE, 0xEE, 256);
	for (i = 0; i < 4; i++)
		g.f.mem[TEXT - GUEST_BASE + i] = (uint8_t)(i + 1);
	CHECK("MeasureText", call(&g, "MeasureText", 0x00070004u, TEXT, LOCS, 0, &result) == NULL);
	CHECK("takes the count as a short and asks TextWidth for the first i bytes, i = 1 to count", g.f.call_count == 4
		&& call_n(&g, 0, I_TEXTWIDTH, TEXT, 0, 1) && call_n(&g, 1, I_TEXTWIDTH, TEXT, 0, 2)
		&& call_n(&g, 2, I_TEXTWIDTH, TEXT, 0, 3) && call_n(&g, 3, I_TEXTWIDTH, TEXT, 0, 4));
	CHECK("charLocs is 0 and then the widths, count + 1 big endian integers (TextWidth's upper half of r3 is not one)",
		memcmp(g.f.mem + (LOCS - GUEST_BASE), expect, sizeof expect) == 0);
	CHECK("and ends there", g.f.mem[LOCS - GUEST_BASE - 1] == 0xEE && g.f.mem[LOCS - GUEST_BASE + 10] == 0xEE);
	rig_init(&g);
	fill(&g, GUEST_BASE, 0xEE, 256);
	CHECK("a count of 0 gives the single 0 and asks nobody", call(&g, "MeasureText", 0, TEXT, LOCS, 0, &result) == NULL
		&& g.f.call_count == 0 && g.f.mem[LOCS - GUEST_BASE] == 0 && g.f.mem[LOCS - GUEST_BASE + 1] == 0
		&& g.f.mem[LOCS - GUEST_BASE + 2] == 0xEE);
	rig_init(&g);
	m = call(&g, "MeasureText", 0xFFFF, TEXT, LOCS, 0, &result);
	CHECK("a negative count is refused by name", m != NULL && strstr(m, "MeasureText") != NULL && g.f.call_count == 0);
	rig_init(&g);
	m = call(&g, "MeasureText", 4, TEXT, GUEST_BASE + GUEST_SIZE - 9, 0, &result);
	CHECK("a charLocs that does not hold count + 1 integers is refused", m != NULL && g.f.call_count == 0);
	rig_init(&g);
	g.f.hidden = I_TEXTWIDTH;
	m = call(&g, "MeasureText", 2, TEXT, LOCS, 0, &result);
	CHECK("a Carbon without TextWidth is refused by name", m != NULL && strstr(m, "TextWidth") != NULL);
	rig_init(&g);
	m = call(&g, "MeasureText", 4, GUEST_BASE + GUEST_SIZE - 3, LOCS, 0, &result);
	CHECK("a text that does not lie in guest memory is refused", m != NULL && strstr(m, "MeasureText") != NULL
		&& g.f.call_count == 0);
	rig_init(&g);
	CHECK("a text that ends exactly where guest memory ends is served", call(&g, "MeasureText", 4,
		GUEST_BASE + GUEST_SIZE - 4, LOCS, 0, &result) == NULL && g.f.call_count == 4);
	rig_init(&g);
	CHECK("a count of 0 needs no text at all", call(&g, "MeasureText", 0, 0, LOCS, 0, &result) == NULL
		&& g.f.call_count == 0);
	rig_init(&g);
	CHECK("a charLocs that ends exactly where guest memory ends is served", call(&g, "MeasureText", 4, TEXT,
		GUEST_BASE + GUEST_SIZE - 10, 0, &result) == NULL && g.f.call_count == 4);
}

/* The largest count a short holds: the loop must end, and the array of 32768 integers is written exactly */
static void test_measure_text_largest(void)
{
	enum { COUNT = 32767, BIG_TEXT = GUEST_BASE + 256, BIG_LOCS = GUEST_BASE + 0x8200 };
	struct rig g;
	uint32_t result;
	const uint8_t *locs = NULL;
	static const unsigned at[] = { 0, 1, 2, 100, 32766, 32767 };
	unsigned i;
	int right = 1;

	rig_init(&g);
	memset(g.f.mem + (BIG_TEXT - GUEST_BASE), 1, COUNT);  /* every byte is 1 wide, so a prefix of i bytes is i wide */
	g.f.mem[BIG_LOCS - GUEST_BASE + 2 * (COUNT + 1)] = 0xEE;
	CHECK("MeasureText of 32767 bytes ends", call(&g, "MeasureText", COUNT, BIG_TEXT, BIG_LOCS, 0, &result) == NULL
		&& g.f.call_count == COUNT);
	locs = g.f.mem + (BIG_LOCS - GUEST_BASE);
	for (i = 0; i < sizeof at / sizeof at[0]; i++)
		right = right && locs[2 * at[i]] == (uint8_t)(at[i] >> 8) && locs[2 * at[i] + 1] == (uint8_t)at[i];
	CHECK("with charLocs[i] = i and nothing past the 32768th integer", right && locs[2 * (COUNT + 1)] == 0xEE);
}

static uint32_t be32(const struct rig *g, uint32_t at)
{
	return get32(g->f.mem + (at - GUEST_BASE));
}

/* The Scrap Manager: a handle at HANDLE whose master pointer is DATA; OFFSET is the guest's offset variable. The
   scratch block (SCRATCH_AT) holds the ScrapRef at 0 and the Size at 4. */
static void test_scrap(void)
{
	enum { HANDLE = GUEST_BASE + 0x1000, DATA = GUEST_BASE + 0x1400, OFFSET = GUEST_BASE + 0x1100 };
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	rig_init(&g);
	memcpy(g.f.scrap_data, "hello world", 11);
	g.f.scrap_length = 11;
	put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
	fill(&g, DATA, 0xEE, 16);
	fill(&g, OFFSET, 0xEE, 4);
	CHECK("GetScrap fills the handle and answers the length", call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result) == NULL
		&& result == 11 && memcmp(g.f.mem + (DATA - GUEST_BASE), "hello world", 11) == 0 && g.f.mem[DATA - GUEST_BASE + 11] == 0xEE);
	CHECK("by the current scrap's flavor, in this order", g.f.call_count == 5 && g.f.calls[0].code == CODE_BASE + 16 * I_CUR_SCRAP
		&& g.f.calls[0].args[0] == SCRATCH_AT && call_n(&g, 1, I_SCRAP_SIZE, SCRAP_REF, SCRAP_TYPE, SCRATCH_AT + 4)
		&& call_n(&g, 2, I_SET_HSIZE, HANDLE, 11, 0) && g.f.calls[3].code == CODE_BASE + 16 * I_MEM_ERROR
		&& g.f.calls[4].code == CODE_BASE + 16 * I_SCRAP_DATA && g.f.calls[4].args[0] == SCRAP_REF
		&& g.f.calls[4].args[1] == SCRAP_TYPE && g.f.calls[4].args[2] == SCRATCH_AT + 4 && g.f.calls[4].args[3] == DATA);
	CHECK("*offset is 0 (GUESS T13)", be32(&g, OFFSET) == 0);
	CHECK("one scratch block of 8 bytes", g.f.scratch_asked == 1 && g.f.scratch_length == 8);

	rig_init(&g);
	g.f.scrap_length = 11;
	fill(&g, OFFSET, 0xEE, 4);
	CHECK("a NIL handle asks only for the length", call(&g, "GetScrap", 0, SCRAP_TYPE, OFFSET, 0, &result) == NULL
		&& result == 11 && g.f.call_count == 2 && be32(&g, OFFSET) == 0);
	rig_init(&g);
	g.f.scrap_length = 0x10005;
	CHECK("a NIL handle answers a length of more than 16 bits whole", call(&g, "GetScrap", 0, SCRAP_TYPE, OFFSET, 0, &result) == NULL
		&& result == 0x10005);
	rig_init(&g);
	g.f.scrap_length = 11;
	fill(&g, GUEST_BASE + GUEST_SIZE - 4, 0xEE, 4);
	CHECK("an offset in the last 4 bytes of guest memory is served", call(&g, "GetScrap", 0, SCRAP_TYPE, GUEST_BASE + GUEST_SIZE - 4, 0, &result)
		== NULL && result == 11 && be32(&g, GUEST_BASE + GUEST_SIZE - 4) == 0);
	m = call(&g, "GetScrap", 0, SCRAP_TYPE, GUEST_BASE + GUEST_SIZE - 3, 0, &result);
	CHECK("and one that ends past it is refused by name", m != NULL && strstr(m, "GetScrap") != NULL);
	rig_init(&g);
	g.f.scrap_length = 11;
	memcpy(g.f.scrap_data, "hello world", 11);
	put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
	CHECK("a NIL offset is not written", call(&g, "GetScrap", HANDLE, SCRAP_TYPE, 0, 0, &result) == NULL && result == 11
		&& memcmp(g.f.mem + (DATA - GUEST_BASE), "hello world", 11) == 0);

	rig_init(&g);
	g.f.scrap_length = 11;
	put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
	fill(&g, DATA, 0xEE, 16);
	fill(&g, OFFSET, 0xEE, 4);
	CHECK("a type the scrap does not have is noTypeErr, and nothing is touched", call(&g, "GetScrap", HANDLE, 0x50494354u, OFFSET, 0,
		&result) == NULL && result == NO_TYPE_ERR && g.f.call_count == 2 && all_bytes(&g, DATA, 0xEE, 16) && all_bytes(&g, OFFSET, 0xEE, 4));
	rig_init(&g);
	g.f.cur_scrap_err = 0xFFFFF01Cu;  /* -4068: an error that does not fit a short */
	CHECK("an error of GetCurrentScrap is the result, as 32 bits", call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result) == NULL
		&& result == 0xFFFFF01Cu && g.f.call_count == 1);
	rig_init(&g);
	g.f.scrap_length = 11;
	g.f.mem_err = -108;
	put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
	fill(&g, OFFSET, 0xEE, 4);
	CHECK("a handle that cannot grow is memFullErr, sign extended, and no data is copied", call(&g, "GetScrap", HANDLE, SCRAP_TYPE,
		OFFSET, 0, &result) == NULL && result == 0xFFFFFF94u && g.f.call_count == 4 && all_bytes(&g, OFFSET, 0xEE, 4));
	rig_init(&g);
	g.f.scrap_length = 11;
	g.f.flavor_err = 0xFFFFF01Cu;
	put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
	fill(&g, OFFSET, 0xEE, 4);
	CHECK("an error of GetScrapFlavorData is the result and *offset stays", call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result)
		== NULL && result == 0xFFFFF01Cu && all_bytes(&g, OFFSET, 0xEE, 4));
	rig_init(&g);
	CHECK("a scrap flavor of no bytes resizes the handle to 0 and copies nothing", call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0,
		&result) == NULL && result == 0 && g.f.call_count == 4 && call_n(&g, 2, I_SET_HSIZE, HANDLE, 0, 0));

	rig_init(&g);
	g.f.scrap_length = 11;
	m = call(&g, "GetScrap", 0x10, SCRAP_TYPE, OFFSET, 0, &result);
	CHECK("a handle that is not guest memory is refused by name before any Carbon call", m != NULL && strstr(m, "GetScrap") != NULL
		&& g.f.call_count == 0);
	rig_init(&g);
	m = call(&g, "GetScrap", HANDLE, SCRAP_TYPE, 0x10, 0, &result);
	CHECK("an offset that is not guest memory is refused before any Carbon call", m != NULL && strstr(m, "GetScrap") != NULL
		&& g.f.call_count == 0);
	for (i = I_CUR_SCRAP; i <= I_MEM_ERROR; i++) {
		if (i == I_PUT_FLAVOR || i == I_CLEAR_SCRAP)
			continue;
		rig_init(&g);
		g.f.scrap_length = 11;
		put32(g.f.mem + (HANDLE - GUEST_BASE), DATA);
		g.f.hidden = i;
		m = call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result);
		CHECK("GetScrap without one of its Carbon routines is refused by name", m != NULL && strstr(m, "GetScrap") != NULL
			&& strstr(m, known[i]) != NULL);
	}
	rig_init(&g);
	g.f.scratch_fails = 1;
	m = call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result);
	CHECK("no scratch memory is refused by name", m != NULL && strstr(m, "GetScrap") != NULL && g.f.call_count == 0);
	rig_init(&g);
	g.env.tb = NULL;
	m = call(&g, "GetScrap", HANDLE, SCRAP_TYPE, OFFSET, 0, &result);
	CHECK("an environment without Carbon is refused by name", m != NULL && strstr(m, "GetScrap") != NULL);

	rig_init(&g);
	g.f.returns = 0xFFFFF01Du;  /* PutScrapFlavor's status, all 32 bits */
	CHECK("PutScrap is PutScrapFlavor of the current scrap, no flags, with the length and the data", call(&g, "PutScrap", 5,
		SCRAP_TYPE, DATA, 0, &result) == NULL && g.f.call_count == 2 && g.f.calls[0].code == CODE_BASE + 16 * I_CUR_SCRAP
		&& g.f.calls[1].code == CODE_BASE + 16 * I_PUT_FLAVOR && g.f.calls[1].args[0] == SCRAP_REF
		&& g.f.calls[1].args[1] == SCRAP_TYPE && g.f.calls[1].args[2] == 0 && g.f.calls[1].args[3] == 5
		&& g.f.calls[1].args[4] == DATA && g.f.calls[1].args[5] == 0 && result == 0xFFFFF01Du);
	rig_init(&g);
	CHECK("a negative length is paramErr and nothing reaches Carbon", call(&g, "PutScrap", 0xFFFFFFFFu, SCRAP_TYPE, DATA, 0, &result) == NULL
		&& result == 0xFFFFFFCEu && g.f.call_count == 0 && g.f.scratch_asked == 0);
	rig_init(&g);
	CHECK("a length of 0 goes through", call(&g, "PutScrap", 0, SCRAP_TYPE, DATA, 0, &result) == NULL && g.f.call_count == 2);
	rig_init(&g);
	g.f.cur_scrap_err = 0xFFFFF01Cu;
	CHECK("PutScrap stops at an error of GetCurrentScrap", call(&g, "PutScrap", 5, SCRAP_TYPE, DATA, 0, &result) == NULL
		&& g.f.call_count == 1 && result == 0xFFFFF01Cu);
	for (i = 0; i < 2; i++) {
		rig_init(&g);
		g.f.hidden = i ? I_PUT_FLAVOR : I_CUR_SCRAP;
		m = call(&g, "PutScrap", 5, SCRAP_TYPE, DATA, 0, &result);
		CHECK("PutScrap without one of its Carbon routines is refused by name", m != NULL && strstr(m, "PutScrap") != NULL
			&& strstr(m, known[g.f.hidden]) != NULL);
	}
	rig_init(&g);
	g.f.scratch_fails = 1;
	CHECK("PutScrap without scratch memory is refused", call(&g, "PutScrap", 5, SCRAP_TYPE, DATA, 0, &result) != NULL);

	rig_init(&g);
	g.f.returns = 0xFFFFF01Cu;
	CHECK("ZeroScrap is ClearCurrentScrap, with its status as 32 bits", call(&g, "ZeroScrap", 0, 0, 0, 0, &result) == NULL
		&& one_call(&g, I_CLEAR_SCRAP, 0, 0, 0) && result == 0xFFFFF01Cu);
	rig_init(&g);
	g.f.hidden = I_CLEAR_SCRAP;
	m = call(&g, "ZeroScrap", 0, 0, 0, 0, &result);
	CHECK("ZeroScrap without ClearCurrentScrap is refused by name", m != NULL && strstr(m, "ClearCurrentScrap") != NULL
		&& strstr(m, "ZeroScrap") != NULL);
}

static double seconds_since(const struct timespec *start)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)(now.tv_sec - start->tv_sec) + (double)(now.tv_nsec - start->tv_nsec) / 1e9;
}

/* The Desk Manager's do-nothing rows and SystemEdit, and Delay with the clock */
static void test_desk_and_delay(void)
{
	static const char *const nothing[] = { "SystemTask", "SystemClick", "CloseDeskAcc" };
	enum { FINAL = GUEST_BASE + 0x1100 };
	struct rig g;
	struct timespec start;
	uint32_t result;
	const char *m;
	unsigned i;

	for (i = 0; i < 3; i++) {
		rig_init(&g);
		CHECK(nothing[i], call(&g, nothing[i], 0x1234, 0x5678, 0, 0, &result) == NULL && g.f.call_count == 0
			&& g.f.scratch_asked == 0 && result == 0x1234);
	}
	rig_init(&g);
	CHECK("SystemEdit says the command was not handled", call(&g, "SystemEdit", 3, 0, 0, 0, &result) == NULL && result == 0
		&& g.f.call_count == 0);

	rig_init(&g);
	g.f.returns = 0xABCD1234u;
	fill(&g, FINAL, 0xEE, 8);
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK("Delay waits and stores TickCount", call(&g, "Delay", 10, FINAL, 0, 0, &result) == NULL
		&& one_call(&g, I_TICKCOUNT, 0, 0, 0) && be32(&g, FINAL) == 0xABCD1234u && g.f.mem[FINAL - GUEST_BASE + 4] == 0xEE);
	CHECK("for 10 ticks, 167 milliseconds, and no more than 250", seconds_since(&start) >= 0.165 && seconds_since(&start) < 0.25);
	rig_init(&g);
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK("a Delay of no ticks does not wait", call(&g, "Delay", 0, FINAL, 0, 0, &result) == NULL && one_call(&g, I_TICKCOUNT, 0, 0, 0)
		&& seconds_since(&start) < 0.1);
	rig_init(&g);
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK("a NIL finalTicks is served and Carbon is not asked for the time", call(&g, "Delay", 10, 0, 0, 0, &result) == NULL
		&& g.f.call_count == 0 && seconds_since(&start) >= 0.165);
	rig_init(&g);
	g.f.returns = 0xABCD1234u;
	CHECK("a finalTicks in the last 4 bytes of guest memory is served", call(&g, "Delay", 0, GUEST_BASE + GUEST_SIZE - 4, 0, 0, &result)
		== NULL && be32(&g, GUEST_BASE + GUEST_SIZE - 4) == g.f.returns);
	m = call(&g, "Delay", 0, GUEST_BASE + GUEST_SIZE - 3, 0, 0, &result);
	CHECK("and one that ends past it is refused by name", m != NULL && strstr(m, "Delay") != NULL);
	rig_init(&g);
	clock_gettime(CLOCK_MONOTONIC, &start);
	m = call(&g, "Delay", 10, 0x10, 0, 0, &result);
	CHECK("a finalTicks outside guest memory is refused by name before the wait", m != NULL && strstr(m, "Delay") != NULL
		&& seconds_since(&start) < 0.1 && g.f.call_count == 0);
	rig_init(&g);
	g.f.hidden = I_TICKCOUNT;
	m = call(&g, "Delay", 0, FINAL, 0, 0, &result);
	CHECK("Delay without TickCount is refused by name", m != NULL && strstr(m, "Delay") != NULL && strstr(m, "TickCount") != NULL);
	rig_init(&g);
	g.env.tb = NULL;
	m = call(&g, "Delay", 0, FINAL, 0, 0, &result);
	CHECK("Delay in an environment without Carbon is refused by name", m != NULL && strstr(m, "Delay") != NULL);
}

static void test_title_dialog_control(void)
{
	enum { TITLE = GUEST_BASE + 0x1200, STRING = 0x4F000001u, CONTROL = 0xC0C0, STYLE = GUEST_BASE + 0x1500 };
	struct rig g;
	uint32_t result;
	const struct cfm_bridge_routine *sc;
	const char *m;
	unsigned i;

	rig_init(&g);
	g.f.title_string = STRING;
	g.f.pascal_ok = 0xABCD0001u;  /* a Boolean is a byte */
	fill(&g, TITLE, 0xEE, 258);
	CHECK("GetWTitle gives the application's Str255 to CFStringGetPascalString in MacRoman and releases the string",
		call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result) == NULL && g.f.call_count == 3 && g.f.calls[0].code == CODE_BASE + 16 * I_COPY_TITLE
		&& g.f.calls[0].args[0] == 0xA0 && g.f.calls[0].args[1] == SCRATCH_AT && g.f.calls[1].code == CODE_BASE + 16 * I_PASCAL_STRING
		&& g.f.calls[1].args[0] == STRING && g.f.calls[1].args[1] == TITLE && g.f.calls[1].args[2] == 256 && g.f.calls[1].args[3] == 0
		&& g.f.calls[2].code == CODE_BASE + 16 * I_CF_RELEASE && g.f.calls[2].args[0] == STRING);
	CHECK("the title is the pascal string, and nothing after the 256 bytes was touched", memcmp(g.f.mem + (TITLE - GUEST_BASE),
		"\x05Hello", 6) == 0 && g.f.mem[TITLE - GUEST_BASE + 256] == 0xEE && g.f.mem[TITLE - GUEST_BASE + 257] == 0xEE);
	rig_init(&g);
	g.f.title_string = STRING;
	g.f.pascal_ok = 0xABCD0100u;  /* the Boolean's byte is 0 whatever is above it */
	fill(&g, TITLE, 0xEE, 8);
	CHECK("a title that does not convert is the empty string, and the string is released", call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result)
		== NULL && g.f.mem[TITLE - GUEST_BASE] == 0 && g.f.call_count == 3 && g.f.calls[2].code == CODE_BASE + 16 * I_CF_RELEASE);
	rig_init(&g);
	g.f.title_string = STRING;
	g.f.title_err = 0xFFFFFFCEu;
	fill(&g, TITLE, 0xEE, 8);
	CHECK("an error of Carbon is the empty string and nothing is converted", call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result) == NULL
		&& g.f.mem[TITLE - GUEST_BASE] == 0 && g.f.call_count == 1);
	rig_init(&g);
	fill(&g, TITLE, 0xEE, 8);
	CHECK("a window with no title string is the empty string", call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result) == NULL
		&& g.f.mem[TITLE - GUEST_BASE] == 0 && g.f.call_count == 1);
	rig_init(&g);
	m = call(&g, "GetWTitle", 0xA0, GUEST_BASE + GUEST_SIZE - 255, 0, 0, &result);
	CHECK("a title that is not 256 bytes of guest memory is refused by name, with no Carbon call", m != NULL && strstr(m, "GetWTitle") != NULL
		&& g.f.call_count == 0);
	rig_init(&g);
	CHECK("a title that ends exactly where guest memory ends is served", call(&g, "GetWTitle", 0xA0, GUEST_BASE + GUEST_SIZE - 256, 0, 0, &result)
		== NULL);
	for (i = I_COPY_TITLE; i <= I_CF_RELEASE; i++) {
		rig_init(&g);
		g.f.title_string = STRING;
		g.f.pascal_ok = 1;
		g.f.hidden = i;
		m = call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result);
		CHECK("GetWTitle without one of its Carbon routines is refused by name", m != NULL && strstr(m, "GetWTitle") != NULL
			&& strstr(m, known[i]) != NULL);
	}
	rig_init(&g);
	g.f.scratch_fails = 1;
	CHECK("GetWTitle without scratch memory is refused", call(&g, "GetWTitle", 0xA0, TITLE, 0, 0, &result) != NULL);

	rig_init(&g);
	CHECK("UpdateDialog is DrawDialog of the dialog", call(&g, "UpdateDialog", 0xD1, 0x1234, 0, 0, &result) == NULL
		&& one_call(&g, I_DRAW_DIALOG, 0xD1, 0, 0));
	rig_init(&g);
	g.f.hidden = I_DRAW_DIALOG;
	m = call(&g, "UpdateDialog", 0xD1, 0, 0, 0, &result);
	CHECK("UpdateDialog without DrawDialog is refused by name", m != NULL && strstr(m, "UpdateDialog") != NULL && strstr(m, "DrawDialog") != NULL);

	sc = cfm_bridge_find("AppearanceLib", "SetControlFontStyle");
	CHECK("SetControlFontStyle is AppearanceLib's and not InterfaceLib's", sc != NULL && cfm_bridge_find("InterfaceLib", "SetControlFontStyle") == NULL);
	if (sc == NULL)
		return;
	rig_init(&g);
	g.f.returns = 0xFFFF8A7Bu;  /* -30597 */
	CHECK("SetControlFontStyle is Darling's, with the control and the guest's record",
		sc->fn(&g.env, (uint32_t[CFM_BRIDGE_ARGS]){ CONTROL, STYLE }, &result) == NULL && g.f.call_count == 1
		&& g.f.calls[0].code == CODE_BASE + 16 * I_SET_CTL_STYLE && g.f.calls[0].args[0] == CONTROL && g.f.calls[0].args[1] == STYLE
		&& g.f.calls[0].args[2] == 0);
	CHECK("and the OSErr is the short of the status, sign extended", result == 0xFFFF8A7Bu);
	rig_init(&g);
	g.f.returns = 0xABCD0000u;
	CHECK("a status whose short is 0 is noErr", sc->fn(&g.env, (uint32_t[CFM_BRIDGE_ARGS]){ CONTROL, STYLE }, &result) == NULL && result == 0);
	rig_init(&g);
	g.f.hidden = I_SET_CTL_STYLE;
	m = sc->fn(&g.env, (uint32_t[CFM_BRIDGE_ARGS]){ CONTROL, STYLE }, &result);
	CHECK("SetControlFontStyle without Darling's is refused by name", m != NULL && strstr(m, "SetControlFontStyle") != NULL);
}

static void test_desktop_manager(void)
{
	static const char *const names[] = { "PBDTAddAPPLSync", "PBDTAddIconSync", "PBDTFlushSync", "PBDTCloseDown" };
	enum { BLOCK = GUEST_BASE + 0x1300 };
	struct rig g;
	uint32_t result;
	const char *m;
	unsigned i;

	for (i = 0; i < 4; i++) {
		rig_init(&g);
		fill(&g, BLOCK, 0xEE, 40);
		CHECK(names[i], call(&g, names[i], BLOCK, 0, 0, 0, &result) == NULL && result == 0xFFFFFFCDu && g.f.call_count == 0
			&& g.f.mem[BLOCK - GUEST_BASE + 16] == 0xFF && g.f.mem[BLOCK - GUEST_BASE + 17] == 0xCD);
		CHECK("answers rfNumErr in ioResult only, and the rest of the block is as it was", all_bytes(&g, BLOCK, 0xEE, 16)
			&& all_bytes(&g, BLOCK + 18, 0xEE, 22));
		rig_init(&g);
		fill(&g, BLOCK, 0xEE, 40);
		CHECK("a NIL block is paramErr and nothing is written", call(&g, names[i], 0, 0, 0, 0, &result) == NULL && result == 0xFFFFFFCEu
			&& all_bytes(&g, BLOCK, 0xEE, 40));
		rig_init(&g);
		m = call(&g, names[i], GUEST_BASE + GUEST_SIZE - 17, 0, 0, 0, &result);
		CHECK("a block that does not hold ioResult is refused by name", m != NULL && strstr(m, names[i]) != NULL);
		rig_init(&g);
		CHECK("one that ends right after ioResult is served", call(&g, names[i], GUEST_BASE + GUEST_SIZE - 18, 0, 0, 0, &result) == NULL
			&& result == 0xFFFFFFCDu);
	}
}

/* The Open Transport names: the library each is imported from, the Carbon routine it runs, and what that takes in r3 to r10 */
static void test_open_transport(void)
{
	static const struct { const char *library, *name; unsigned carbon; uint32_t want[CFM_INVOKE_ARGS], result; } rows[] = {
		{ "OTClientUtilLib", "InitOpenTransportPriv", I_OT_INIT, { 1 }, 0xFFFFF01Cu },
		{ "OTClientUtilLib", "CloseOpenTransportPriv", I_OT_CLOSE, { 0 }, 5 }  /* a void routine leaves r3 alone */,
		{ "OTClientUtilLib", "OTAllocMemPriv", I_OT_ALLOC, { 0xC1 }, 0xFFFFF01Cu },
		{ "OTClientLib", "OTOpenEndpointPriv", I_OT_OPEN, { 0xC1, 0xC2, 0xC3, 0xC4 }, 0xFFFFF01Cu },
		{ "OTClientLib", "OTCloseProviderPriv", I_OT_CLOSE_PROV, { 0xC1 }, 0xFFFFF01Cu },
	};
	struct rig g;
	uint32_t result, args[CFM_BRIDGE_ARGS] = { 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8 };
	const struct cfm_bridge_routine *r;
	const char *m;
	unsigned i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		r = cfm_bridge_find(rows[i].library, rows[i].name);
		CHECK(rows[i].name, r != NULL && cfm_bridge_find("InterfaceLib", rows[i].name) == NULL);
		if (r == NULL)
			continue;
		rig_init(&g);
		g.f.returns = 0xFFFFF01Cu;  /* a status, or a pointer, as 32 bits */
		result = 5;
		m = r->fn(&g.env, args, &result);
		CHECK("runs the Carbon form once and answers its r3 as 32 bits, if it has one", m == NULL && g.f.call_count == 1
			&& g.f.calls[0].code == CODE_BASE + 16 * rows[i].carbon && result == rows[i].result);
		CHECK("with the arguments of the public call and the NIL context, and no register past them", memcmp(g.f.calls[0].args, rows[i].want,
			sizeof rows[i].want) == 0);
		rig_init(&g);
		g.f.hidden = rows[i].carbon;
		m = r->fn(&g.env, args, &result);
		CHECK("without the Carbon routine it is refused by name", m != NULL && strstr(m, rows[i].name) != NULL
			&& strstr(m, known[rows[i].carbon]) != NULL);
		rig_init(&g);
		g.env.tb = NULL;
		m = r->fn(&g.env, args, &result);
		CHECK("and without Carbon at all", m != NULL && strstr(m, rows[i].name) != NULL);
	}
	r = cfm_bridge_find("OTClientUtilLib", "OTExitPatchPriv");
	rig_init(&g);
	result = 5;
	CHECK("OTExitPatchPriv does nothing", r != NULL && r->fn(&g.env, args, &result) == NULL && g.f.call_count == 0 && result == 5);
}

/* IUCompString, IUCompPString, IUEqualString and IUEqualPString: the library code of the interfaces, over CarbonCore's TextOrder on the text of the
   two Pascal strings with script 0 and language 0 (GUESS IU7, IU8) */
static void test_international(void)
{
	static const char *const comp[] = { "IUCompString", "IUCompPString" }, *const equal[] = { "IUEqualString", "IUEqualPString" };
	struct rig g;
	uint32_t result, a_at = GUEST_BASE + 0x1000, b_at = GUEST_BASE + 0x1040;
	const char *m;
	unsigned i;

	for (i = 0; i < 2; i++) {
		rig_init(&g);
		g.f.mem[0x1000] = 3; memcpy(g.f.mem + 0x1001, "abc", 3);
		g.f.mem[0x1040] = 2; memcpy(g.f.mem + 0x1041, "ab", 2);
		g.f.returns = 0xFFFFFFFFu;  /* TextOrder's -1 in r3 */
		m = call(&g, comp[i], a_at, b_at, 0x30000, 0, &result);
		CHECK("a comparison asks TextOrder for the text and the lengths of the strings, with script 0 and language 0",
			m == NULL && g.f.call_count == 1 && g.f.calls[0].code == CODE_BASE + 16 * I_TEXT_ORDER
			&& g.f.calls[0].args[0] == a_at + 1 && g.f.calls[0].args[1] == b_at + 1 && g.f.calls[0].args[2] == 3
			&& g.f.calls[0].args[3] == 2 && g.f.calls[0].args[4] == 0 && g.f.calls[0].args[5] == 0 && g.f.calls[0].args[6] == 0
			&& g.f.calls[0].args[7] == 0);
		CHECK("IUCompString gives the order as a short: -1", m == NULL && result == 0xFFFFFFFFu);
		g.f.returns = 1; g.f.call_count = 0;
		call(&g, comp[i], a_at, b_at, 0, 0, &result);
		CHECK("IUCompString: 1", result == 1);
		g.f.returns = 0xABCD0000u; g.f.call_count = 0;  /* only the low half of r3 is TextOrder's answer */
		call(&g, comp[i], a_at, b_at, 0, 0, &result);
		CHECK("IUCompString: 0", result == 0);

		rig_init(&g);
		g.f.mem[0x1000] = 0; g.f.mem[0x1040] = 0;
		g.f.returns = 0;
		m = call(&g, equal[i], a_at, b_at, 0, 0, &result);
		CHECK("IUEqualString is 0 for strings that TextOrder finds equal", m == NULL && result == 0);
		g.f.returns = 1;
		m = call(&g, equal[i], a_at, b_at, 0, 0, &result);
		CHECK("IUEqualString is 1 for strings that differ, after", m == NULL && result == 1);
		g.f.returns = 0xFFFF;
		m = call(&g, equal[i], a_at, b_at, 0, 0, &result);
		CHECK("IUEqualString is 1 for strings that differ, before", m == NULL && result == 1);

		rig_init(&g);
		m = call(&g, comp[i], 0, b_at, 0, 0, &result);
		CHECK("a string that is not in guest memory is refused by name", m != NULL && strstr(m, "IUCompString") != NULL
			&& g.f.call_count == 0);
		rig_init(&g);
		g.f.hidden = I_TEXT_ORDER;
		m = call(&g, comp[i], a_at, b_at, 0, 0, &result);
		CHECK("a Carbon without TextOrder is refused by name", m != NULL && strstr(m, "TextOrder") != NULL);
	}
}

/* CloseDialog: Carbon's CloseDialog of the same dialog (DisposeDialog would free the item list the program gave NewDialog) */
static void test_close_dialog(void)
{
	struct rig g;
	uint32_t result;
	const char *m;

	rig_init(&g);
	CHECK("CloseDialog calls CloseDialog with the dialog", call(&g, "CloseDialog", 0xD1A, 0, 0, 0, &result) == NULL && one_call(&g, I_CLOSE_DIALOG, 0xD1A, 0, 0));
	rig_init(&g);
	g.f.hidden = I_CLOSE_DIALOG;
	m = call(&g, "CloseDialog", 0xD1A, 0, 0, 0, &result);
	CHECK("a Carbon without CloseDialog is refused by name", m != NULL && strstr(m, "CloseDialog") != NULL && g.f.call_count == 0);
}

/* LowMem.h and Fonts.h also list these InterfaceLib calls in CarbonLib 1.0.
   Use the same host state as test_memory_and_text (GUESS T9 and T10). */
static void test_carbonlib_accessors(void)
{
	const struct cfm_bridge_routine *name = cfm_bridge_find("CarbonLib", "LMGetCurApName");
	const struct cfm_bridge_routine *size = cfm_bridge_find("CarbonLib", "GetDefFontSize");
	const uint32_t args[CFM_BRIDGE_ARGS] = { 0 };
	struct rig g;
	uint32_t result = 0;

	rig_init(&g);
	g.f.app_name = GUEST_BASE + 64;
	CHECK("CarbonLib LMGetCurApName returns the guest address of the application name",
		name && cfm_bridge_call(&g.env, name, args, &result) == NULL && result == g.f.app_name);
	CHECK("CarbonLib GetDefFontSize returns the default size of 12",
		size && cfm_bridge_call(&g.env, size, args, &result) == NULL && result == 12);
}

/* NewGWorld: empty or inverted bounds reach Carbon as one pixel in a copy; other bounds and the other arguments go as they are */
static void test_new_gworld(void)
{
	static const struct { const char *name; int16_t in[4], out[4]; int copied; } rows[] = {
		{ "empty", { 0, 0, 0, 0 }, { 0, 0, 1, 1 }, 1 },
		{ "no height", { 5, 6, 5, 40 }, { 5, 6, 6, 7 }, 1 },
		{ "no width", { 5, 6, 40, 6 }, { 5, 6, 6, 7 }, 1 },
		{ "inverted", { 10, 20, -10, -20 }, { 10, 20, 11, 21 }, 1 },
		{ "32767 corner", { 32767, 32767, 32767, 32767 }, { 32766, 32766, 32767, 32767 }, 1 },
		{ "normal", { -4, -8, 100, 200 }, { -4, -8, 100, 200 }, 0 },
		{ "full range", { -32768, -32768, 32767, 32767 }, { -32768, -32768, 32767, 32767 }, 0 },
	};
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", "NewGWorld");
	struct rig g;
	uint32_t result;
	unsigned i, k;

	CHECK("InterfaceLib has its own NewGWorld, CarbonLib does not", r != NULL && cfm_bridge_find("CarbonLib", "NewGWorld") == NULL);
	if (r == NULL)
		return;
	for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		uint32_t args[CFM_BRIDGE_ARGS] = { 0xA0, 4, GUEST_BASE, 0xC7AB, 0xDE, 0xF1 };
		uint32_t passed = rows[i].copied ? SCRATCH_AT : GUEST_BASE;
		int ok;

		rig_init(&g);
		g.f.returns = 0xFFFFFFCEu;
		for (k = 0; k < 4; k++)
			put16(g.f.mem + 2 * k, (uint16_t)rows[i].in[k]);
		result = 0;
		ok = r->fn(&g.env, args, &result) == NULL && result == 0xFFFFFFCEu && g.f.call_count == 1
			&& g.f.calls[0].code == CODE_BASE + 16 * I_NEW_GWORLD && g.f.calls[0].args[2] == passed;
		for (k = 0; k < 6; k++)
			ok = ok && (k == 2 || g.f.calls[0].args[k] == args[k]);
		for (k = 0; k < 4; k++)
			ok = ok && (uint16_t)(fake_guest(&g.f, passed, 8)[2 * k] << 8 | fake_guest(&g.f, passed, 8)[2 * k + 1]) == (uint16_t)rows[i].out[k]
				&& (uint16_t)(g.f.mem[2 * k] << 8 | g.f.mem[2 * k + 1]) == (uint16_t)rows[i].in[k];
		CHECK(rows[i].name, ok);
	}
	{
		/* low memory and a rectangle that wraps: guest() has neither */
		static const uint32_t rejected[] = { 0x38, 0xFFFFFFFCu };

		for (i = 0; i < sizeof rejected / sizeof rejected[0]; i++) {
			uint32_t args[CFM_BRIDGE_ARGS] = { 0xA0, 4, rejected[i], 0xC7AB, 0xDE, 0xF1 };

			rig_init(&g);
			CHECK("bounds that guest() rejects go to Carbon as they are", r->fn(&g.env, args, &result) == NULL
				&& g.f.call_count == 1 && g.f.calls[0].code == CODE_BASE + 16 * I_NEW_GWORLD
				&& memcmp(g.f.calls[0].args, args, 6 * sizeof args[0]) == 0);
		}
	}
	{
		uint32_t args[CFM_BRIDGE_ARGS] = { 0xA0, 4, 0, 0xC7AB, 0xDE, 0xF1 };

		rig_init(&g);
		CHECK("NULL bounds go to Carbon as they are", r->fn(&g.env, args, &result) == NULL && g.f.call_count == 1
			&& g.f.calls[0].args[2] == 0);
	}
}

static void test_table(void)
{
	static const char *const names[] = { "PBDTAddAPPLSync", "PBDTAddIconSync", "PBDTFlushSync", "PBDTCloseDown", "GetWTitle", "UpdateDialog", "SystemTask", "SystemClick", "SystemEdit", "CloseDeskAcc", "Delay", "GetScrap", "PutScrap", "ZeroScrap", "EnableItem", "DisableItem", "CheckItem", "CountMItems", "InvalRect", "ValidRect", "GetVRefNum",
		"OpenDeskAcc", "StandardGetFile", "StandardPutFile", "GetMCInfo", "SetMCInfo", "DisposeMCInfo",
		"ApplicationZone", "LMGetApplLimit", "LMGetFinderName", "MeasureText", "SndSoundManagerVersion", "SPBVersion" };
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		CHECK(names[i], cfm_bridge_find("InterfaceLib", names[i]) != NULL
			&& cfm_bridge_find("InterfaceLib", names[i])->fn != NULL
			&& cfm_bridge_find("CarbonLib", names[i]) == NULL);
}

/* cfm_toolbox_carbon_names is what a host binds at start (cfm_native.c): it is exactly the names that the routines ask Carbon for */
/* A classic program's heap is its partition: the free memory reports start at the preferred size of its 'SIZE' resource and fall
   with what is allocated */
static long fake_allocated;

static long fake_bytes_in_use(void)
{
	return fake_allocated;
}

static void test_partition_reports(void)
{
	enum { TOTAL = GUEST_BASE + 0x100, CONTIG = GUEST_BASE + 0x104, MIB = 1024 * 1024 };
	static const char *const names[] = { "FreeMem", "MaxBlock", "MaxMem" };
	struct rig g;
	uint32_t result;
	unsigned i;

	rig_init(&g);
	g.f.returns = 20 * MIB;  /* what Carbon's Memory Manager reports */
	for (i = 0; i < 3; i++)
		CHECK(names[i], call(&g, names[i], 0, 0, 0, 0, &result) == NULL && result == 20 * MIB);
	fake_allocated = 3 * MIB;  /* in use at launch: not the program's */
	cfm_tb_set_partition(100 * MIB, fake_bytes_in_use);
	for (i = 0; i < 3; i++)
		CHECK(names[i], call(&g, names[i], 0, 0, 0, 0, &result) == NULL && result == 100 * MIB);
	put32(fake_guest(&g.f, TOTAL, 4), 20 * MIB);
	put32(fake_guest(&g.f, CONTIG, 4), 20 * MIB);
	CHECK("PurgeSpace reports the partition", call(&g, "PurgeSpace", TOTAL, CONTIG, 0, 0, &result) == NULL
		&& get32(fake_guest(&g.f, TOTAL, 4)) == 100 * MIB && get32(fake_guest(&g.f, CONTIG, 4)) == 100 * MIB);
	CHECK("CompactMem gives what is asked for", call(&g, "CompactMem", 64 * MIB, 0, 0, 0, &result) == NULL && result == 64 * MIB);
	CHECK("CompactMem gives no more than the partition", call(&g, "CompactMem", 200 * MIB, 0, 0, 0, &result) == NULL
		&& result == 100 * MIB);
	fake_allocated += 30 * MIB;
	for (i = 0; i < 3; i++)
		CHECK(names[i], call(&g, names[i], 0, 0, 0, 0, &result) == NULL && result == 70 * MIB);
	CHECK("CompactMem counts the allocations", call(&g, "CompactMem", 80 * MIB, 0, 0, 0, &result) == NULL && result == 70 * MIB);
	fake_allocated += 100 * MIB;
	CHECK("a full partition has nothing free", call(&g, "FreeMem", 0, 0, 0, 0, &result) == NULL && result == 0);
	fake_allocated = 0;
	CHECK("disposing of launch blocks adds nothing", call(&g, "FreeMem", 0, 0, 0, 0, &result) == NULL && result == 100 * MIB);
	cfm_tb_set_partition(8 * MIB, fake_bytes_in_use);
	CHECK("a smaller partition leaves Carbon's figure", call(&g, "FreeMem", 0, 0, 0, 0, &result) == NULL && result == 20 * MIB);
	fake_allocated = 5 * MIB;
	CHECK("which falls with the allocations too", call(&g, "FreeMem", 0, 0, 0, 0, &result) == NULL && result == 15 * MIB);
	cfm_tb_set_partition(0, fake_bytes_in_use);
	fake_allocated += 5 * MIB;
	CHECK("without a partition Carbon's figure stays", call(&g, "FreeMem", 0, 0, 0, 0, &result) == NULL && result == 20 * MIB);
}

static void test_carbon_names(void)
{
	unsigned i, j;

	for (i = 0; i < sizeof known / sizeof known[0]; i++) {
		for (j = 0; j < CFM_TOOLBOX_CARBON_COUNT && strcmp(known[i], cfm_toolbox_carbon_names[j]) != 0; j++)
			;
		CHECK(known[i], requested[i] && j < CFM_TOOLBOX_CARBON_COUNT);
	}
	/* Rename, SetFLock and RstFLock (cfm_classic_calls.c) run Carbon's FSpRename, FSpSetFLock and FSpRstFLock through
	   classic_tb_file_call: a host that does not bind them at start answers those three calls with "Darling's Carbon has no ..." */
	{
		static const char *const file_flag_names[] = { "FSpRename", "FSpSetFLock", "FSpRstFLock" };

		for (i = 0; i < sizeof file_flag_names / sizeof file_flag_names[0]; i++) {
			for (j = 0; j < CFM_TOOLBOX_CARBON_COUNT && strcmp(file_flag_names[i], cfm_toolbox_carbon_names[j]) != 0; j++)
				;
			CHECK(file_flag_names[i], j < CFM_TOOLBOX_CARBON_COUNT);
		}
	}
	/* LMSetDlgFont and LMSetACount (cfm_lm.c) run these two */
	{
		static const char *const low_memory_names[] = { "SetDialogFont", "ResetAlertStage" };

		for (i = 0; i < sizeof low_memory_names / sizeof low_memory_names[0]; i++) {
			for (j = 0; j < CFM_TOOLBOX_CARBON_COUNT && strcmp(low_memory_names[i], cfm_toolbox_carbon_names[j]) != 0; j++)
				;
			CHECK(low_memory_names[i], j < CFM_TOOLBOX_CARBON_COUNT);
		}
	}
	/* the names after these are the classic-only calls' (cfm_classic_calls.c, cfm_classic_files.c) and the default directory's (cfm_native.c); run_classic_tb.c checks
	   that every Carbon name the first of these ask for is in the list */
	CHECK("the list has no other name but the classic-only calls' and the default directory's and low-memory calls' (65)", CFM_TOOLBOX_CARBON_BASE_COUNT == sizeof known / sizeof known[0] + 65);
}

int main(void)
{
	test_table();
	test_international();
	test_close_dialog();
	test_new_gworld();
	test_menu_colors();
	test_windows();
	test_files();
	test_memory_and_text();
	test_carbonlib_accessors();
	test_measure_text_largest();
	test_menus();
	test_struct_results();
	test_scrap();
	test_desk_and_delay();
	test_title_dialog_control();
	test_desktop_manager();
	test_open_transport();
	test_partition_reports();
	test_carbon_names();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
