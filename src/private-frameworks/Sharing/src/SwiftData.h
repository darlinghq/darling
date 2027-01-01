// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef SHARING_SWIFTDATA_H
#define SHARING_SWIFTDATA_H

// Swift metadata, descriptors, witness tables and similar are data: zero-filled, 8-aligned. The C name is a
// counter and the Mach-O name comes from the asm label, which clang emits verbatim.
#define SHARING_SWIFT_DATA(id, label) \
	char id[64] __asm__(label) __attribute__((aligned(8))) = {0};

#endif
