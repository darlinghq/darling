// Copyright (C) 2026 Darling contributors
//
// Scc Dn

#include "m68k_jit_diff.h"

static int bits_sweep(uint16_t op)
{
	if ((op & 0xF0F8) != 0x50C0)
		return -1;
	wr16(CODE + 2, ILLEGAL);
	return 1;
}

static int bits_random(uint16_t* words)
{
	words[0] = (uint16_t) (0x50C0 | (rnd() & 15) << 8 | (rnd() & 7));
	return 1;
}

// The flags that Scc reads are written although the instruction after it writes them again
static void bits_directed(void)
{
	for (int cc = 0; cc < 16; cc++)
		for (int k = 0; k < 16; k++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			// ADD.L D2,D3; Scc D1; CMP.L D4,D5
			PUT(CODE, 0xD682, (uint16_t) (0x50C1 | cc << 8), 0xBA84);
			END(CODE + 6);
			start(CODE);
			const uint64_t count = compiled_instructions();
			compare(0);
			check(compiled_instructions() == count + 3, "Scc ran in compiled code");
		}
}

const struct family bits_family = { "bits", 1, bits_sweep, bits_random, NULL, bits_directed };
