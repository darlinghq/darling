// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_ENCypherErrorDomain") = CFSTR("ENCypherErrorDomain");
const CFStringRef stub_s0001 __asm__("_ENGroupContextErrorDomain") = CFSTR("ENGroupContextErrorDomain");
const CFStringRef stub_s0002 __asm__("_ENGroupContextErrorItemKey") = CFSTR("ENGroupContextErrorItemKey");
const CFStringRef stub_s0003 __asm__("_ENGroupIDErrorDomain") = CFSTR("ENGroupIDErrorDomain");
