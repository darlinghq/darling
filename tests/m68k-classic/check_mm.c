/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode on the classic image (plan task C6): the RoutineDescriptor parser that the PowerPC side and the classic image share.
   Record layout: Multiversal MixedMode.yaml (RoutineDescriptor, RoutineRecord); our own bytes. */
#include "classic_test.h"

#include "cfm_mixedmode.h"
#include "classic_callable.h"
#include "classic_glue.h"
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
	return classic_mm_resolve(g_read, NULL, 0, DESC, t);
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
	CHECK("a world is unregistered by its start, and a start nobody registered is refused", classic_mm_unregister_world(WORLD2) == 1
		&& classic_mm_unregister_world(WORLD2) == 0 && classic_mm_unregister_world(WORLD + 4) == 0);
	CHECK("its range is free again, and the same world registers again", classic_mm_register_world(WORLD2, 0x100, WORLD2_A5));

	vector(VEC4, CODE, WORLD_A5);
	vector(VEC2, CODE + 2, WORLD_A5);
	vector(VEC_REWRITTEN, 0x3456, WORLD_A5);
	vector(VEC_HALF, CODE, 0xDEAD);
	vector(VEC_ODD, CODE, WORLD_A5);
	vector(VEC_OTHER, CODE, WORLD_A5);

	t = keep;
	CHECK("a 4-aligned vector of a registered world is a vector", resolve_one(0, VEC4, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	CHECK("a descriptor says so, whatever its procInfo", resolve_one(0, VEC4, &t) == CLASSIC_MM_OK && t.is_descriptor == 1);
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
	gput(DESC + 12, 4, 0x1E1);
	CHECK("a record with only a PowerPC ISA is a PowerPC routine for a 68k caller: pc the transition vector, its procInfo, no A1 and no C frame",
		classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && t.powerpc == 1 && t.is_descriptor == 1 && t.pc == VEC4
		&& t.proc_info == 0x1E1 && t.a1 == 0 && t.cframe == 0);
	desc(1, (const uint8_t[]){ 1 }, (const uint32_t[]){ 0x80001000u });
	CHECK("a PowerPC record's transition vector is a 32-bit address: the 24-bit mask does not touch it",
		classic_mm_resolve(g_read, NULL, 0x00FFFFFFu, DESC, &t) == CLASSIC_MM_OK && t.powerpc == 1 && t.pc == 0x80001000u);
	desc(1, (const uint8_t[]){ 1 }, (const uint32_t[]){ 0x40 });
	gput(DESC + 12 + CFM_RD_RECORD_FLAGS, 2, CFM_RD_FLAG_PROC_IS_RELATIVE);
	CHECK("a relative PowerPC procDescriptor is an offset from the descriptor", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& t.powerpc == 1 && t.pc == DESC + 0x40);
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ CODE });
	CHECK("a 68k record is not a PowerPC routine", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && t.powerpc == 0);
	CHECK("nor is a bare pointer", classic_mm_resolve(g_read, NULL, 0, CODE, &t) == CLASSIC_MM_OK && t.powerpc == 0 && t.is_descriptor == 0);
	desc(2, both, two);
	CHECK("a PowerPC and a 68k record: the 68k one", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && is_plain(&t, CODE) && t.powerpc == 0);
	desc(2, two68, two);
	t = keep;
	CHECK("two classic 68k records are refused (selector-dispatched form)", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_ERR_AMBIGUOUS
		&& memcmp(&t, &keep, sizeof t) == 0);
	desc(2, two68, (const uint32_t[]){ VEC4, CODE });
	CHECK("a fat resource (CFM-68K vector, classic code): the vector", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	gput(DESC + 12, 4, 0x111);
	gput(DESC + 12 + 20, 4, 0x222);
	CHECK("the target carries the procInfo of the vector's record, not the other 68k record's", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& t.proc_info == 0x111);
	desc(2, two68, (const uint32_t[]){ CODE, VEC2 });
	CHECK("the same in the other order", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && t.pc == CODE + 2 && t.a1 == VEC2 + 4 && t.cframe == 1);
	desc(2, two68, (const uint32_t[]){ VEC4, VEC2 });
	t = keep;
	CHECK("two vectors are refused", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_ERR_AMBIGUOUS && memcmp(&t, &keep, sizeof t) == 0);
	desc(2, two68, (const uint32_t[]){ VEC4, VEC_HALF });
	CHECK("a half-prepared vector among two records is refused as such", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_ERR_HALF_PREPARED);
	desc(3, (const uint8_t[]){ 1, 0, 0 }, (const uint32_t[]){ VEC4, VEC4, CODE });
	CHECK("a PowerPC record beside a fat pair does not count", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && t.cframe == 1 && t.a1 == VEC4 + 4);
	desc(2, ppc2, two);
	t = keep;
	CHECK("two PowerPC records and no 68k one are refused (selector-dispatched form), *out left alone",
		classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_ERR_POWERPC && memcmp(&t, &keep, sizeof t) == 0);
	desc(1, (const uint8_t[]){ 9 }, two);
	CHECK("a record of an unknown ISA only is not a descriptor", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_ERR_RECORD);
	gput(MEM - 4, 2, 0xAAFE);
	CHECK("a descriptor cut off by the end of memory is refused", classic_mm_resolve(g_read, NULL, 0, MEM - 4, &t) == CLASSIC_MM_ERR_RECORD);

	gput(CODE, 2, 0x4E75);
	CHECK("a bare 68k pointer is code, not a descriptor", classic_mm_resolve(g_read, NULL, 0, CODE, &t) == CLASSIC_MM_OK && is_plain(&t, CODE)
		&& t.is_descriptor == 0);
	CHECK("a bare pointer to unreadable memory is still code (the engine faults on it)", classic_mm_resolve(g_read, NULL, 0, TRAP_ADDRESS, &t) == CLASSIC_MM_OK
		&& is_plain(&t, TRAP_ADDRESS));

	/* a 24-bit program's pointer may carry Memory Manager flag bits in its high byte: the procDescriptor is looked up through the mask */
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ VEC4 | 0x80000000u });
	t = keep;
	CHECK("a flagged vector address is a vector through the 24-bit mask", classic_mm_resolve(g_read, NULL, 0x00FFFFFFu, DESC, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	CHECK("and, without the mask, plain code at the flagged address", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& is_plain(&t, VEC4 | 0x80000000u));

	/* kProcDescriptorIsRelative (routineFlags 0x01): procDescriptor is an offset from the descriptor, so the same record resolves as code or as a vector */
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ VEC4 - DESC });
	gput(DESC + 12 + CFM_RD_RECORD_FLAGS, 2, CFM_RD_FLAG_PROC_IS_RELATIVE);
	t = keep;
	CHECK("a relative procDescriptor that lands on a registered vector is that vector", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ CODE + 0x20 - DESC });
	gput(DESC + 12 + CFM_RD_RECORD_FLAGS, 2, CFM_RD_FLAG_PROC_IS_RELATIVE);
	CHECK("a relative procDescriptor that lands on other memory is classic code there", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& is_plain(&t, CODE + 0x20));
	/* a fat descriptor (RT 7-5, 7-6): the CFM-68K record is the second and is the relative one, the first is classic code at an absolute address */
	desc(2, (const uint8_t[]){ 0, 0 }, (const uint32_t[]){ CODE, VEC4 - DESC });
	gput(DESC + 12 + CFM_RD_RECORD + CFM_RD_RECORD_FLAGS, 2, CFM_RD_FLAG_PROC_IS_RELATIVE);
	t = keep;
	CHECK("a relative CFM-68K record that is not the first of a fat descriptor is the vector", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& t.pc == CODE && t.a1 == VEC4 + 4 && t.cframe == 1);
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ 0x40 });
	gput(DESC + 12 + CFM_RD_RECORD_FLAGS, 2, 0x04);
	CHECK("without the flag (kUseNativeISA only) an offset is an absolute address", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK
		&& is_plain(&t, 0x40));
	gput(DESC + 12 + CFM_RD_RECORD_FLAGS, 2, 0x05);
	CHECK("with the flag among others it is relative", classic_mm_resolve(g_read, NULL, 0, DESC, &t) == CLASSIC_MM_OK && is_plain(&t, DESC + 0x40));
	desc(1, (const uint8_t[]){ 0 }, (const uint32_t[]){ VEC_HALF | 0x80000000u });
	CHECK("a flagged half-prepared vector is refused through the mask", classic_mm_resolve(g_read, NULL, 0x00FFFFFFu, DESC, &t) == CLASSIC_MM_ERR_HALF_PREPARED);

	CHECK("every refusal has a message", classic_mm_message(CLASSIC_MM_ERR_RECORD)[0] && classic_mm_message(CLASSIC_MM_ERR_POWERPC)[0]
		&& classic_mm_message(CLASSIC_MM_ERR_AMBIGUOUS)[0] && classic_mm_message(CLASSIC_MM_ERR_HALF_PREPARED)[0]
		&& classic_mm_message(CLASSIC_MM_ERR_SELECTOR)[0]);

	for (i = 2; i < CLASSIC_MM_MAX_WORLDS; i++)
		CHECK("the table fills", classic_mm_register_world(0x10000 + i * 0x100, 0x100, 0));
	CHECK("a vector that cannot be read is refused", resolve_one(0, 0x10200, &t) == CLASSIC_MM_ERR_HALF_PREPARED);
	CHECK("a world past the table is refused", !classic_mm_register_world(0x20000, 0x100, 0));
	/* the registry is process-wide: leave it empty for the checks that follow */
	for (i = 2; i < CLASSIC_MM_MAX_WORLDS; i++)
		classic_mm_unregister_world(0x10000 + i * 0x100);
	CHECK("the worlds of these checks are unregistered", classic_mm_unregister_world(WORLD) == 1 && classic_mm_unregister_world(WORLD2) == 1);
}

