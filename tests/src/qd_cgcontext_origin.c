/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The coordinates of the Quartz context of a QuickDraw port: x is the local x, y runs up with the lower left corner
// of the port at y = -(local y of its top), and SyncCGContextOriginWithPort follows a SetOrigin made while the context
// exists. i386 only. The expected values were observed black-box on Mac OS X 10.14.4 (i386).

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__
// Fills one unit square at (x, y) of the context and returns where it landed in the 4 x 6 pixels as col * 10 + row,
// or -1 when it left no pixel
static int whereFill(GWorldPtr g, CGContextRef c, int x, int y)
{
	PixMapHandle pm = GetPortPixMap(g);
	unsigned char* base = (unsigned char*) GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);
	memset(base, 0, rowBytes * 6);
	CGContextFillRect(c, CGRectMake(x, y, 1, 1));
	CGContextFlush(c);
	int found = -1;
	for (int row = 0; row < 6; row++)
		for (int col = 0; col < 4; col++)
			if (base[row * rowBytes + col * 4 + 1] == 0xFF)
				found = col * 10 + row;
	return found;
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw ports are 32-bit only)\n");
	return 0;
#else
	GWorldPtr g = NULL;
	Rect r = {200, 100, 206, 104};
	expect("NewGWorld", NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr);
	SetGWorld(g, NULL);
	CGContextRef c = NULL;
	expect("QDBeginCGContext", QDBeginCGContext(g, &c) == noErr);
	CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	expect("lower left corner of the port", whereFill(g, c, 100, -200) == 5);
	expect("top left corner of the port", whereFill(g, c, 100, -195) == 0);
	expect("top right corner of the port", whereFill(g, c, 103, -195) == 30);
	expect("outside of the port", whereFill(g, c, 0, 0) == -1);
	expect("SyncCGContextOriginWithPort", SyncCGContextOriginWithPort(c, g) == noErr);
	expect("sync without a change moves nothing", whereFill(g, c, 100, -200) == 5);

	// The origin changes while the context exists: it stays where it was until it is synchronized
	SetOrigin(5, 7);
	expect("the context ignores SetOrigin by itself", whereFill(g, c, 100, -200) == 5);
	expect("synchronizing after SetOrigin", SyncCGContextOriginWithPort(c, g) == noErr);
	expect("lower left corner after SetOrigin(5, 7)", whereFill(g, c, 5, -7) == 5);
	expect("top right corner after SetOrigin(5, 7)", whereFill(g, c, 8, -2) == 30);
	expect("the old place is outside now", whereFill(g, c, 100, -200) == -1);
	SetOrigin(-3, 2);
	expect("synchronizing after SetOrigin(-3, 2)", SyncCGContextOriginWithPort(c, g) == noErr);
	expect("lower left corner after SetOrigin(-3, 2)", whereFill(g, c, -3, -2) == 5);
	expect("a second synchronization changes nothing", SyncCGContextOriginWithPort(c, g) == noErr
			&& whereFill(g, c, -3, -2) == 5);
	expect("QDEndCGContext", QDEndCGContext(g, &c) == noErr && c == NULL);

	// A context made after SetOrigin starts out in step
	expect("QDBeginCGContext again", QDBeginCGContext(g, &c) == noErr);
	CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	expect("a new context follows the origin", whereFill(g, c, -3, -2) == 5);
	QDEndCGContext(g, &c);
	// CreateCGContextForPort: the context is the caller's to release; only 32-bit ports are served
	expect("CreateCGContextForPort", CreateCGContextForPort(g, &c) == noErr && c != NULL);
	CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	expect("its drawing is in the port's pixels", whereFill(g, c, -3, -2) == 5);
	CGContextRelease(c);
	expect("CreateCGContextForPort NULL", CreateCGContextForPort(NULL, &c) == paramErr && CreateCGContextForPort(g, NULL) == paramErr);
	GWorldPtr deep = NULL;
	expect("CreateCGContextForPort of 16 bits", NewGWorld(&deep, 16, &r, NULL, NULL, 0) == noErr
			&& CreateCGContextForPort(deep, &c) == cDepthErr);
	DisposeGWorld(deep);
	DisposeGWorld(g);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
