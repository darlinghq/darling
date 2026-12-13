/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The block-move routines of the Memory Manager on PowerPC copy over the linkage area at the caller's stack pointer and
 * return to the caller anyway (they are leaf routines: they do not save the link register in the caller's frame).
 * Built by build.sh in this directory; run it in the guest: `darling shell <output>/ppc_blockmove_linkage` prints a line
 * for each routine and "PASS".
 */

#include <CarbonCore/MacMemory.h>
#include <stdio.h>
#include <string.h>

typedef void (*move_fn)(const void*, void*, size_t);

/* unsigned linkage_probe(move_fn fn, const void* src): makes a frame, calls fn(src, its own stack pointer, 24), which replaces
   the frame's own linkage area (back chain, condition register and link register slots), and returns the word at offset 8
   of the frame, after the call came back. The epilogue does not use the replaced back chain. */
__asm__(
	".text\n"
	".globl _linkage_probe\n"
	"_linkage_probe:\n"
	"	mflr r0\n"
	"	stw r0, 8(r1)\n"
	"	stwu r1, -64(r1)\n"
	"	mtctr r3\n"
	"	mr r3, r4\n"
	"	mr r4, r1\n"
	"	li r5, 24\n"
	"	bctrl\n"
	"	lwz r3, 8(r1)\n"
	"	addi r1, r1, 64\n"
	"	lwz r0, 8(r1)\n"
	"	mtlr r0\n"
	"	blr\n");
unsigned linkage_probe(move_fn fn, const void* src);

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	static const struct { const char* name; move_fn fn; } routines[] = {
		{ "BlockMove", BlockMove }, { "BlockMoveData", BlockMoveData },
		{ "BlockMoveUncached", BlockMoveUncached }, { "BlockMoveDataUncached", BlockMoveDataUncached },
	};
	unsigned src[6] = { 0x11111111, 0x22222222, 0xa5a5a5a5, 0x44444444, 0x55555555, 0x66666666 };
	for (unsigned i = 0; i < sizeof routines / sizeof routines[0]; i++)
	{
		unsigned got = linkage_probe(routines[i].fn, src);
		CHECK(got == 0xa5a5a5a5, "%s over the caller's linkage area returns, copied word 0x%08x", routines[i].name, got);
	}

	/* the ordinary contract still holds: overlapping blocks in either direction, odd sizes and alignments, size 0 */
	unsigned char buf[64];
	for (int i = 0; i < 64; i++) buf[i] = (unsigned char) i;
	BlockMoveData(buf, buf + 5, 40);
	int good = 1;
	for (int i = 0; i < 40; i++) good = good && buf[5 + i] == i;
	CHECK(good, "forward overlap, odd offset");
	for (int i = 0; i < 64; i++) buf[i] = (unsigned char) i;
	BlockMoveData(buf + 8, buf, 48);
	good = 1;
	for (int i = 0; i < 48; i++) good = good && buf[i] == i + 8;
	CHECK(good, "backward overlap");
	unsigned w[16];
	for (int i = 0; i < 16; i++) w[i] = (unsigned) i * 0x01010101u;
	BlockMoveData(w, w + 3, 32);
	good = 1;
	for (int i = 0; i < 8; i++) good = good && w[3 + i] == (unsigned) i * 0x01010101u;
	CHECK(good, "word overlap, destination above");
	for (int i = 0; i < 16; i++) w[i] = (unsigned) i * 0x01010101u;
	BlockMoveData(w + 4, w + 1, 32);
	good = 1;
	for (int i = 0; i < 8; i++) good = good && w[1 + i] == (unsigned) (i + 4) * 0x01010101u;
	CHECK(good, "word overlap, destination below");
	buf[0] = 7;
	BlockMoveData(src, buf, 0);
	CHECK(buf[0] == 7, "zero length copies nothing");
	MemError();
	BlockMoveData(src, buf, 4);
	CHECK(MemError() == noErr, "MemError is noErr after a move");

	printf(failures ? "FAILED %d checks\n" : "PASS blockmove_linkage\n", failures);
	return failures != 0;
}