/* The caller's arguments by the record's procInfo (classic_mm_collect_args): sp is the address of the return address that the JSR pushed.
   A Pascal frame is, up from sp: the return address, the parameters last to first (a byte in the first byte of a 2-byte slot), the result space. */
enum { STK = 0x7000 };

static void check_collect(void)
{
	struct classic_mm_args a;
	/* conv | result << 4 | param i << (6 + 2 i); sizes 1 byte, 2 word, 3 long */
	const uint32_t pascal2 = 0x2A0, pascal_bl = 0x370, c2 = 0x3A1, pascal_none = 0x0, reg = 0x2, bad = 0x9;

	memset(g + STK, 0xEE, 64);
	gput(STK + 4, 2, 0x1111);   /* the last parameter */
	gput(STK + 6, 2, 0x2222);   /* the first */
	gput(STK + 8, 2, 0x7777);   /* the result space */
	CHECK("Pascal: two word parameters and a word result", classic_mm_collect_args(g_read, NULL, STK, pascal2, &a) == CLASSIC_MM_OK
		&& a.count == 2 && a.args[0] == 0x2222 && a.args[1] == 0x1111 && a.result_size == 2 && a.result_at == STK + 8 && a.pop == 4 && a.pascal == 1);

	memset(g + STK, 0xEE, 64);
	gput(STK + 4, 4, 0x89ABCDEF);   /* the second parameter, a long */
	g[STK + 8] = 0x5A;              /* the first, a byte, in the first byte of its word */
	CHECK("Pascal: a byte and a long, long result: the byte's slot is 2 bytes", classic_mm_collect_args(g_read, NULL, STK, pascal_bl, &a) == CLASSIC_MM_OK
		&& a.args[0] == 0x5A && a.args[1] == 0x89ABCDEF && a.result_size == 4 && a.result_at == STK + 10 && a.pop == 6);

	CHECK("Pascal with nothing: no result slot, nothing to pop", classic_mm_collect_args(g_read, NULL, STK, pascal_none, &a) == CLASSIC_MM_OK
		&& a.count == 0 && a.result_size == 0 && a.result_at == 0 && a.pop == 0 && a.pascal == 1);

	memset(g + STK, 0xEE, 64);
	gput(STK + 4, 4, 0xFFFF1234);   /* the first parameter: a long holding a word */
	gput(STK + 8, 4, 0x00000007);
	CHECK("C: longs, first parameter nearest, narrowed to the size, the result in D0, the caller pops", classic_mm_collect_args(g_read, NULL, STK, c2, &a) == CLASSIC_MM_OK
		&& a.count == 2 && a.args[0] == 0x1234 && a.args[1] == 7 && a.result_size == 2 && a.result_at == 0 && a.pop == 0 && a.pascal == 0);

	CHECK("a register-based procInfo is refused", classic_mm_collect_args(g_read, NULL, STK, reg, &a) == CLASSIC_MM_ERR_PROCINFO);
	CHECK("so is a convention that does not exist", classic_mm_collect_args(g_read, NULL, STK, bad, &a) == CLASSIC_MM_ERR_PROCINFO);
	CHECK("a stack that cannot be read is refused", classic_mm_collect_args(g_read, NULL, MEM - 6, pascal2, &a) == CLASSIC_MM_ERR_STACK
		&& classic_mm_collect_args(g_read, NULL, TRAP_ADDRESS, c2, &a) == CLASSIC_MM_ERR_STACK);
	CHECK("a Pascal result space that cannot be read is not read", classic_mm_collect_args(g_read, NULL, MEM - 8, pascal2, &a) == CLASSIC_MM_OK);
}

