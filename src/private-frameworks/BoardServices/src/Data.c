// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_BSServiceConnectionEndpointInstanceKey") = CFSTR("BSServiceConnectionEndpointInstanceKey");
const CFStringRef stub_s0001 __asm__("_BSServiceConnectionEndpointServiceKey") = CFSTR("BSServiceConnectionEndpointServiceKey");
const CFStringRef stub_s0002 __asm__("_BSServiceConnectionErrorDomain") = CFSTR("BSServiceConnectionErrorDomain");
const CFStringRef stub_s0003 __asm__("_BSServiceMethodNameErrorKey") = CFSTR("BSServiceMethodNameErrorKey");
