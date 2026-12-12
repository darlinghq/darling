/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * PBHGetVInfoSync's allocation blocks (Inside Macintosh: Files, "Volume Information Parameter Block"): the 16-bit fields count
 * the volume in allocation blocks of a size that is a whole multiple of 512 bytes, the smallest that fits the whole volume in
 * 16 bits, with the free blocks counted in the same blocks. A volume of many terabytes still answers at once (the size used
 * to be found by a search that took a division for each 512 bytes of size).
 * 32-bit programs only: the call is not in the 64-bit File Manager.
 */
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
#ifdef __LP64__
	printf("SKIP carboncore_vinfo_alloc_blocks: PBHGetVInfoSync is 32-bit only\n");
	return 0;
#else
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	CHECK(PBHGetVInfoSync(&pb) == noErr);

	UInt32 size = pb.volumeParam.ioVAlBlkSiz;
	UInt16 count = pb.volumeParam.ioVNmAlBlks, free = pb.volumeParam.ioVFrBlk;

	CHECK(size >= 512 && size % 512 == 0);
	CHECK(count > 0 && free <= count);
	// the smallest size that fits: with the block 512 bytes smaller the volume (more than count blocks, up to count + 1) would need
	// more than 16 bits
	CHECK(size == 512 || (UInt64) (count + 1) * size > (UInt64) 0xFFFF * (size - 512));

	if (failures == 0)
		printf("PASS carboncore_vinfo_alloc_blocks\n");
	return failures ? 1 : 0;
#endif
}
