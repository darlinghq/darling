/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_init_block_fill (cfm_initblock.c): every byte of the block at the offsets of Inside Macintosh: PowerPC System Software,
   typed here, and the Pascal string of the name at its edges. The sizes are the static assertions of cfm_initblock.h. */
#include "cfm_initblock.h"
#include "cfm_test.h"

enum { AT = 0x30001000u };

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* The area in a buffer with 8 canary bytes on each side */
struct frame {
	uint8_t before[8], area[CFM_INIT_BLOCK_AREA], after[8];
};

static void fill(struct frame *f, const char *name)
{
	memset(f, 0xEE, sizeof *f);
	cfm_init_block_fill(f->area, AT, 0x20000000u, 0x1234u, name);
}

static int canaries_intact(const struct frame *f)
{
	unsigned i;

	for (i = 0; i < 8; i++)
		if (f->before[i] != 0xEE || f->after[i] != 0xEE)
			return 0;
	return 1;
}

int main(void)
{
	static struct frame f;
	char name[400];
	const uint8_t *b = f.area;
	unsigned i;

	fill(&f, "hello");
	CHECK("context, closure and connection ids are 1", be32(b) == 1 && be32(b + 4) == 1 && be32(b + 8) == 1);
	CHECK("where is kInMem", be32(b + 12) == 0);
	CHECK("the memory location is the container and its length", be32(b + 16) == 0x20000000u && be32(b + 20) == 0x1234u);
	CHECK("in place is false and its padding is zero", b[24] == 0 && b[25] == 0 && b[26] == 0 && b[27] == 0);
	CHECK("the name pointer is right after the block", be32(b + 28) == AT + 48);
	CHECK("the four reserved words are zero", be32(b + 32) == 0 && be32(b + 36) == 0 && be32(b + 40) == 0 && be32(b + 44) == 0);
	CHECK("the name is a Pascal string", b[48] == 5 && memcmp(b + 49, "hello", 5) == 0);
	CHECK("and the area after it is zero, as the fill clears all of it", b[54] == 0 && b[CFM_INIT_BLOCK_AREA - 1] == 0);
	CHECK("nothing outside the area is touched", canaries_intact(&f));

	fill(&f, "");
	CHECK("an empty name is a length of 0", b[48] == 0 && be32(b + 28) == AT + 48);

	memset(name, 'n', 255);
	name[255] = 0;
	fill(&f, name);
	CHECK("a name of 255 bytes is whole", b[48] == 255 && b[48 + 255] == 'n' && canaries_intact(&f));

	for (i = 0; i < 399; i++)
		name[i] = 'm';
	name[399] = 0;
	fill(&f, name);
	CHECK("a longer name is cut at 255 bytes, inside the area", b[48] == 255 && b[48 + 255] == 'm' && canaries_intact(&f));

	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
