// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>

// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).
const CFStringRef stub_s0000 __asm__("_kCFURLBookmarkOriginalPathKey") = CFSTR("kCFURLBookmarkOriginalPathKey");
const CFStringRef stub_s0001 __asm__("_kCFURLBookmarkOriginalRelativePathComponentsArrayKey") = CFSTR("kCFURLBookmarkOriginalRelativePathComponentsArrayKey");
const CFStringRef stub_s0002 __asm__("_kCFURLBookmarkOriginalRelativePathKey") = CFSTR("kCFURLBookmarkOriginalRelativePathKey");
const CFStringRef stub_s0003 __asm__("_kCFURLBookmarkOriginalVolumeCreationDateKey") = CFSTR("kCFURLBookmarkOriginalVolumeCreationDateKey");
const CFStringRef stub_s0004 __asm__("_kCFURLBookmarkOriginalVolumeNameKey") = CFSTR("kCFURLBookmarkOriginalVolumeNameKey");