/* The reader that classic_mm_collect_args and cfm_mm68k.c's call_powerpc share, against the loops call_powerpc had before it (copied here
   as they were, with its read as the callback; call_powerpc cannot run on this host): the same words and the same bytes popped, on a
   frame of known bytes, for every stack convention and every size of parameter, and the same refusal when a read fails. */
static int old_read(const struct cfm_procinfo *info, struct mem *m, uint32_t args_at, uint32_t *words, uint32_t *popped)
{
	uint32_t off = 0, v = 0;
	unsigned i;

	*popped = 0;
	if (info->convention == CFM_CONV_PASCAL) {
		uint32_t total = 0;

		for (i = 0; i < info->count; i++)
			total += info->size[i] <= 2 ? 2 : 4;
		off = total;
		for (i = 0; i < info->count; i++) {
			unsigned slot = info->size[i] <= 2 ? 2 : 4;

			off -= slot;
			if (info->size[i] == 1 ? !mem_read(m, args_at + off + 0, 1, &v) : !mem_read(m, args_at + off, slot, &v))
				return 0;
			words[i] = v;
		}
		*popped = total;
	} else {
		for (i = 0; i < info->count; i++) {
			if (!mem_read(m, args_at + 4 * i, 4, &v))
				return 0;
			words[i] = info->size[i] == 1 ? v & 0xFFu : info->size[i] == 2 ? v & 0xFFFFu : v;
		}
	}
	return 1;
}

static void check_shared_reader(void)
{
	static const uint32_t infos[] = { 0x0, 0x2A0, 0x150, 0x3F0, 0x0A50, 0x1, 0x3F1, 0x151, 0x5, 0x2A5, 0xFD0, 0x000, 0x0D50, 0x1F90 };
	struct mem m;
	unsigned k, i, same = 0;
	int ok = 1;

	memset(&m, 0, sizeof m);
	for (i = 0; i < 64; i++)
		m.bytes[i] = (uint8_t)(0x11 + 0x37 * i);
	m.base = BASE;
	for (k = 0; k < sizeof infos / sizeof infos[0]; k++) {
		struct cfm_procinfo info;
		uint32_t w1[CFM_MM_MAX_PARAMS] = { 0 }, w2[CFM_MM_MAX_PARAMS] = { 0 }, p1 = 99, p2 = 99;
		int r1, r2;

		if (cfm_procinfo_decode(infos[k], &info) != CFM_MM_OK || info.convention == CFM_CONV_REGISTER)
			continue;
		same++;
		m.length = 64;
		r1 = old_read(&info, &m, BASE + 4, w1, &p1);
		r2 = cfm_mm_read_stack_args(mem_read, &m, BASE + 4, &info, w2, &p2);
		ok = ok && r1 == 1 && r2 == 1 && p1 == p2 && memcmp(w1, w2, info.count * sizeof w1[0]) == 0;
		if (info.count > 0) {   /* the last parameter's bytes cut off: both refuse */
			m.length = 4 + 4 * info.count - 1;
			ok = ok && old_read(&info, &m, BASE + 4, w1, &p1) == cfm_mm_read_stack_args(mem_read, &m, BASE + 4, &info, w2, &p2);
		}
	}
	CHECK("the shared stack reader reads the frames as call_powerpc's loops did, and refuses alike when cut off", ok && same >= 8);
}

/* the import calls: the frames the three routines are called with, and the descriptor NewRoutineDescriptor makes */
struct pool_mem {
	struct mem *m;
	uint32_t next;
	unsigned calls;
	int fail;
};

static int pool_alloc(void *ctx, uint32_t size, uint8_t **host, uint32_t *guest)
{
	struct pool_mem *p = ctx;

	p->calls++;
	if (p->fail)
		return 0;
	*host = p->m->bytes + p->next;
	*guest = BASE + p->next;
	p->next += size;
	return 1;
}

