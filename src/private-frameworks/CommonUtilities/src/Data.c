// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_CUTReportingErrorDomain") = CFSTR("CUTReportingErrorDomain");
const CFStringRef stub_s0001 __asm__("_CUTWiFiManagerMaxMeasurementErrorKey") = CFSTR("CUTWiFiManagerMaxMeasurementErrorKey");
const CFStringRef stub_s0002 __asm__("_CUTWiFiManagerPMDurationKey") = CFSTR("CUTWiFiManagerPMDurationKey");
const CFStringRef stub_s0003 __asm__("_CUTWiFiManagerSSIDKey") = CFSTR("CUTWiFiManagerSSIDKey");
const CFStringRef stub_s0004 __asm__("_CUTWiFiManagerTotalDurationKey") = CFSTR("CUTWiFiManagerTotalDurationKey");
