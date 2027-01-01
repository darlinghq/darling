// Copyright (C) 2026 Lubos Dolezel

#include <CarbonCore/LowMem.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static void vector(void) {}

int main(void)
{
	SInt16 boot = LMGetBootDrive();
	SInt16 map = LMGetSysMap();
	LMSetBootDrive(boot + 1);
	LMSetSysMap(map + 1);
	Boolean changed = LMGetBootDrive() == boot + 1 && LMGetSysMap() == map + 1;
	LMSetBootDrive(boot);
	LMSetSysMap(map);
	CHECK(changed);

	char intl[64] = {0};
	Ptr before = LMGetIntlSpec();
	LMSetIntlSpec(intl);
	changed = LMGetIntlSpec() == intl;
	LMSetIntlSpec(before);
	CHECK(changed);

	Str31 name, sample = {31, 0x41};
	StringPtr live = LMGetCurApName();
	CHECK(live && live[0] <= 31);
	memcpy(name, live, 1 + live[0]);
	LMSetCurApName(sample);
	changed = LMGetCurApName() == live && memcmp(live, sample, sizeof(sample)) == 0;
	LMSetCurApName(name);
	CHECK(changed);

	Str15 saved, shortName = {15, 0x42};
	live = LMGetSysResName();
	CHECK(live && live[0] <= 15);
	memcpy(saved, live, 1 + live[0]);
	LMSetSysResName(shortName);
	changed = memcmp(LMGetSysResName(), shortName, sizeof(shortName)) == 0;
	LMSetSysResName(saved);
	CHECK(changed);

	live = LMGetFinderName();
	CHECK(live && live[0] <= 15);
	memcpy(saved, live, 1 + live[0]);
	LMSetFinderName(shortName);
	changed = memcmp(LMGetFinderName(), shortName, sizeof(shortName)) == 0;
	LMSetFinderName(saved);
	CHECK(changed);

	unsigned char scratch[8] = {0, 1, 2, 3, 4, 5, 6, 7};
	unsigned char oldScratch[sizeof(scratch)];
	memcpy(oldScratch, LMGetToolScratch(), sizeof(oldScratch));
	LMSetToolScratch(scratch);
	changed = memcmp(LMGetToolScratch(), scratch, sizeof(scratch)) == 0;
	LMSetToolScratch(oldScratch);
	CHECK(changed);

	UniversalProcPtr oldVector = LMGetLvl2DT(0);
	LMSetLvl2DT((UniversalProcPtr) vector, 0);
	changed = LMGetLvl2DT(0) == (UniversalProcPtr) vector;
	LMSetLvl2DT(oldVector, 0);
	CHECK(changed);
	return 0;
}
