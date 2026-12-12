/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode on the classic image (plan task C6): the RoutineDescriptor parser that the PowerPC side and the classic image share.
   Record layout: Multiversal MixedMode.yaml (RoutineDescriptor, RoutineRecord); our own bytes. */
#include "classic_test.h"

#include "cfm_mixedmode.h"
#include "classic_mm.h"

struct mem {
	uint8_t bytes[256];
	uint32_t base;
	uint32_t length;     /* bytes readable from base */
};

static int mem_read(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	const struct mem *m = ctx;
	uint32_t v = 0, i;

	if (addr < m->base || addr - m->base + size > m->length)
		return 0;
	for (i = 0; i < size; i++)
		v = v << 8 | m->bytes[addr - m->base + i];
	*value = v;
	return 1;
}

#define BASE 0x1000u

static void put(struct mem *m, uint32_t off, unsigned size, uint32_t v)
{
	unsigned i;

	for (i = 0; i < size; i++)
		m->bytes[off + i] = (uint8_t)(v >> 8 * (size - 1 - i));
}

/* a descriptor of n records at BASE; record i gets procInfo 0x100 + i, proc 0x2000 + 2 i, flags 0x10 + i and isa[i] */
static void make(struct mem *m, unsigned n, const uint8_t *isa)
{
	unsigned i;

	memset(m, 0, sizeof *m);
	m->base = BASE;
	m->length = 12 + 20 * n;
	put(m, 0, 2, 0xAAFE);
	put(m, 2, 1, 7);
	put(m, 10, 2, n - 1);
	for (i = 0; i < n; i++) {
		uint32_t at = 12 + 20 * i;

		put(m, at, 4, 0x100 + i);
		put(m, at + 5, 1, isa[i]);
		put(m, at + 6, 2, 0x10 + i);
		put(m, at + 8, 4, 0x2000 + 2 * i);
	}
}

static int check_parser(void)
{
	static struct mem m;
	struct cfm_rd_record r;
	const uint8_t one[] = { 0 }, two[] = { 1, 0 }, junk[] = { 5, 7 }, ppc2[] = { 1, 1 }, many[] = { 1, 1, 1, 1, 1, 1, 1, 1, 0, 0 };

	make(&m, 1, one);
	CHECK("a one-record descriptor (count 0) parses", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.proc == 0x2000 && r.proc_info == 0x100 && r.isa == 0);
	CHECK("flags are the 2 bytes at +6 of the record", r.flags == 0x10);

	put(&m, 0, 2, 0xAAFD);
	CHECK("a wrong trap word is not a descriptor", !cfm_rd_parse(mem_read, &m, BASE, 0, &r));
	put(&m, 0, 2, 0xAAFE);

	make(&m, 2, two);
	CHECK("the wanted ISA is preferred (68k)", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.isa == 0 && r.proc == 0x2002);
	CHECK("the wanted ISA is preferred (PowerPC)", cfm_rd_parse(mem_read, &m, BASE, 1, &r) && r.isa == 1 && r.proc == 0x2000);
	CHECK("flags follow the chosen record", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.flags == 0x11);

	make(&m, 2, ppc2);
	CHECK("none of the wanted ISA: the first known record", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.isa == 1 && r.proc == 0x2000);
	CHECK("two of the wanted ISA: the last", cfm_rd_parse(mem_read, &m, BASE, 1, &r) && r.proc == 0x2002);

	CHECK("cfm_rd_nth gives every record, whatever its ISA", cfm_rd_nth(mem_read, &m, BASE, 0, &r) == 1 && r.proc == 0x2000 && r.isa == 1
		&& cfm_rd_nth(mem_read, &m, BASE, 1, &r) == 1 && r.proc == 0x2002);
	CHECK("cfm_rd_nth gives 0 past the last record", cfm_rd_nth(mem_read, &m, BASE, 2, &r) == 0);
	put(&m, 0, 2, 0xAAFD);
	CHECK("cfm_rd_nth gives -1 for what is not a descriptor", cfm_rd_nth(mem_read, &m, BASE, 0, &r) == -1);
	put(&m, 0, 2, 0xAAFE);
	m.length = 12 + 20 + 4;
	CHECK("cfm_rd_nth gives -1 for a record that cannot be read, and still 1 for the one before", cfm_rd_nth(mem_read, &m, BASE, 1, &r) == -1
		&& cfm_rd_nth(mem_read, &m, BASE, 0, &r) == 1);
	m.length = 12 + 20 * 2;

	make(&m, 2, junk);
	CHECK("a record of an unknown ISA is skipped, and none known is refused", !cfm_rd_parse(mem_read, &m, BASE, 0, &r));
	put(&m, 12 + 20 + 5, 1, 1);
	CHECK("a known record after an unknown one is found, whatever is wanted", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.isa == 1 && r.proc == 0x2002);

	make(&m, 2, two);
	m.length = 12 + 20 + 4;
	CHECK("a record that cannot be read fails the whole parse", !cfm_rd_parse(mem_read, &m, BASE, 0, &r));
	m.length = 11;
	CHECK("a header that cannot be read fails", !cfm_rd_parse(mem_read, &m, BASE, 0, &r));
	CHECK("an address that cannot be read fails", !cfm_rd_parse(mem_read, &m, BASE + 0x100, 0, &r));

	make(&m, 10, many);
	CHECK("records past the eighth are not looked at", cfm_rd_parse(mem_read, &m, BASE, 0, &r) && r.isa == 1);

	return 0;
}