static void check_imports(void)
{
	static struct mem m;
	struct classic_mm_import_call c;
	struct classic_mm_pool pool;
	struct pool_mem pm = { &m, 0, 0, 0 };
	struct classic_mm_mem mem = { &pm, pool_alloc };
	struct classic_mm_target t;
	struct cfm_rd_record r;
	struct cfm_procinfo pi;
	uint32_t upp, upp2;
	enum classic_mm_status st;

	CHECK("the table is the four of InterfaceLib, the 30 of AppearanceLib and the 11 of NavigationLib", CLASSIC_MM_IMPORT_COUNT == 45 && CLASSIC_MM_APPEARANCE_FIRST == 4
		&& CLASSIC_MM_NAVIGATION_FIRST == 34 && CLASSIC_MM_NAVIGATION_COUNT == 11);
	CHECK("an Appearance import is found in AppearanceLib and nowhere else, and the others are not there",
		classic_mm_import_find("AppearanceLib", "RegisterAppearanceClient") >= CLASSIC_MM_APPEARANCE_FIRST
		&& classic_mm_import_find("AppearanceLib", "UnregisterAppearanceClient") >= CLASSIC_MM_APPEARANCE_FIRST
		&& classic_mm_import_find("InterfaceLib", "RegisterAppearanceClient") == -1
		&& classic_mm_import_find("InterfaceLib", "SetThemeWindowBackground") == -1
		&& classic_mm_import_find("AppearanceLib", "NewGestalt") == -1
		&& classic_mm_import_find("AppearanceLib", "GetThemeMetric") == -1
		&& classic_mm_import_find("AppearanceLib", "GetThemeTextColor") == -1
		&& classic_mm_import_find_symbol("SetThemeWindowBackground") == classic_mm_import_find("AppearanceLib", "SetThemeWindowBackground")
		&& classic_mm_import_find_symbol("NewGestalt") == CLASSIC_MM_NEW_GESTALT && classic_mm_import_find_symbol("GetThemeMetric") == -1
		&& strcmp(classic_mm_import_name((enum classic_mm_import)classic_mm_import_find("AppearanceLib", "SetThemeWindowBackground")),
			"SetThemeWindowBackground") == 0);
	CHECK("one past the last import, and -1, are not imports (no name)", classic_mm_import_name((enum classic_mm_import)CLASSIC_MM_IMPORT_COUNT)[0] == 0
		&& classic_mm_import_name((enum classic_mm_import)-1)[0] == 0);
	CHECK("the four imports are found by name in InterfaceLib only", classic_mm_import_find("InterfaceLib", "NewRoutineDescriptor") == CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR
		&& classic_mm_import_find("InterfaceLib", "DisposeRoutineDescriptor") == CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR
		&& classic_mm_import_find("InterfaceLib", "CallUniversalProc") == CLASSIC_MM_CALL_UNIVERSAL_PROC
		&& classic_mm_import_find("InterfaceLib", "NewGestalt") == CLASSIC_MM_NEW_GESTALT
		&& classic_mm_import_find("CarbonLib", "CallUniversalProc") == -1 && classic_mm_import_find("CarbonLib", "NewGestalt") == -1
		&& classic_mm_import_find("InterfaceLib", "Gestalt") == -1
		&& strcmp(classic_mm_import_name(CLASSIC_MM_NEW_GESTALT), "NewGestalt") == 0);

	/* New: return address, then isa (an unsigned char: a word, the value in its low byte), procInfo, proc, and the result space above them:
	   the Pascal frame, the first parameter farthest */
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	put(&m, 0, 4, 0xDEAD0001);
	put(&m, 4, 2, 0xA500);
	put(&m, 6, 4, 0x0FD0);
	put(&m, 10, 4, 0x2468);
	CHECK("NewRoutineDescriptor's Pascal frame gives proc, procInfo and isa, pops 10 and leaves the result space above them",
		classic_mm_import_args(mem_read, &m, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR, BASE, &c) == CLASSIC_MM_OK && c.a.count == 3
		&& c.a.args[0] == 0x2468 && c.a.args[1] == 0x0FD0 && c.a.pop == 10 && c.a.result_at == BASE + 14 && c.a.result_size == 4);
	CHECK("its isa is the low byte of the word: kM68kISA there is read as 0 whatever the high byte holds", c.a.args[2] == 0);
	put(&m, 4, 2, 0x0001);
	CHECK("and kPowerPCISA there is 1", classic_mm_import_args(mem_read, &m, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR, BASE, &c) == CLASSIC_MM_OK
		&& c.a.args[2] == 1);
	m.length = 13;
	CHECK("a frame cut off is refused", classic_mm_import_args(mem_read, &m, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR, BASE, &c) == CLASSIC_MM_ERR_STACK);
	m.length = 64;

	put(&m, 4, 4, 0x2468);
	CHECK("DisposeRoutineDescriptor's frame is one long, popped by the callee, with no result",
		classic_mm_import_args(mem_read, &m, CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR, BASE, &c) == CLASSIC_MM_OK && c.a.count == 1
		&& c.a.args[0] == 0x2468 && c.a.pop == 4 && c.a.result_size == 0 && c.a.result_at == 0);

	/* _MixedModeDispatch, the trap form: the same Pascal frame, but the ISA is a byte in the high-order byte of its slot (GUESS C161) */
	put(&m, 4, 2, 0x01A5);
	put(&m, 6, 4, 0x0FD0);
	put(&m, 10, 4, 0x2468);
	CHECK("the trap's NewRoutineDescriptor gives proc, procInfo and the ISA from the high byte, pops 10, the result space above",
		classic_mm_trap_args(mem_read, &m, CLASSIC_MM_TRAP_NEW, BASE, &c.a) == CLASSIC_MM_OK && c.a.count == 3 && c.a.args[0] == 0x2468
		&& c.a.args[1] == 0x0FD0 && c.a.args[2] == 1 && c.a.pop == 10 && c.a.result_at == BASE + 14 && c.a.result_size == 4 && c.a.pascal);
	put(&m, 4, 2, 0x0001);
	CHECK("kM68kISA in the high byte is 0 whatever the low byte holds", classic_mm_trap_args(mem_read, &m, CLASSIC_MM_TRAP_NEW, BASE, &c.a) == CLASSIC_MM_OK
		&& c.a.args[2] == 0);
	put(&m, 4, 4, 0x2468);
	CHECK("the trap's DisposeRoutineDescriptor is one long, popped, no result", classic_mm_trap_args(mem_read, &m, CLASSIC_MM_TRAP_DISPOSE, BASE, &c.a)
		== CLASSIC_MM_OK && c.a.count == 1 && c.a.args[0] == 0x2468 && c.a.pop == 4 && c.a.result_size == 0);
	CHECK("NewFatRoutineDescriptor and the state calls are not served", classic_mm_trap_args(mem_read, &m, 2, BASE, &c.a) == CLASSIC_MM_ERR_SELECTOR
		&& classic_mm_trap_args(mem_read, &m, 3, BASE, &c.a) == CLASSIC_MM_ERR_SELECTOR && classic_mm_trap_args(mem_read, &m, 4, BASE, &c.a) == CLASSIC_MM_ERR_SELECTOR);
	m.length = 13;
	CHECK("a cut-off trap frame is refused", classic_mm_trap_args(mem_read, &m, CLASSIC_MM_TRAP_NEW, BASE, &c.a) == CLASSIC_MM_ERR_STACK);
	m.length = 64;

	/* CallUniversalProc: upp, procInfo, then the routine's parameters as C longs, first nearest, whatever the routine's own convention */
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	put(&m, 4, 4, 0x3000);
	put(&m, 8, 4, 0x0FD0);   /* a Pascal routine with a byte result and three long parameters: ModalFilterProc */
	put(&m, 12, 4, 0x11111111);
	put(&m, 16, 4, 0x22222222);
	put(&m, 20, 4, 0x33333333);
	CHECK("CallUniversalProc's own two parameters and the routine's three longs, first nearest, whatever the routine's convention",
		classic_mm_import_args(mem_read, &m, CLASSIC_MM_CALL_UNIVERSAL_PROC, BASE, &c) == CLASSIC_MM_OK && c.upp == 0x3000 && c.proc_info == 0x0FD0
		&& c.a.count == 3 && c.a.args[0] == 0x11111111 && c.a.args[1] == 0x22222222 && c.a.args[2] == 0x33333333 && c.a.pop == 0
		&& c.a.result_size == 1 && !c.a.pascal);
	put(&m, 8, 4, 0x80 | 0x40 << 2);   /* Pascal, a 2-byte then a 1-byte parameter */
	put(&m, 12, 4, 0x0001ABCD);
	put(&m, 16, 4, 0x123456EF);
	CHECK("narrow parameters travel in the low bytes of their longs", classic_mm_import_args(mem_read, &m, CLASSIC_MM_CALL_UNIVERSAL_PROC, BASE, &c)
		== CLASSIC_MM_OK && c.a.count == 2 && c.a.args[0] == 0xABCD && c.a.args[1] == 0xEF);
	put(&m, 8, 4, 0xF);
	CHECK("a procInfo that does not decode is refused", classic_mm_import_args(mem_read, &m, CLASSIC_MM_CALL_UNIVERSAL_PROC, BASE, &c) == CLASSIC_MM_ERR_PROCINFO);
	put(&m, 8, 4, 0x0FD0);
	m.length = 22;
	CHECK("a routine's parameters cut off are refused", classic_mm_import_args(mem_read, &m, CLASSIC_MM_CALL_UNIVERSAL_PROC, BASE, &c) == CLASSIC_MM_ERR_STACK);

	/* NewGestalt: the C frame, selector at 4(sp), the selector function's UPP at 8(sp), the callee pops both and the return address */
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	put(&m, 4, 4, 0x74657374);
	put(&m, 8, 4, 0x3000);
	CHECK("NewGestalt's C frame: the selector first, then the UPP, no result space, 8 bytes popped by the callee",
		classic_mm_import_args(mem_read, &m, CLASSIC_MM_NEW_GESTALT, BASE, &c) == CLASSIC_MM_OK && c.a.count == 2 && c.a.args[0] == 0x74657374
		&& c.a.args[1] == 0x3000 && c.a.pop == 8 && c.a.result_size == 0 && c.a.result_at == 0);
	m.length = 11;
	CHECK("a NewGestalt frame cut off is refused", classic_mm_import_args(mem_read, &m, CLASSIC_MM_NEW_GESTALT, BASE, &c) == CLASSIC_MM_ERR_STACK);

	/* The Appearance calls (Inside Macintosh: Mac OS 8 Toolbox Reference): both pascal. SetThemeWindowBackground (WindowPtr, ThemeBrush, Boolean)
	   leaves the Boolean (a byte in the high byte of its slot) nearest the return address, then the brush, then the window, then the result space */
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	put(&m, 4, 2, 0x0100);
	put(&m, 6, 2, 0xFFFF);
	put(&m, 8, 4, 0x2468);
	CHECK("SetThemeWindowBackground's Pascal frame: window, brush -1 as a signed 16-bit value, update from the high byte, 8 popped, a 4-byte result space above",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("AppearanceLib", "SetThemeWindowBackground"), BASE, &c) == CLASSIC_MM_OK && c.a.count == 3
		&& c.a.args[0] == 0x2468 && (int16_t)c.a.args[1] == -1 && c.a.args[2] == 1 && c.a.pop == 8 && c.a.result_at == BASE + 12
		&& c.a.result_size == 4 && c.a.pascal);
	CHECK("its table procedure information is that of the printed declaration (result 4; 4, 2, 1; Pascal)",
		cfm_procinfo_decode(c.proc_info, &pi) == CFM_MM_OK && pi.convention == CFM_CONV_PASCAL && pi.count == 3 && pi.size[0] == 4 && pi.size[1] == 2
		&& pi.size[2] == 1 && pi.result_size == 4);
	CHECK("RegisterAppearanceClient's frame has no parameter and a 4-byte result space right above the return address",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("AppearanceLib", "RegisterAppearanceClient"), BASE, &c) == CLASSIC_MM_OK && c.a.count == 0 && c.a.pop == 0
		&& c.a.result_at == BASE + 4 && c.a.result_size == 4 && c.a.pascal);
	CHECK("and its table procedure information has no parameter, a 4-byte result and the Pascal convention",
		cfm_procinfo_decode(c.proc_info, &pi) == CFM_MM_OK && pi.convention == CFM_CONV_PASCAL && pi.count == 0 && pi.result_size == 4);
	m.length = 11;
	CHECK("an Appearance frame cut off is refused", classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("AppearanceLib", "SetThemeWindowBackground"), BASE, &c)
		== CLASSIC_MM_ERR_STACK);

	/* The Navigation Services calls (Programming With Navigation Services 1.1): the C frame, the parameters as longs, a callee that pops them, the result in D0 */
	{
		static const char *const names[] = { "NavDisposeReply", "NavGetDefaultDialogOptions", "NavLibraryVersion", "NavLoad", "NavPutFile", "NavUnload", "NavGetFile", "NavChooseFile", "NavChooseFolder", "NavServicesCanRun", "NavCompleteSave" };
		unsigned i;
		int found = 1, wrong_library = 0;

		for (i = 0; i < 11; i++) {
			int w = classic_mm_import_find("NavigationLib", names[i]);

			found = found && w >= CLASSIC_MM_NAVIGATION_FIRST && w < CLASSIC_MM_IMPORT_COUNT && strcmp(classic_mm_import_name((enum classic_mm_import)w), names[i]) == 0
				&& classic_mm_import_find_symbol(names[i]) == w;
			wrong_library += classic_mm_import_find("AppearanceLib", names[i]) != -1 || classic_mm_import_find("InterfaceLib", names[i]) != -1;
		}
		CHECK("the 11 Navigation imports are found in NavigationLib, by name and by symbol, and under no other library", found && wrong_library == 0
			&& classic_mm_import_has_library("NavigationLib")
			&& classic_mm_import_find("NavigationLib", "RegisterAppearanceClient") == -1 && classic_mm_import_find("NavigationLib", "NewGestalt") == -1);
	}
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	put(&m, 4, 4, 0x2468);
	put(&m, 8, 4, 0x7777);  /* stale data above the one parameter */
	CHECK("NavDisposeReply's C frame: one long, 4 popped by the callee, no result space (the OSErr is in D0), the table's procedure information C",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavDisposeReply"), BASE, &c) == CLASSIC_MM_OK
		&& c.a.count == 1 && c.a.args[0] == 0x2468 && c.a.pop == 4 && c.a.result_at == 0 && c.a.result_size == 2 && !c.a.pascal
		&& cfm_procinfo_decode(c.proc_info, &pi) == CFM_MM_OK && pi.convention == CFM_CONV_C && pi.count == 1 && pi.size[0] == 4 && pi.result_size == 2);
	CHECK("NavGetDefaultDialogOptions pops 4 too, and NavLibraryVersion, with no parameter and a long result, pops nothing",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavGetDefaultDialogOptions"), BASE, &c)
			== CLASSIC_MM_OK && c.a.count == 1 && c.a.pop == 4 && c.a.args[0] == 0x2468
		&& classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavLibraryVersion"), BASE, &c)
			== CLASSIC_MM_OK && c.a.count == 0 && c.a.pop == 0 && c.a.result_size == 4 && c.a.result_at == 0);
	CHECK("NavLoad and NavUnload have no parameter and an OSErr result, and pop nothing",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavLoad"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 0 && c.a.pop == 0 && c.a.result_size == 2
		&& classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavUnload"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 0 && c.a.pop == 0 && c.a.result_size == 2);
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = 64;
	{
		unsigned k;

		for (k = 0; k < 8; k++)
			put(&m, 4 + 4 * k, 4, 0x1000u + k);
	}
	CHECK("NavPutFile's C frame: seven longs, first nearest the return address, 28 popped by the callee, the OSErr in D0",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavPutFile"), BASE, &c) == CLASSIC_MM_OK
		&& c.a.count == 7 && c.a.args[0] == 0x1000 && c.a.args[6] == 0x1006 && c.a.pop == 28 && c.a.result_at == 0 && c.a.result_size == 2 && !c.a.pascal);
	CHECK("NavGetFile and NavChooseFile take eight longs (32 popped), NavChooseFolder six (24), NavServicesCanRun none and a Boolean in D0",
		classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavGetFile"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 8 && c.a.pop == 32 && c.a.args[7] == 0x1007
		&& classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavChooseFile"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 8 && c.a.pop == 32
		&& classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavChooseFolder"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 6 && c.a.pop == 24 && c.a.args[5] == 0x1005
		&& classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavServicesCanRun"), BASE, &c) == CLASSIC_MM_OK
			&& c.a.count == 0 && c.a.pop == 0 && c.a.result_size == 1 && c.a.result_at == 0);
	m.length = 7;
	CHECK("a Navigation frame cut off is refused", classic_mm_import_args(mem_read, &m, (enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavDisposeReply"),
		BASE, &c) == CLASSIC_MM_ERR_STACK);

	/* NewRoutineDescriptor */
	memset(&m, 0, sizeof m);
	m.base = BASE;
	m.length = sizeof m.bytes;
	memset(&pool, 0, sizeof pool);
	CHECK("a proc of 0 gives 0 before anything else is checked: no memory used, and not even a procInfo or an ISA is looked at",
		classic_mm_new_descriptor(&pool, &mem, 0, 0xF, 99, &upp) == CLASSIC_MM_OK && upp == 0 && pm.calls == 0);
	CHECK("an ISA that is neither is refused", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 2, &upp) == CLASSIC_MM_ERR_ISA);
	CHECK("a procInfo that does not decode is refused", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0xF, 0, &upp) == CLASSIC_MM_ERR_PROCINFO);
	CHECK("and none of them used memory", pm.calls == 0);
	pm.fail = 1;
	CHECK("no memory is reported", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 0, &upp) == CLASSIC_MM_ERR_MEMORY);
	pm.fail = 0;
	st = classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 0, &upp);
	CHECK("a 68k routine's descriptor is made", st == CLASSIC_MM_OK && upp == BASE && pm.calls == 2);
	CHECK("it is a version 7 descriptor of one record: 68k ISA, kUseNativeISA, the proc and the procInfo",
		cfm_rd_parse(mem_read, &m, upp, 0, &r) && r.proc == 0x2468 && r.proc_info == 0x0FD0 && r.isa == 0 && r.flags == 4
		&& m.bytes[2] == 7 && m.bytes[10] == 0 && m.bytes[11] == 0 && cfm_rd_nth(mem_read, &m, upp, 1, &r) == 0);
	CHECK("Mixed Mode resolves it as it does any descriptor: the proc is plain code",
		classic_mm_resolve(mem_read, &m, 0, upp, &t) == CLASSIC_MM_OK && t.pc == 0x2468 && !t.cframe && t.proc_info == 0x0FD0);
	CHECK("the same proc and procInfo is the same descriptor, with no second block", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 0, &upp2)
		== CLASSIC_MM_OK && upp2 == upp && pm.calls == 2);
	CHECK("another procInfo for the same proc is another descriptor", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FC0 | 0x30, 0, &upp2)
		== CLASSIC_MM_OK && upp2 != upp && pm.calls == 3);

	/* kPowerPCISA: proc is a PowerPC routine's transition vector (what FindSymbol gives a 68k program) */
	st = classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 1, &upp2);
	CHECK("a PowerPC routine's descriptor is made, another than the 68k one of the same proc and procInfo", st == CLASSIC_MM_OK && upp2 != 0
		&& upp2 != upp && pm.calls == 4);
	CHECK("it is a version 7 descriptor of one record: PowerPC ISA, kUseNativeISA, the vector and the procInfo",
		cfm_rd_parse(mem_read, &m, upp2, 0, &r) && r.proc == 0x2468 && r.proc_info == 0x0FD0 && r.isa == 1 && r.flags == 4
		&& cfm_rd_nth(mem_read, &m, upp2, 1, &r) == 0);
	CHECK("Mixed Mode resolves it as a PowerPC routine at the vector", classic_mm_resolve(mem_read, &m, 0, upp2, &t) == CLASSIC_MM_OK && t.powerpc == 1
		&& t.pc == 0x2468 && t.proc_info == 0x0FD0 && t.is_descriptor == 1);
	CHECK("the same vector, procInfo and ISA is the same descriptor", classic_mm_new_descriptor(&pool, &mem, 0x2468, 0x0FD0, 1, &upp) == CLASSIC_MM_OK
		&& upp == upp2 && pm.calls == 4);

	/* the transition vector of a registered world: a descriptor made from it is a CFM-68K one, with no case of its own */
	put(&m, 160, 4, 0x2222);
	put(&m, 164, 4, 0x5000);
	CHECK("the world of a CFM-68K fragment is registered", classic_mm_register_world(BASE + 160, 32, 0x5000));
	CHECK("a descriptor of a transition vector is made like any other", classic_mm_new_descriptor(&pool, &mem, BASE + 160, 0x0FD0, 0, &upp2) == CLASSIC_MM_OK);
	CHECK("and it resolves as a CFM-68K routine: pc the vector's code, A1 the vector + 4, the C convention",
		classic_mm_resolve(mem_read, &m, 0, upp2, &t) == CLASSIC_MM_OK && t.cframe == 1 && t.pc == 0x2222 && t.a1 == BASE + 164);
	CHECK("the world is unregistered again", classic_mm_unregister_world(BASE + 160) == 1);
	classic_mm_pool_free(&pool);
	CHECK("the pool is empty after it is freed", pool.count == 0 && pool.made == NULL);
}

