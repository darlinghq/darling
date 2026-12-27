// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_kNADLFlagIPC") = CFSTR("kNADLFlagIPC");
const CFStringRef stub_s0001 __asm__("_kNADLFlagIdentity") = CFSTR("kNADLFlagIdentity");
const CFStringRef stub_s0002 __asm__("_kNADLFlagKeychain") = CFSTR("kNADLFlagKeychain");
const CFStringRef stub_s0003 __asm__("_kNADLFlagMechTypes") = CFSTR("kNADLFlagMechTypes");
const CFStringRef stub_s0004 __asm__("_kNADLFlagNetFS") = CFSTR("kNADLFlagNetFS");
