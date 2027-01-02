/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Application-wide and port-local QuickDraw text rendering state. The public calls are exported on every Darling
// architecture so that umbrella-framework lookup has a consistent surface; QuickDraw ports and drawing remain a
// 32-bit facility, as they are on macOS.

#include <QD/QD.h>
#include <string.h>

#ifndef __LP64__
#include "QDPortPrivate.h"
#endif

// QUIRK: a new process starts with antialiasing enabled at 12 points, and a requested minimum below one is stored as one.
// The public documentation leaves both cases unspecified. Evidence: black-box observation on Mac OS X 10.14.4 i386
// (tier 2), mac148_qd_probe.py. Test: tests/src/qd_text_antialiasing.c.
static Boolean gAntialiasEnabled = true;
static SInt16 gAntialiasMinimum = 12;
static UInt32 gTextFlags;

Boolean IsAntiAliasedTextEnabled(SInt16 *oMinFontSize)
{
	if (oMinFontSize)
		*oMinFontSize = gAntialiasMinimum;
	return gAntialiasEnabled;
}

OSStatus SetAntiAliasedTextEnabled(Boolean iEnable, SInt16 iMinFontSize)
{
	gAntialiasEnabled = iEnable != false;
	gAntialiasMinimum = iMinFontSize < 1 ? 1 : iMinFontSize;
	return noErr;
}

static UInt32 swapFlags(UInt32 *slot, UInt32 newFlags)
{
	UInt32 previous = *slot;
	if (newFlags != kQDDontChangeFlags)
		*slot = newFlags;
	return previous;
}

UInt32 QDSwapTextFlags(UInt32 newFlags)
{
	// QUIRK: bits outside kQDSupportedFlags are retained and returned even though they have no rendering effect.
	// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2), mac148_qd_probe.py.
	// Test: tests/src/qd_text_antialiasing.c (unsupported_text_flag_round_trips).
	return swapFlags(&gTextFlags, newFlags);
}

UInt32 SwapQDTextFlags(UInt32 newFlags)
{
	return QDSwapTextFlags(newFlags);
}

UInt32 QDSwapPortTextFlags(CGrafPtr port, UInt32 newFlags)
{
#ifndef __LP64__
	struct QDPort *resolved = PORT_FROM(port ? port : gCurrentPort);
	if (resolved && QDPortIsLive(resolved)) {
		UInt32 previous = resolved->textFlagsOverride ? resolved->textFlags : gTextFlags;
		if (newFlags != kQDDontChangeFlags) {
			resolved->textFlags = newFlags;
			resolved->textFlagsOverride = true;
		}
		return previous;
	}
#else
	(void)port;
#endif
	// There is no port-local state without a live QuickDraw port. A 64-bit caller can still query and exchange the
	// compatibility process state, but no 64-bit QuickDraw drawing operation consumes it.
	return swapFlags(&gTextFlags, newFlags);
}

#ifndef __LP64__
Boolean QDTextShouldAntialias(const struct QDPort *port)
{
	short pointSize = port && port->txSize > 0 ? port->txSize : 12;
	return gAntialiasEnabled && pointSize >= gAntialiasMinimum;
}
#else
// QuickDraw did not support 64-bit drawing. These two compatibility exports avoid claiming success for work that
// requires a current QuickDraw port while still allowing old umbrella-framework symbol checks to complete.
void QDTextBounds(short byteCount, const void *textAddr, Rect *bounds)
{
	(void)byteCount;
	(void)textAddr;
	if (bounds)
		memset(bounds, 0, sizeof(*bounds));
}

OSErr FetchFontInfo(SInt16 fontID, SInt16 fontSize, SInt16 fontStyle, FontInfo *info)
{
	(void)fontID;
	(void)fontSize;
	(void)fontStyle;
	if (info)
		memset(info, 0, sizeof(*info));
	return unimpErr;
}
#endif