/* Darling's NavPutFile: it notes each argument as it arrives and, given an event routine, sends it Terminate with the user data it was given. The
   late-bound wrappers of the generated Appearance imports find Darling's functions here too; this test calls no other one. */
static struct { const void *location, *reply, *options; uint32_t type, creator; unsigned calls; } put_seen;
static uint32_t log68k[3], proc68k;

static int16_t mock_put_file(const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator, void *ud)
{
	put_seen.location = location, put_seen.reply = reply, put_seen.options = options, put_seen.type = type, put_seen.creator = creator;
	put_seen.calls++;
	if (event != NULL) {
		uint8_t cb[256] = { 0 };

		((void (*)(uint32_t, void *, void *))(uintptr_t)event)(3, cb, ud);
	}
	return -128;
}

static int16_t mock_dispose_reply(void *reply)
{
	(void)reply;
	return 0;
}

/* Darling's NavChooseFolder: it notes each argument and sends the event routine Terminate, then asks the filter about an item, so that the routine of
   each is logged with the longs it was given. */
static struct { const void *location, *reply, *options; unsigned calls; } folder_seen;
static struct { uint32_t proc, args[4]; } calls68k[4];
static unsigned ncalls68k;

static int16_t mock_choose_folder(const void *location, void *reply, const void *options, void *event, void *filter, void *ud)
{
	static uint8_t item[16], info[266], cb[256];

	folder_seen.location = location, folder_seen.reply = reply, folder_seen.options = options;
	folder_seen.calls++;
	if (event != NULL)
		((void (*)(uint32_t, void *, void *))(uintptr_t)event)(3, cb, ud);
	if (filter != NULL)
		((uint8_t (*)(void *, void *, void *, int16_t))(uintptr_t)filter)(item, info, ud, 7);
	return -123;
}

