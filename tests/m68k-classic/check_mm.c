/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode on the classic image (plan task C6): the RoutineDescriptor parser that the PowerPC side and the classic image share.
   Record layout: Multiversal MixedMode.yaml (RoutineDescriptor, RoutineRecord); our own bytes. */
#include "classic_test.h"

#include "cfm_mixedmode.h"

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

int main(void)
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

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
