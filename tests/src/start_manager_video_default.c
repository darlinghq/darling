// Copyright (C) 2026 Lubos Dolezel
//
// GetVideoDefault and SetVideoDefault of the Start Manager (Inside Macintosh: Operating System Utilities, Start Manager, "The Default
// Video Device Parameter Block"): with nothing set the default is slot 0, "no default video device"; what SetVideoDefault is given is what
// GetVideoDefault returns; a NULL parameter block is ignored.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the Start Manager calls: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	DefVideoRec rec = { 55, 66 };

	CHECK(sizeof(DefVideoRec) == 2);
	GetVideoDefault(&rec);
	CHECK(rec.sdSlot == 0 && rec.sdSResource == 0);
	rec.sdSlot = 12;
	rec.sdSResource = 129;
	SetVideoDefault(&rec);
	rec.sdSlot = 0;
	rec.sdSResource = 0;
	GetVideoDefault(&rec);
	CHECK(rec.sdSlot == 12 && (unsigned char) rec.sdSResource == 129);
	GetVideoDefault(NULL);
	SetVideoDefault(NULL);
	GetVideoDefault(&rec);
	CHECK(rec.sdSlot == 12);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