/* Darling's NavGetFile and NavChooseFile: the same eight arguments, noted, with the event routine and the filter called as NavChooseFolder's are; the
   type list is read at once, through the handle Darling is given, and the preview procedure is noted as passed or not (the classic layer never passes one). */
static struct { const void *location, *reply, *options, *preview; unsigned calls, count; uint32_t first; } file_seen[2];

static int16_t mock_file(unsigned which, const void *location, void *reply, const void *options, void *event, void *preview, void *filter, void *types,
	void *ud)
{
	static uint8_t item[16], info[266], cb[256];

	file_seen[which].location = location, file_seen[which].reply = reply, file_seen[which].options = options, file_seen[which].preview = preview;
	file_seen[which].calls++;
	if (types != NULL) {
		const uint8_t *list = *(uint8_t *const *)types;

		file_seen[which].count = list[6] << 8 | list[7];
		file_seen[which].first = (uint32_t)list[8] << 24 | list[9] << 16 | list[10] << 8 | list[11];
	}
	if (event != NULL)
		((void (*)(uint32_t, void *, void *))(uintptr_t)event)(3, cb, ud);
	if (filter != NULL)
		((uint8_t (*)(void *, void *, void *, int16_t))(uintptr_t)filter)(item, info, ud, 7);
	return which == 0 ? -121 : -122;
}

