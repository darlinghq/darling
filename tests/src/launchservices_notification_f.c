/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Guest test: only checks that _LSScheduleNotificationFunctionOnQueue_f exists and that
 * calling it returns. For Darling only: on macOS a call without arguments passes garbage.
 * Marker: appsyms-ls-notify-f-1.
 */
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
	/* Its signature is unknown, so it is called without arguments. */
	void (*schedule)(void) = lib ? (void (*)(void)) dlsym(lib, "_LSScheduleNotificationFunctionOnQueue_f") : NULL;
	if (!schedule) {
		printf("FAIL _LSScheduleNotificationFunctionOnQueue_f\n");
		return 1;
	}
	schedule();
	printf("PASS: appsyms-ls-notify-f-1\n");
	return 0;
}
