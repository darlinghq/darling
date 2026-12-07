/* SPDX-License-Identifier: GPL-3.0-only */
/* InitGraf's fill of the QuickDraw globals (cfm_qd.c) against a fake source. The expected offsets are written out
   here from Inside Macintosh: Imaging With QuickDraw, chapter 2, "InitGraf" and Table 2-1, as distances below
   thePort, not taken from cfm_qd.h. */
#include "cfm_qd.h"
#include "cfm_test.h"

enum { GUARD = 8, GUARD_BYTE = 0xEE, BELOW = 126 };

struct fake {
	uint32_t port;
	unsigned calls[5], arrow_calls, bits_calls, port_calls;
};

static uint32_t fake_port(void *ctx)
{
	struct fake *f = ctx;

	f->port_calls++;
	return f->port;
}

/* every pattern, the cursor and the bit map get a fill of their own, so that a swap shows */
static void fake_fill(uint8_t *out, size_t n, unsigned seed)
{
	size_t i;

	for (i = 0; i < n; i++)
		out[i] = (uint8_t)(seed * 16 + i);
}

static void fake_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	struct fake *f = ctx;

	f->calls[which]++;
	fake_fill(out, CFM_QD_PATTERN_SIZE, 1 + (unsigned)which);
}

static void fake_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	struct fake *f = ctx;

	f->arrow_calls++;
	fake_fill(out, CFM_QD_CURSOR_SIZE, 7);
}

static void fake_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	struct fake *f = ctx;

	f->bits_calls++;
	fake_fill(out, CFM_QD_BITMAP_SIZE, 9);
}

static int matches(const uint8_t *p, size_t n, unsigned seed)
{
	uint8_t want[CFM_QD_CURSOR_SIZE];

	fake_fill(want, n, seed);
	return memcmp(p, want, n) == 0;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* guard bytes, the block, guard bytes; thePort is the pointer InitGraf is given */
struct rig {
	uint8_t mem[GUARD + BELOW + 4 + GUARD];
	struct fake f;
	struct cfm_qd_source src;
};

static void run(struct rig *g, uint32_t port)
{
	memset(g, 0, sizeof *g);
	memset(g->mem, GUARD_BYTE, sizeof g->mem);
	g->f.port = port;
	g->src.ctx = &g->f;
	g->src.the_port = fake_port;
	g->src.pattern = fake_pattern;
	g->src.arrow = fake_arrow;
	g->src.screen_bits = fake_bits;
	cfm_qd_init(g->mem + GUARD, &g->src);
}

static int guards_intact(const struct rig *g)
{
	size_t i;

	for (i = 0; i < GUARD; i++)
		if (g->mem[i] != GUARD_BYTE || g->mem[sizeof g->mem - 1 - i] != GUARD_BYTE)
			return 0;
	return 1;
}

static void test_layout(void)
{
	struct rig g;
	const uint8_t *the_port;

	run(&g, 0x00ABCDEFu);
	the_port = g.mem + GUARD + BELOW;
	CHECK("a Pattern is 8 bytes, a Cursor 68 and a BitMap 14", CFM_QD_PATTERN_SIZE == 8 && CFM_QD_CURSOR_SIZE == 68
		&& CFM_QD_BITMAP_SIZE == 14);
	CHECK("the block is 130 bytes: 126 below thePort and the 4 of thePort", CFM_QD_SPAN == 130
		&& CFM_QD_BELOW_THEPORT == 126);
	CHECK("nothing is written outside it", guards_intact(&g));
	CHECK("thePort is at the pointer InitGraf gets", be32(the_port) == 0x00ABCDEFu);
	CHECK("white is 8 below", matches(the_port - 8, 8, 1));
	CHECK("black is 16 below", matches(the_port - 16, 8, 2));
	CHECK("gray is 24 below", matches(the_port - 24, 8, 3));
	CHECK("ltGray is 32 below", matches(the_port - 32, 8, 4));
	CHECK("dkGray is 40 below", matches(the_port - 40, 8, 5));
	CHECK("arrow is 108 below (68 bytes under dkGray)", matches(the_port - 108, 68, 7));
	CHECK("screenBits is 122 below (14 bytes under arrow)", matches(the_port - 122, 14, 9));
	CHECK("randSeed is 126 below and is 1 (Table 2-1)", be32(the_port - 126) == 1);
	CHECK("each source is asked once, patterns by name", g.f.calls[CFM_QD_WHITE] == 1 && g.f.calls[CFM_QD_BLACK] == 1
		&& g.f.calls[CFM_QD_GRAY] == 1 && g.f.calls[CFM_QD_LTGRAY] == 1 && g.f.calls[CFM_QD_DKGRAY] == 1
		&& g.f.arrow_calls == 1 && g.f.bits_calls == 1 && g.f.port_calls == 1);
}

static void test_nil_port(void)
{
	struct rig g;

	run(&g, 0);
	CHECK("thePort is NIL when no port exists (Table 2-1)", be32(g.mem + GUARD + BELOW) == 0);
	CHECK("and the guards are intact", guards_intact(&g));
}

int main(void)
{
	test_layout();
	test_nil_port();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