static int16_t mock_get_file(const void *location, void *reply, const void *options, void *event, void *preview, void *filter, void *types, void *ud)
{
	return mock_file(0, location, reply, options, event, preview, filter, types, ud);
}

static int16_t mock_choose_file(const void *location, void *reply, const void *options, void *event, void *preview, void *filter, void *types, void *ud)
{
	return mock_file(1, location, reply, options, event, preview, filter, types, ud);
}

/* Darling's NavCompleteSave: it notes the reply it was given (the first 16 bytes, which the 68k record holds) and the translation option. */
static struct { const void *reply; uint8_t head[16]; uint32_t translate; unsigned calls; } complete_seen;

static int32_t mock_complete_save(const void *reply, uint32_t translate)
{
	complete_seen.reply = reply, complete_seen.translate = translate;
	memcpy(complete_seen.head, reply, sizeof complete_seen.head);
	complete_seen.calls++;
	return -2000;
}

void (*classic_glue_import(const char *name))(void)
{
	if (strcmp(name, "NavCompleteSave") == 0)
		return (void (*)(void))mock_complete_save;
	if (strcmp(name, "NavGetFile") == 0)
		return (void (*)(void))mock_get_file;
	if (strcmp(name, "NavChooseFile") == 0)
		return (void (*)(void))mock_choose_file;
	if (strcmp(name, "NavDisposeReply") == 0)   /* the reply's own storage is released when it is copied out */
		return (void (*)(void))mock_dispose_reply;
	if (strcmp(name, "NavChooseFolder") == 0)
		return (void (*)(void))mock_choose_folder;
	return strcmp(name, "NavPutFile") == 0 ? (void (*)(void))mock_put_file : NULL;
}

static const char *mock_call68k_log(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	(void)ctx; (void)proc_info; (void)bufs; (void)nbufs;
	if (ncalls68k < sizeof calls68k / sizeof calls68k[0]) {
		calls68k[ncalls68k].proc = proc;
		memcpy(calls68k[ncalls68k].args, args, sizeof calls68k[0].args);
	}
	ncalls68k++;
	*result = 1;
	return NULL;
}

static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	(void)ctx; (void)proc_info; (void)bufs; (void)nbufs;
	proc68k = proc;
	memcpy(log68k, args, sizeof log68k);
	*result = 0;
	return NULL;
}

/* NavPutFile's seven longs through the import table to Darling: each lands in its own parameter (the wrapper is generated from the YAML, so a swap of
   two of the same width would pass every check of the frame) */