/* The resolver (classic_mm.h). One flat guest memory of 0x8000 bytes, the descriptor at DESC, the world of a prepared CFM-68K fragment at
   WORLD (A5 = WORLD_A5), a second world at WORLD2 (A5 = WORLD2_A5), classic code at CODE. */
enum {
	DESC = 0x1000, WORLD = 0x4000, WORLD_LEN = 0x400, WORLD_A5 = 0x4300, WORLD2 = 0x5000, WORLD2_A5 = 0x5010,
	CODE = 0x6000,
	VEC4 = WORLD + 0x10, VEC2 = WORLD + 0x22, VEC_REWRITTEN = WORLD + 0x30, VEC_HALF = WORLD + 0x40, VEC_ODD = WORLD + 0x51,
	VEC_OTHER = WORLD2 + 0x10, VEC_END = WORLD2 + 0xF8, VEC_CUT = WORLD2 + 0xFC, MEM = 0x8000,
};

#define TRAP_ADDRESS 0xE0000000u
static uint8_t g[MEM];

static int g_read(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	uint32_t v = 0, i;

	(void)ctx;
	if (addr > MEM - size)
		return 0;
	for (i = 0; i < size; i++)
		v = v << 8 | g[addr + i];
	*value = v;
	return 1;
}

static void gput(uint32_t at, unsigned size, uint32_t v)
{
	unsigned i;

	for (i = 0; i < size; i++)
		g[at + i] = (uint8_t)(v >> 8 * (size - 1 - i));
}

/* the descriptor at DESC: n records of the given ISAs and procDescriptors */
static void desc(unsigned n, const uint8_t *isa, const uint32_t *proc)
{
	unsigned i;

	memset(g + DESC, 0, 12 + 20 * 8);
	gput(DESC, 2, 0xAAFE);
	gput(DESC + 2, 1, 7);
	gput(DESC + 10, 2, n - 1);
	for (i = 0; i < n; i++) {
		gput(DESC + 12 + 20 * i + 5, 1, isa[i]);
		gput(DESC + 12 + 20 * i + 8, 4, proc[i]);
	}
}

static enum classic_mm_status resolve_one(uint8_t isa, uint32_t proc, struct classic_mm_target *t)
{
	desc(1, &isa, &proc);
	return classic_mm_resolve(g_read, NULL, DESC, t);
}

