// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// CopyBits to an indexed pixel map searches the color table once for every color it has not met. A picture with thousands of
// colors must not take seconds for that (the search once asked for the main screen at every entry of the table).
#include <Carbon/Carbon.h>
#include <stdio.h>

enum { kSide = 256, kLimitMilliseconds = 3000 };

int main(void)
{
	Rect bounds = { 0, 0, kSide, kSide };
	GWorldPtr deep = NULL, indexed = NULL;

	if (NewGWorld(&deep, 32, &bounds, NULL, NULL, 0) != noErr || NewGWorld(&indexed, 8, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	PixMapHandle from = GetGWorldPixMap(deep), to = GetGWorldPixMap(indexed);
	if (!LockPixels(from) || !LockPixels(to))
		return 1;
	unsigned char *base = (unsigned char *) GetPixBaseAddr(from);
	long rowBytes = (*from)->rowBytes & 0x3FFF;
	for (int y = 0; y < kSide; y++) {
		for (int x = 0; x < kSide; x++) {
			unsigned char *p = base + y * rowBytes + x * 4;
			p[0] = 0;
			p[1] = (unsigned char) x;
			p[2] = (unsigned char) y;
			p[3] = (unsigned char) (x ^ y);
		}
	}
	SetGWorld(indexed, NULL);

	UnsignedWide start, end;
	Microseconds(&start);
	CopyBits((BitMap *) *from, (BitMap *) *to, &bounds, &bounds, srcCopy, NULL);
	Microseconds(&end);
	unsigned long milliseconds = (end.lo - start.lo) / 1000;

	printf("%d colors: %lu ms\n", kSide * kSide, milliseconds);
	int failed = QDError() != noErr || milliseconds > kLimitMilliseconds;
	printf("%s\n", failed ? "FAIL" : "PASS");
	return failed;
}
