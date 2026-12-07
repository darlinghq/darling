/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Toolbox bridge routines of cfm_toolbox.c, run with a fake of Darling's Carbon: a recorder of the
   Carbon calls (which routine, which r3 to r8) and a guest memory of 512 bytes at a fixed address. */
#include "cfm_bridge.h"
#include "cfm_test.h"

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 512, MAX_CALLS = 32, SCRATCH_AT = GUEST_BASE + 256 };

/* The Carbon routines the fake knows; a name not in the list does not exist. The code address is CODE_BASE + 16 * index. */
static const char *const known[] = { "EnableMenuItem", "DisableMenuItem", "CheckMenuItem", "CountMenuItems",
	"GetWindowFromPort", "GetWindowPort", "InvalWindowRect", "ValidWindowRect", "PBGetFCBInfoSync" };
enum { CODE_BASE = 0x7000u, I_ENABLE = 0, I_DISABLE, I_CHECK, I_COUNT, I_WINDOW_OF_PORT, I_WINDOW_PORT, I_INVAL, I_VALID, I_PB_FCB };
enum { FCB_SIZE = 62, FCB_AT_IOREFNUM = 24, FCB_AT_IOFCBVREFNUM = 52 };

struct fake {
	uint8_t mem[GUEST_SIZE];
	struct { uint32_t code; uint32_t args[CFM_MM_REG_PARAMS]; } calls[MAX_CALLS];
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
};

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;

	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return f->mem + (address - GUEST_BASE);
}

static int fake_carbon(void *ctx, const char *name, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned i;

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

static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t args[CFM_MM_REG_PARAMS])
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
	return f->returns;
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

	if (n >= g->f.call_count || n >= MAX_CALLS || g->f.calls[n].code != CODE_BASE + 16 * i)
		return 0;
	a = g->f.calls[n].args;
	return a[0] == a0 && a[1] == a1 && a[2] == a2 && a[3] == 0 && a[4] == 0 && a[5] == 0;
}

/* Whether the fake saw exactly one Carbon call: to routine index i, with these r3 to r5 and nothing after */
static int one_call(const struct rig *g, unsigned i, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const uint32_t *a;
	unsigned k;

	if (g->f.call_count != 1 || g->f.calls[0].code != CODE_BASE + 16 * i)
		return 0;
	a = g->f.calls[0].args;
	for (k = 3; k < CFM_MM_REG_PARAMS; k++)
		if (a[k] != 0)
			return 0;
	return a[0] == a0 && a[1] == a1 && a[2] == a2;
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
	CHECK("StandardPutFile cancels", call(&g, "StandardPutFile", 0xF2, 0xF3, REPLY, 0, &result) == NULL
		&& all_bytes(&g, REPLY, 0, 88) && g.f.mem[REPLY - GUEST_BASE - 1] == 0xEE && g.f.mem[REPLY - GUEST_BASE + 88] == 0xEE
		&& g.f.call_count == 0);
	rig_init(&g);
	m = call(&g, "StandardGetFile", 0xF1, 2, TYPES, 0, &result);
	CHECK("a reply that is not in guest memory is refused by name", m != NULL && strstr(m, "StandardGetFile") != NULL);
	rig_init(&g);
	m = call(&g, "StandardPutFile", 0xF2, 0xF3, GUEST_BASE + GUEST_SIZE - 87, 0, &result);
	CHECK("so is one that runs past its end", m != NULL && strstr(m, "StandardPutFile") != NULL);
}

static void test_table(void)
{
	static const char *const names[] = { "EnableItem", "DisableItem", "CheckItem", "CountMItems", "InvalRect", "ValidRect", "GetVRefNum",
		"OpenDeskAcc", "StandardGetFile", "StandardPutFile" };
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		CHECK(names[i], cfm_bridge_find("InterfaceLib", names[i]) != NULL
			&& cfm_bridge_find("InterfaceLib", names[i])->fn != NULL
			&& cfm_bridge_find("CarbonLib", names[i]) == NULL);
}

int main(void)
{
	test_table();
	test_windows();
	test_files();
	test_menus();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
