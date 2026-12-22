// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_kSCAppleTraceFileExtension") = CFSTR("kSCAppleTraceFileExtension");
const CFStringRef stub_s0001 __asm__("_kSignpostNotification_NoTimeout") = CFSTR("kSignpostNotification_NoTimeout");
