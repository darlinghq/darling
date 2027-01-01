// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_COREPHONENUMBERS_SHIM_H
#define DARLING_COREPHONENUMBERS_SHIM_H

#include <CoreFoundation/CoreFoundation.h>

typedef const void *DarlingCFPhoneNumberRef;

extern DarlingCFPhoneNumberRef _Nullable CFPhoneNumberCreate(
	CFAllocatorRef _Nullable allocator,
	CFStringRef _Nullable number,
	CFStringRef _Nullable country
);

extern CFStringRef _Nullable CFPhoneNumberCopyFormattedRepresentation(
	DarlingCFPhoneNumberRef _Nonnull number
) CF_RETURNS_RETAINED;

static inline void DarlingCFPhoneNumberRelease(DarlingCFPhoneNumberRef _Nonnull ref)
{
	CFRelease(ref);
}

#endif
