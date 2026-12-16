// Copyright (C) 2026 Lubos Dolezel
//
// A Carbon (Mach-O) process has no System file in its resource chain: Mac OS X has none, and only the classic launcher
// (LaunchCFMApp) puts Darling's ClassicSystem.rsrc into the chain of a classic program. GetResource and Get1Resource
// must therefore not find what a classic System file holds: the Standard File dialog templates DLOG -3999 and -4000,
// the pattern list PAT# 0, the standard cursors, icons, keyboard layout and international resources.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void absent(ResType type, ResID id)
{
	Handle h = GetResource(type, id);

	if (h != NULL || ResError() != resNotFound)
		printf("FAIL: GetResource('%.4s', %d) gave %p, ResError %d\n", (char*) &(ResType){ __builtin_bswap32(type) }, id, (void*) h, ResError());
	g_failures += h != NULL || ResError() != resNotFound;
	h = Get1Resource(type, id);
	if (h != NULL)
		printf("FAIL: Get1Resource('%.4s', %d) gave %p\n", (char*) &(ResType){ __builtin_bswap32(type) }, id, (void*) h);
	g_failures += h != NULL;
}

int main(void)
{
	absent('DLOG', -3999);
	absent('DLOG', -4000);
	absent('PAT#', 0);
	absent('CURS', 1);
	absent('CURS', 4);
	absent('ICON', 0);
	absent('ICON', 2);
	absent('KCHR', 0);
	absent('itl0', 0);
	absent('itl1', 0);
	absent('itl2', 0);
	absent('itl4', 0);
	CHECK(Count1Resources('DLOG') == 0 && Count1Resources('PAT#') == 0);
	CHECK(CountResources('DLOG') == 0 && CountResources('PAT#') == 0);

	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
