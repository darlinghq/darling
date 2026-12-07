/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw cursors: black and white cursors (Cursor, SetCursor, GetCursor from 'CURS' resources), and ObscureCursor.
// Cursors are given to the window system through the cursor SPI of Core Graphics (CGSCursor.h), which draws them over
// the windows of the process. A QuickDraw cursor is 16 by 16 pixels: where the mask is set the pixel is the data's
// (black for a set bit, white for a clear one) and where it is clear the pixel shows what is behind it, which is how an
// image with an alpha channel does it. Reference: Inside Macintosh: Imaging With QuickDraw, "Cursors", and the QuickDraw
// Reference (Carbon).
#include <QD/QD.h>
#ifndef __LP64__
#include "QDPortPrivate.h"
#endif
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CGSCursor.h>

// The window system's "hidden until the mouse moves" flag of the cursor (CoreGraphics SPI, as AppKit's NSCursor uses it)
extern bool _CGSSetCursorHiddenUntilMouseMoves(bool flag);

// Hides the cursor until the mouse moves the next time.
void ObscureCursor(void)
{
	_CGSSetCursorHiddenUntilMouseMoves(true);
}

#ifndef __LP64__

#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <string.h>

// What the image of a cursor looks like at 16 by 16: premultiplied RGBA pixels
static CGImageRef imageOfCursor(const Cursor *c)
{
	static const uint32_t kBlack = 0xFF000000, kWhite = 0xFFFFFFFF;  // as little-endian ABGR-ordered words below
	uint32_t pixels[16 * 16];
	for (int y = 0; y < 16; y++) {
		unsigned short data = (unsigned short) c->data[y], mask = (unsigned short) c->mask[y];
		for (int x = 0; x < 16; x++) {
			unsigned bit = 0x8000u >> x;
			uint32_t px = 0;
			if (mask & bit)
				px = (data & bit) ? kBlack : kWhite;
			else if (data & bit)
				px = kBlack; // the pixel that QuickDraw inverts: black
			pixels[y * 16 + x] = px;
		}
	}
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 16, 16, 8, 16 * 4, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGColorSpaceRelease(space);
	if (!context)
		return NULL;
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return image;
}

void SetCursor(const Cursor *crsr)
{
	if (!crsr) {
		gQDError = paramErr;
		return;
	}
	CGImageRef image = imageOfCursor(crsr);
	CGSCursorRef cursor = image ? CGSCursorCreateWithImage(image, CGSizeMake(16, 16), CGPointMake(crsr->hotSpot.h, crsr->hotSpot.v)) : NULL;
	if (image)
		CGImageRelease(image);
	if (cursor) {
		CGSCursorSetCurrent(cursor);
		CGSCursorRelease(cursor);
	}
}

// The 'CURS' resource is 16 words of data, 16 of mask and the hot spot, all big-endian; the cursor is in the byte order of
// this machine in the handle that is returned. The handle belongs to the caller. NULL when there is no such resource.
CursHandle GetCursor(short cursorID)
{
	Handle res = GetResource('CURS', cursorID);
	if (!res || GetHandleSize(res) < 68)
		return NULL;
	const unsigned char *b = (const unsigned char *) *res;
	CursHandle h = (CursHandle) NewHandle(sizeof(Cursor));
	if (!h)
		return NULL;
	for (int i = 0; i < 16; i++) {
		(*h)->data[i] = (short) ((b[2 * i] << 8) | b[2 * i + 1]);
		(*h)->mask[i] = (short) ((b[32 + 2 * i] << 8) | b[32 + 2 * i + 1]);
	}
	(*h)->hotSpot.v = (short) ((b[64] << 8) | b[65]);
	(*h)->hotSpot.h = (short) ((b[66] << 8) | b[67]);
	return h;
}

#endif /* !__LP64__ */
