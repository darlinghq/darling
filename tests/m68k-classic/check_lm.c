/* SPDX-License-Identifier: GPL-3.0-only */
/* The LMGet and LMSet accessors (plan task M3s): bound to the generated list, at the documented addresses and sizes. The
   addresses are written out here, from Inside Macintosh, so a wrong binding cannot agree with itself. */
#include "classic_lm.h"
#include "classic_test.h"

int main(void)
{
	static uint8_t block[CLASSIC_LOWMEM_SIZE];
	struct classic_lm lm;
	struct classic_error err;

	CHECK("the accessors bind to the generated list", classic_lm_bind(&lm, block, &err) == CLASSIC_OK);
	classic_LMSetMemErr(&lm, -108);
	CHECK("MemErr is a word at 0x220", classic_get16(block + 0x220) == 0xFF94 && classic_LMGetMemErr(&lm) == -108);
	classic_LMSetResErr(&lm, -192);
	CHECK("ResErr is a word at 0xA60", classic_get16(block + 0xA60) == 0xFF40 && classic_LMGetResErr(&lm) == -192);
	classic_LMSetCurMap(&lm, 7);
	classic_LMSetSysMap(&lm, 3);
	CHECK("SysMap is a word at 0xA58", classic_get16(block + 0xA58) == 3 && classic_LMGetSysMap(&lm) == 3);
	CHECK("CurMap is a word at 0xA5A", classic_get16(block + 0xA5A) == 7 && classic_LMGetCurMap(&lm) == 7);
	classic_LMSetResLoad(&lm, 0x80);
	CHECK("ResLoad is a byte at 0xA5E", block[0xA5E] == 0x80 && block[0xA5F] == 0 && classic_LMGetResLoad(&lm) == 0x80);
	classic_LMSetTheZone(&lm, 0x12345678);
	CHECK("TheZone is a long at 0x118", classic_get32(block + 0x118) == 0x12345678 && classic_LMGetTheZone(&lm) == 0x12345678);
	classic_LMSetApplZone(&lm, 1);
	classic_LMSetSysZone(&lm, 2);
	classic_LMSetApplLimit(&lm, 3);
	CHECK("ApplZone 0x2AA, SysZone 0x2A6, ApplLimit 0x130", classic_get32(block + 0x2AA) == 1 && classic_get32(block + 0x2A6) == 2
		&& classic_get32(block + 0x130) == 3);
	CHECK("a store touches nothing else", block[0x118 + 4] == 0 && block[0x220 + 2] == 0 && block[0x130 - 1] == 0);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