static void vector(uint32_t at, uint32_t code, uint32_t a5)
{
	gput(at, 4, code);
	gput(at + 4, 4, a5);
}

static int is_plain(const struct classic_mm_target *t, uint32_t pc)
{
	return t->pc == pc && t->a1 == 0 && t->cframe == 0;
}

static void check_resolve(void)
{
	struct classic_mm_target t, keep = { 1, 2, 3 };
	const uint8_t both[] = { 1, 0 }, two68[] = { 0, 0 }, ppc2[] = { 1, 1 };
	const uint32_t two[] = { 0x7000, CODE };
	uint32_t i;

	CHECK("a world of length 0 is refused", !classic_mm_register_world(WORLD, 0, WORLD_A5));
	CHECK("a world that wraps past 4 GiB is refused", !classic_mm_register_world(0xFFFFFF00u, 0x200, 0));
	CHECK("a world is registered", classic_mm_register_world(WORLD, WORLD_LEN, WORLD_A5));
	CHECK("one that overlaps it is refused", !classic_mm_register_world(WORLD + 0x100, 0x100, 1) && !classic_mm_register_world(WORLD - 0x10, 0x20, 1));
	CHECK("a second world is registered", classic_mm_register_world(WORLD2, 0x100, WORLD2_A5));

	vector(VEC4, CODE, WORLD_A5);
	vector(VEC2, CODE + 2, WORLD_A5);
	vector(VEC_REWRITTEN, 0x3456, WORLD_A5);
	vector(VEC_HALF, CODE, 0xDEAD);
	vector(VEC_ODD, CODE, WORLD_A5);
	vector(VEC_OTHER, CODE, WORLD_A5);

	t = keep;
	CHECK("a 4-aligned vector of a registered world is a vector", resolve_one(0, VEC4, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	CHECK("a vector at an address that is only 2-aligned is a vector", resolve_one(0, VEC2, &t) == CLASSIC_MM_OK
		&& t.pc == CODE + 2 && t.a1 == VEC2 + 4 && t.cframe == 1);
	CHECK("a vector whose code word was rewritten is still a vector", resolve_one(0, VEC_REWRITTEN, &t) == CLASSIC_MM_OK
		&& t.pc == 0x3456 && t.a1 == VEC_REWRITTEN + 4 && t.cframe == 1);
	t = keep;
	CHECK("an odd address in a world is code", resolve_one(0, VEC_ODD, &t) == CLASSIC_MM_OK && is_plain(&t, VEC_ODD));
	CHECK("an address outside every world is code", resolve_one(0, CODE, &t) == CLASSIC_MM_OK && is_plain(&t, CODE));
	CHECK("so is a trap address", resolve_one(0, TRAP_ADDRESS, &t) == CLASSIC_MM_OK && is_plain(&t, TRAP_ADDRESS));
	CHECK("the end of a world is outside it", resolve_one(0, WORLD + WORLD_LEN, &t) == CLASSIC_MM_OK && is_plain(&t, WORLD + WORLD_LEN));

	t = keep;
	CHECK("a vector whose second long is not the world's A5 is refused", resolve_one(0, VEC_HALF, &t) == CLASSIC_MM_ERR_HALF_PREPARED
		&& memcmp(&t, &keep, sizeof t) == 0);
	CHECK("the A5 is that of the world the vector is in, not of another", resolve_one(0, VEC_OTHER, &t) == CLASSIC_MM_ERR_HALF_PREPARED);
	vector(VEC_END, CODE, WORLD2_A5);
	CHECK("a vector that ends exactly at the end of its world is a vector", resolve_one(0, VEC_END, &t) == CLASSIC_MM_OK && t.cframe == 1);
	gput(VEC_CUT, 4, CODE);
	gput(WORLD2 + 0x100, 4, WORLD2_A5);
	CHECK("a vector whose A5 long lies just past the end of its world is refused", resolve_one(0, VEC_CUT, &t) == CLASSIC_MM_ERR_HALF_PREPARED);

	desc(1, (const uint8_t[]){ 1 }, (const uint32_t[]){ VEC4 });
	t = keep;
	CHECK("a record with only a PowerPC ISA is refused for a 68k caller, *out left alone", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_POWERPC && memcmp(&t, &keep, sizeof t) == 0);
	desc(2, both, two);
	CHECK("a PowerPC and a 68k record: the 68k one", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_OK && is_plain(&t, CODE));
	desc(2, two68, two);
	t = keep;
	CHECK("two classic 68k records are refused (selector-dispatched form)", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_AMBIGUOUS
		&& memcmp(&t, &keep, sizeof t) == 0);
	desc(2, two68, (const uint32_t[]){ VEC4, CODE });
	CHECK("a fat resource (CFM-68K vector, classic code): the vector", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	desc(2, two68, (const uint32_t[]){ CODE, VEC2 });
	CHECK("the same in the other order", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_OK && t.pc == CODE + 2 && t.a1 == VEC2 + 4 && t.cframe == 1);
	desc(2, two68, (const uint32_t[]){ VEC4, VEC2 });
	t = keep;
	CHECK("two vectors are refused", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_AMBIGUOUS && memcmp(&t, &keep, sizeof t) == 0);
	desc(2, two68, (const uint32_t[]){ VEC4, VEC_HALF });
	CHECK("a half-prepared vector among two records is refused as such", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_HALF_PREPARED);
	desc(3, (const uint8_t[]){ 1, 0, 0 }, (const uint32_t[]){ VEC4, VEC4, CODE });
	CHECK("a PowerPC record beside a fat pair does not count", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_OK && t.cframe == 1 && t.a1 == VEC4 + 4);
	desc(2, ppc2, two);
	CHECK("two PowerPC records are refused as PowerPC, not ambiguous", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_POWERPC);
	desc(1, (const uint8_t[]){ 9 }, two);
	CHECK("a record of an unknown ISA only is not a descriptor", classic_mm_resolve(g_read, NULL, DESC, &t) == CLASSIC_MM_ERR_RECORD);
	gput(MEM - 4, 2, 0xAAFE);
	CHECK("a descriptor cut off by the end of memory is refused", classic_mm_resolve(g_read, NULL, MEM - 4, &t) == CLASSIC_MM_ERR_RECORD);

	gput(CODE, 2, 0x4E75);
	CHECK("a bare 68k pointer is code", classic_mm_resolve(g_read, NULL, CODE, &t) == CLASSIC_MM_OK && is_plain(&t, CODE));
	CHECK("a bare pointer to unreadable memory is still code (the engine faults on it)", classic_mm_resolve(g_read, NULL, TRAP_ADDRESS, &t) == CLASSIC_MM_OK
		&& is_plain(&t, TRAP_ADDRESS));

	CHECK("every refusal has a message", classic_mm_message(CLASSIC_MM_ERR_RECORD)[0] && classic_mm_message(CLASSIC_MM_ERR_POWERPC)[0]
		&& classic_mm_message(CLASSIC_MM_ERR_AMBIGUOUS)[0] && classic_mm_message(CLASSIC_MM_ERR_HALF_PREPARED)[0]);

	for (i = 2; i < CLASSIC_MM_MAX_WORLDS; i++)
		CHECK("the table fills", classic_mm_register_world(0x10000 + i * 0x100, 0x100, 0));
	CHECK("a vector that cannot be read is refused", resolve_one(0, 0x10200, &t) == CLASSIC_MM_ERR_HALF_PREPARED);
	CHECK("a world past the table is refused", !classic_mm_register_world(0x20000, 0x100, 0));
}

int main(void)
{
	check_parser();
	check_resolve();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
