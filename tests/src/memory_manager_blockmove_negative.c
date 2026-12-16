// Copyright (C) 2026 Lubos Dolezel
//
// BlockMove with a byteCount that is negative as a Size (Inside Macintosh: Memory, "BlockMove" says only that 0 does nothing) copies nothing and leaves
// MemError at noErr (quirk). The values are those observed on macOS 10.14.4 (i386): BlockMove(src, dst, -1) and (-2147483647) left dst alone.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	char src[8] = "ABCDEFG", dst[8] = "zzzzzzz";

	BlockMove(src, dst, (Size) -1);
	CHECK(MemError() == noErr && strcmp(dst, "zzzzzzz") == 0);
	BlockMove(src, dst, (Size) -2147483647);
	CHECK(strcmp(dst, "zzzzzzz") == 0);
	BlockMoveData(src, dst, (Size) -1);
	CHECK(strcmp(dst, "zzzzzzz") == 0);
	BlockMove(src, dst, 0);
	CHECK(strcmp(dst, "zzzzzzz") == 0);
	BlockMove(src, dst, 4);
	CHECK(strncmp(dst, "ABCD", 4) == 0 && dst[4] == 'z');
	printf(g_failures ? "FAILED %d checks\n" : "PASS memory_manager_blockmove_negative\n", g_failures);
	return g_failures != 0;
}
