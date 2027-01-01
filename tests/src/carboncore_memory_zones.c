// Copyright (C) 2026 Lubos Dolezel

#include <CarbonCore/MacMemory.h>
#include <stdio.h>

int main(void)
{
	THz oldSystem = LMGetSysZone(), oldApplication = LMGetApplZone();
	long first[16], second[16];

	LMSetSysZone((THz) first);
	LMSetApplZone((THz) second);
	Boolean changed = LMGetSysZone() == (THz) first && LMGetApplZone() == (THz) second;
	LMSetSysZone(oldSystem);
	LMSetApplZone(oldApplication);
	if (!changed)
		fprintf(stderr, "heap zone accessors did not preserve their independent values\n");
	return !changed;
}
