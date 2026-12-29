// Copyright (C) 2026 Darling Developers
//
// PrintCore _PMLog and PMPrinterCopyPrinterUUID (imported by Print Center.app).

#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	PMPrintSession session = NULL;
	PMPrinter printer = NULL;
	CFStringRef sentinel = (CFStringRef)(uintptr_t)0xdeadbeef;
	CFStringRef out = sentinel;

	CHECK(PMCreateSession(&session) == noErr && session != NULL);
	CHECK(PMSessionGetCurrentPrinter(session, &printer) == noErr && printer != NULL);

	CHECK(PMPrinterCopyPrinterUUID(printer, &out) == kPMGeneralError);
	CHECK(out == NULL);

	// Deliberate Darling divergence from macOS (which SIGSEGVs on NULL printer):
	// matches PMPrinterGetPaperList parameter validation.
	out = sentinel;
	CHECK(PMPrinterCopyPrinterUUID(NULL, &out) == kPMInvalidParameter);
	CHECK(out == NULL);
	out = sentinel;
	CHECK(PMPrinterCopyPrinterUUID((PMPrinter)CFSTR("not-a-printer"), &out) == kPMInvalidParameter);
	CHECK(out == NULL);
	CHECK(PMPrinterCopyPrinterUUID(printer, NULL) == kPMInvalidParameter);

	void *log1 = _PMLog();
	void *log2 = _PMLog();
	void *(*pmlog_arg)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "_PMLog");
	CHECK(log1 != NULL);
	CHECK(log1 == log2);
	CHECK(pmlog_arg != NULL);
	if (pmlog_arg != NULL)
		CHECK(pmlog_arg("probe") == log1);

	PMRelease(session);
	printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
