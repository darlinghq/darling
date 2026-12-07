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

static void fake_init_cursor(void *ctx)
{
	((struct fake *)ctx)->cursor_calls++;
}

static uint32_t fake_port(void *ctx)
{
	((struct fake *)ctx)->source_calls++;
	return 0x00BEEF00u;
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
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	g->qd.ctx = &g->f;
	g->qd.the_port = fake_port;
	g->qd.pattern = fake_pattern;
	g->qd.arrow = fake_arrow;
	g->qd.screen_bits = fake_bits;
	g->env.ctx = &g->f;
	g->env.guest = fake_guest;
	g->env.qd = &g->qd;
	g->env.init_cursor = fake_init_cursor;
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

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void test_table(void)
{
	static const char *const names[] = { "InitGraf", "InitFonts", "InitWindows", "InitMenus", "InitDialogs",
		"InitCursor", "MaxApplZone" };
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		CHECK(names[i], cfm_bridge_find("InterfaceLib", names[i]) != NULL
			&& cfm_bridge_find("InterfaceLib", names[i])->fn != NULL);
	CHECK("InterfaceLib has routines", cfm_bridge_has_library("InterfaceLib"));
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
	static const char *const nothing[] = { "InitFonts", "InitWindows", "InitMenus", "InitDialogs", "MaxApplZone",
		"SysBeep" };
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
}

int main(void)
{
	test_table();
	test_init_graf();
	test_init_graf_failures();
	test_others();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
