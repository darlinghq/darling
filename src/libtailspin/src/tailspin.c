/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * A placeholder with the four names of libtailspin that Xcode's debugger imports. The names and the version are in the
 * SDK's libtailspin.tbd. No Apple library was inspected or run for this. GUESS: that the options are CFStrings, their
 * values, and the result type of the function; its parameters are not known and ignored.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <errno.h>
#include <stdbool.h>

#define EXPORT __attribute__((visibility("default")))

EXPORT const CFStringRef TSPDumpOptions_CollectOsLogs = CFSTR("TSPDumpOptions_CollectOsLogs");
EXPORT const CFStringRef TSPDumpOptions_CollectOsSignposts = CFSTR("TSPDumpOptions_CollectOsSignposts");
EXPORT const CFStringRef TSPDumpOptions_ScrubOutput = CFSTR("TSPDumpOptions_ScrubOutput");

EXPORT bool tailspin_dump_output_with_options(void);

/* No trace is recorded, so there is none to write. The SDK also lists a name with _sync, so this one may call back when
   it is done on macOS; nothing is called here. */
bool tailspin_dump_output_with_options(void)
{
	errno = ENOTSUP;
	return false;
}