static void check_navigation_put_file(void)
{
	static uint8_t mem[0x1000];
	struct classic_glue_env env = { .base = mem, .call68k = mock_call68k };
	const uint32_t args[7] = { 0x100, 0x200, 0x300, 0x400, 0x11111111u, 0x22222222u, 0x33333333u };
	uint32_t result = classic_mm_navigation_call((enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavPutFile"), &env, args);

	CHECK("NavPutFile through the import table: the location reaches Darling in place, the reply and the options as Darling-sized copies",
		put_seen.calls == 1 && put_seen.location == mem + 0x100 && put_seen.reply != NULL && put_seen.reply != mem + 0x200 && put_seen.options != NULL
		&& put_seen.options != mem + 0x300);
	CHECK("fileType and fileCreator are the fifth and sixth long, and the program's user data is the seventh, given to the event routine",
		put_seen.type == 0x11111111u && put_seen.creator == 0x22222222u && proc68k == 0x400 && log68k[0] == 3 && log68k[2] == 0x33333333u);
	CHECK("the OSErr comes back whole", (int16_t)result == -128);
}

/* NavChooseFolder's six longs through the import table to Darling, each distinct: the two routines are both UPPs and the user data and the options are
   both pointers, so a swap in the generated wrapper would pass every check of the frame. The event routine, then the filter, are called with the user data. */
static void check_navigation_choose_folder(void)
{
	static uint8_t mem[0x1000];
	struct classic_glue_env env = { .base = mem, .call68k = mock_call68k_log };
	const uint32_t args[6] = { 0x100, 0x200, 0x300, 0x400, 0x600, 0x33333333u };
	uint32_t result;

	ncalls68k = 0;
	result = classic_mm_navigation_call((enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavChooseFolder"), &env, args);
	CHECK("NavChooseFolder through the import table: the location reaches Darling in place, the reply and the options as Darling-sized copies",
		folder_seen.calls == 1 && folder_seen.location == mem + 0x100 && folder_seen.reply != NULL && folder_seen.reply != mem + 0x200
		&& folder_seen.options != NULL && folder_seen.options != mem + 0x300);
	CHECK("its event routine is the fourth long and its filter the fifth: each is the one called, with the sixth, the user data",
		ncalls68k == 2 && calls68k[0].proc == 0x400 && calls68k[0].args[0] == 3 && calls68k[0].args[2] == 0x33333333u
		&& calls68k[1].proc == 0x600 && calls68k[1].args[2] == 0x33333333u && calls68k[1].args[3] == 7);
	CHECK("the OSErr comes back whole", (int16_t)result == -123);
}

/* NavGetFile's and NavChooseFile's eight longs through the import table to Darling, each distinct: the preview procedure and the filter are both UPPs and the
   type list and the user data are both pointers (a handle and a context), so a swap in the generated wrapper would pass every check of the frame. The
   preview procedure is accepted and not passed on; the type list is the program's handle, read and copied; the event routine and the filter are the
   ones called, with the eighth long, the user data. */
static void check_navigation_file(const char *name, unsigned which, int16_t err)
{
	static uint8_t mem[0x1000];
	struct classic_glue_env env = { .base = mem, .call68k = mock_call68k_log };
	const uint32_t args[8] = { 0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x800, 0x900 };
	uint32_t result;
	char what[256];

	mem[0x802] = 0x08, mem[0x803] = 0x20;                              /* the handle at 0x800 holds the master pointer 0x820 */
	mem[0x820 + 7] = 2, mem[0x820 + 8] = 'T', mem[0x820 + 9] = 'E', mem[0x820 + 10] = 'X', mem[0x820 + 11] = 'T';   /* osTypeCount 2, 'TEXT' first */
	ncalls68k = 0;
	result = classic_mm_navigation_call((enum classic_mm_import)classic_mm_import_find("NavigationLib", name), &env, args);
	snprintf(what, sizeof what, "%s through the import table: the location reaches Darling in place, the reply and the options as Darling-sized copies", name);
	CHECK(what, file_seen[which].calls == 1 && file_seen[which].location == mem + 0x100 && file_seen[which].reply != NULL
		&& file_seen[which].reply != mem + 0x200 && file_seen[which].options != NULL && file_seen[which].options != mem + 0x300);
	snprintf(what, sizeof what, "%s: the preview procedure (fifth long) is not passed on, the type list (seventh) is the program's, read through its handle", name);
	CHECK(what, file_seen[which].preview == NULL && file_seen[which].count == 2 && file_seen[which].first == 0x54455854u);
	snprintf(what, sizeof what, "%s: the event routine is the fourth long and the filter the sixth: each is the one called, with the eighth, the user data (a small address, so that a swap with the type list cannot fault)", name);
	CHECK(what, ncalls68k == 2 && calls68k[0].proc == 0x400 && calls68k[0].args[0] == 3 && calls68k[0].args[2] == 0x900
		&& calls68k[1].proc == 0x600 && calls68k[1].args[2] == 0x900 && calls68k[1].args[3] == 7);
	snprintf(what, sizeof what, "%s: the OSErr comes back whole", name);
	CHECK(what, (int16_t)result == err);
}

/* NavCompleteSave's two longs through the import table to Darling: the reply is a Darling-sized copy of the 68k record's first bytes and the second long
   the translation option, whole */
static void check_navigation_complete_save(void)
{
	static uint8_t mem[0x1000];
	struct classic_glue_env env = { .base = mem };
	const uint32_t args[2] = { 0x200, 0x00000001u };
	uint32_t result;
	unsigned i;

	for (i = 0; i < 20; i++)
		mem[0x200 + i] = (uint8_t)(0x40 + i);
	result = classic_mm_navigation_call((enum classic_mm_import)classic_mm_import_find("NavigationLib", "NavCompleteSave"), &env, args);
	CHECK("NavCompleteSave through the import table: the reply is a Darling-sized copy, the record's bytes up to fileTranslation, and nothing of it past those",
		complete_seen.calls == 1 && complete_seen.reply != NULL && complete_seen.reply != mem + 0x200 && memcmp(complete_seen.head, mem + 0x200, 16) == 0);
	CHECK("the translation option is the second long, and Darling's result comes back as the OSErr", complete_seen.translate == 1 && (int16_t)result == -2000);
}

int main(void)
{
	static struct classic_glue_env gate_env;

	classic_callable_begin(&gate_env);  /* the gate classic_cb_invoke passes through */
	check_parser();
	check_resolve();
	check_collect();
	check_shared_reader();
	check_imports();
	check_navigation_put_file();
	check_navigation_choose_folder();
	check_navigation_file("NavGetFile", 0, -121);
	check_navigation_file("NavChooseFile", 1, -122);
	check_navigation_complete_save();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
