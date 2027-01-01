// Copyright (C) 2027 Lubos Dolezel
//
// PMServerCreatePrinterList() hands back an array of the server's printers, empty without any (macOS 26.7.3), and
// never leaves the caller's variable as it was.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	CFArrayRef printers = NULL;

	CHECK(PMServerCreatePrinterList(kPMServerLocal, &printers) == noErr);
	CHECK(printers != NULL);
	if (printers != NULL)
	{
		CHECK(CFGetTypeID(printers) == CFArrayGetTypeID());
		for (CFIndex i = 0; i < CFArrayGetCount(printers); i++)
			CHECK(CFGetTypeID(CFArrayGetValueAtIndex(printers, i)) == PMPrinterTypeID());
		CFRelease(printers);
	}
	// Darling: an error instead of a crash on a NULL pointer
	CHECK(PMServerCreatePrinterList(kPMServerLocal, NULL) == kPMInvalidParameter);

	if (g_failures == 0)
		puts("PASS");
	return g_failures != 0;
}
