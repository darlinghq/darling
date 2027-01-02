// CFLAGS: -framework Carbon
//
// LoadScrap and UnloadScrap succeed and leave the scrap as it is. The Scrap Manager is 32-bit only: build for i386.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
#ifndef __LP64__
	ScrapRef scrap = NULL;
	char data[8] = "";
	Size size = sizeof data;

	if (ClearCurrentScrap() != noErr || GetCurrentScrap(&scrap) != noErr ||
	    PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, 4, "text") != noErr) {
		puts("FAIL: cannot fill the scrap");
		return 1;
	}
	if (UnloadScrap() != noErr || UnloadScrap() != noErr || LoadScrap() != noErr || LoadScrap() != noErr) {
		puts("FAIL: UnloadScrap or LoadScrap");
		return 1;
	}
	if (GetScrapFlavorData(scrap, kScrapFlavorTypeText, &size, data) != noErr || size != 4 || memcmp(data, "text", 4) != 0) {
		puts("FAIL: the scrap has changed");
		return 1;
	}
	puts("PASS");
	return 0;
#else
	puts("SKIP: there is no Scrap Manager on 64-bit");
	return 77;
#endif
}
