// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The Carbon side of the Scrap Manager fixture (tests/m68k-classic/scrap1): `scrap_tool put TEXT` clears the scrap and puts TEXT on it as
// the 'TEXT' flavor; `scrap_tool get` prints the text of the scrap's 'TEXT' flavor (nothing when there is none). 32-bit Carbon.
// Build: guest-cc.sh -a i386 -o scrap_tool scrap_tool.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	ScrapRef scrap = NULL;

	if (argc >= 3 && strcmp(argv[1], "put") == 0) {
		if (ClearCurrentScrap() != noErr || GetCurrentScrap(&scrap) != noErr)
			return 1;
		return PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, (Size)strlen(argv[2]), argv[2]) != noErr;
	}
	if (argc >= 2 && strcmp(argv[1], "get") == 0) {
		Size size = 0;
		char buffer[256];

		if (GetCurrentScrap(&scrap) != noErr || GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) != noErr || size <= 0
			|| size >= (Size)sizeof buffer || GetScrapFlavorData(scrap, kScrapFlavorTypeText, &size, buffer) != noErr)
			return 0;
		buffer[size] = 0;
		puts(buffer);
		return 0;
	}
	fprintf(stderr, "usage: scrap_tool put TEXT | get\n");
	return 2;
}
