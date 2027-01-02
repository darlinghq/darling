/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * SCDynamicStoreKeyCreateConsoleUser() returns the dynamic store key of the console user,
 * State:/Users/ConsoleUser (also what macOS 26.7.3 returns).
 */
#include <SystemConfiguration/SystemConfiguration.h>
#include <stdio.h>

int main(void)
{
	CFStringRef key = SCDynamicStoreKeyCreateConsoleUser(NULL);
	int ok = key != NULL && CFEqual(key, CFSTR("State:/Users/ConsoleUser"));

	if (key != NULL)
		CFRelease(key);
	printf(ok ? "ALL PASSED\n" : "FAILED 1\n");
	return !ok;
}
