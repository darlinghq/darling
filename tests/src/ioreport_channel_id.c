/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Guest test: only checks that IOReportChannelGetChannelID exists and that calling it
 * with NULL returns.
 * Marker: appsyms-ioreport-chid-1.
 */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
	void *lib = dlopen("/usr/lib/libIOReport.dylib", RTLD_NOW);
	uint64_t (*channelID)(const void *) = lib ? (uint64_t (*)(const void *)) dlsym(lib, "IOReportChannelGetChannelID") : NULL;
	if (!channelID) {
		printf("FAIL IOReportChannelGetChannelID\n");
		return 1;
	}
	channelID(NULL);
	printf("PASS: appsyms-ioreport-chid-1\n");
	return 0;
}
