/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef UNIVERSAL_DRAG_SHIMS_H
#define UNIVERSAL_DRAG_SHIMS_H

#include <CoreFoundation/CFBase.h>

typedef struct OpaqueCoreDrag {
	int _reserved;
} OpaqueCoreDrag;

typedef struct CF_BRIDGED_TYPE(id) __CFPasteboard *CFPasteboardRef;

#endif
