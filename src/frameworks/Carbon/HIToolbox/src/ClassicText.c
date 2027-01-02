/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Text in the system font on the classic screen. The Menu Manager of the classic Mac OS drew the menu bar and the menus in the
// system font, 12 points (Inside Macintosh volume I, Menu Manager; Macintosh Toolbox Essentials, "Menu Manager"), which was a
// bitmap font. Here QuickDraw measures and draws the text with TextFont(0) and TextSize(12), so that it is the bitmap font the
// resource chain has for family 0 (QDBitmapFont.c; a classic application has the System resources, ClassicSystem.rsrc), and the
// Menu Manager puts its pixels into its own Quartz bitmap. The characters are those of Mac OS Roman, and the Unicode characters
// the Menu Manager uses for its marks map to the control codes of the system font (Events.h: kCommandCharCode, kCheckCharCode,
// kDiamondCharCode), and the control character $14 of the title of the Apple menu (kAppleLogoCharCode) is the system font's own
// character of that code (the Apple logo's place, which the system font fills with Darling's logo). A string with another
// character is left to the caller (false).

#include <HIToolbox/Events.h>
#include <HIToolbox/MacWindows.h>
#include <CoreGraphics/CoreGraphics.h>
#include "HIToolboxInternal.h"
// A world for the system's own drawing, whose pixels take no room from the program's heap (QuickDraw, QDPorts.c)
extern QDErr _QDNewSystemGWorld(GWorldPtr* offscreenGWorld, short PixelDepth, const Rect* boundsRect);
#include <string.h>

#ifndef __LP64__

enum { kSystemFontSize = 12 };

// The text as a Pascal string of the system font's characters, false if a character has none
static bool systemFontText(CFStringRef text, Str255 out)
{
	CFIndex length = text ? CFStringGetLength(text) : 0;

	if (length > 255)
		return false;
	out[0] = (unsigned char) length;
	for (CFIndex i = 0; i < length; i++)
	{
		UniChar c = CFStringGetCharacterAtIndex(text, i);
		UInt8 byte = 0;
		CFIndex used = 0;

		switch (c)
		{
			case 0x2318: byte = kCommandCharCode; break;	// PLACE OF INTEREST SIGN, the Command key
			case 0x2713: byte = kCheckCharCode; break;		// CHECK MARK
			case 0x25C6: byte = kDiamondCharCode; break;	// BLACK DIAMOND
			case 0x14: byte = kAppleLogoCharCode; break;	// the control character of the Apple menu's title
			default:
				if (c < 0x20 || CFStringGetBytes(text, CFRangeMake(i, 1), kCFStringEncodingMacRoman, 0, false, &byte, 1, &used) != 1 ||
					used != 1)
					return false;
				break;
		}
		out[i + 1] = byte;
	}
	return true;
}

// Selects the system font in the current port
static void useSystemFont(UInt8 face)
{
	TextFont(0);	// the system font
	TextSize(kSystemFontSize);
	TextFace((Style) face);
}

bool _HIClassicTextWidth(CFStringRef text, UInt8 face, CGFloat* width)
{
	Str255 string;
	Rect one = { 0, 0, 1, 1 };
	GWorldPtr scratch = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;

	if (!systemFontText(text, string) || _QDNewSystemGWorld(&scratch, 32, &one) != noErr)
		return false;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(scratch, NULL);
	useSystemFont(face);
	*width = StringWidth(string);
	_HIRestorePortAndDevice(savedPort, savedDevice);
	DisposeGWorld(scratch);
	return true;
}

CGFloat _HIClassicTextHeight(void)
{
	Rect one = { 0, 0, 1, 1 };
	GWorldPtr scratch = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;
	FontInfo info;

	if (_QDNewSystemGWorld(&scratch, 32, &one) != noErr)
		return 0;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(scratch, NULL);
	useSystemFont(0);
	GetFontInfo(&info);
	_HIRestorePortAndDevice(savedPort, savedDevice);
	DisposeGWorld(scratch);
	return info.ascent + info.descent;
}

bool _HIClassicTextDraw(CGContextRef ctx, CFStringRef text, UInt8 face, CGFloat x, CGFloat midY, CGColorRef color, bool rightAligned)
{
	Str255 string;
	GWorldPtr scratch = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;
	Rect one = { 0, 0, 1, 1 };

	if (!systemFontText(text, string) || _QDNewSystemGWorld(&scratch, 32, &one) != noErr)
		return false;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(scratch, NULL);
	useSystemFont(face);

	FontInfo info;
	short width = StringWidth(string);

	GetFontInfo(&info);
	_HIRestorePortAndDevice(savedPort, savedDevice);
	DisposeGWorld(scratch);
	scratch = NULL;

	short height = (short) (info.ascent + info.descent);
	// an italic, outlined, shadowed or underlined text reaches beyond its width and descent
	short spill = face ? 4 : 0;
	Rect area = { 0, 0, (short) (height + spill), (short) (width + spill) };

	if (width <= 0 || height <= 0)
		return true;
	if (_QDNewSystemGWorld(&scratch, 32, &area) != noErr)
		return false;
	SetGWorld(scratch, NULL);
	useSystemFont(face);
	ForeColor(blackColor);
	BackColor(whiteColor);
	EraseRect(&area);
	MoveTo(0, info.ascent);
	DrawText(string, 1, string[0]);
	_HIRestorePortAndDevice(savedPort, savedDevice);

	// The baseline where the caller's Core Text line has it: the middle of the line plus half of the ascent minus the descent,
	// on a whole pixel
	CGFloat left = floor(rightAligned ? x - width : x), top = floor(midY + (info.ascent - info.descent) / 2.0) - info.ascent;
	PixMapHandle pixels = GetGWorldPixMap(scratch);
	const uint8_t* base = (const uint8_t*) GetPixBaseAddr(pixels);
	long rowBytes = GetPixRowBytes(pixels);

	CGContextSaveGState(ctx);
	CGContextSetFillColorWithColor(ctx, color);
	for (int y = 0; base && y < area.bottom; y++)
	{
		for (int column = 0; column < area.right; column++)
		{
			uint32_t pixel;

			memcpy(&pixel, base + (size_t) y * (size_t) rowBytes + (size_t) column * 4, 4);
			// an xRGB pixel: ink when its green is below the middle, whatever the byte order
			if (((pixel >> 8) & 0xFF) < 0x80)
				CGContextFillRect(ctx, CGRectMake(left + column, top + y, 1, 1));
		}
	}
	CGContextRestoreGState(ctx);
	DisposeGWorld(scratch);
	return true;
}

#else

bool _HIClassicTextWidth(CFStringRef text, UInt8 face, CGFloat* width)
{
	return false;
}

CGFloat _HIClassicTextHeight(void)
{
	return 0;
}

bool _HIClassicTextDraw(CGContextRef ctx, CFStringRef text, UInt8 face, CGFloat x, CGFloat midY, CGColorRef color, bool rightAligned)
{
	return false;
}

#endif
