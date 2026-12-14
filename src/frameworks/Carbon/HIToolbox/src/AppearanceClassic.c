/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// The Appearance Manager 1.0.1 calls a classic program makes through QuickDraw: they act on the current port.
// Source: Inside Macintosh: Mac OS 8 Toolbox Reference (Appearance 1.0.2 edition), Appearance Manager chapter.

#ifndef __LP64__

#include <HIToolbox/HITheme.h>
#include <CarbonCore/MacErrors.h>
#include "HIToolboxPrivate.h"

// The reference names these codes appearance*Err; MacErrors.h has them as theme*Err
#define appearanceBadBrushIndexErr themeInvalidBrushErr
#define appearanceProcessRegisteredErr themeProcessRegisteredErr
#define appearanceProcessNotRegisteredErr themeProcessNotRegisteredErr
#define appearanceBadTextColorIndexErr themeBadTextColorErr
#define appearanceThemeHasNoAccents themeHasNoAccentsErr

static Boolean g_registered;

// Registration is a process flag only; the calls that register for the mapping of old definition functions are not served
OSStatus RegisterAppearanceClient(void)
{
	if (g_registered)
		return appearanceProcessRegisteredErr;
	g_registered = true;
	return noErr;
}

OSStatus UnregisterAppearanceClient(void)
{
	if (!g_registered)
		return appearanceProcessNotRegisteredErr;
	g_registered = false;
	return noErr;
}

// The colour for a port that shows only black and white (a depth of 1 or 2 bits, or a device that is not color): the
// one nearer in luminance. The reference does not print this rule.
static Boolean isBlackAndWhite(SInt16 depth, Boolean isColorDevice)
{
	return depth <= 2 || !isColorDevice;
}

static RGBColor toRGBColor(const CGFloat rgba[4], SInt16 depth, Boolean isColorDevice)
{
	CGFloat c[3] = { rgba[0], rgba[1], rgba[2] };
	if (isBlackAndWhite(depth, isColorDevice))
	{
		CGFloat white = (0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]) >= 0.5 ? 1 : 0;
		c[0] = c[1] = c[2] = white;
	}
	else
	{
		// QuickDraw colors are opaque: a translucent theme color shows as it does over a white window
		for (int i = 0; i < 3; i++)
			c[i] = c[i] * rgba[3] + (1 - rgba[3]);
	}
	RGBColor out;
	out.red = (UInt16) (c[0] * 65535 + 0.5);
	out.green = (UInt16) (c[1] * 65535 + 0.5);
	out.blue = (UInt16) (c[2] * 65535 + 0.5);
	return out;
}

// The brush is checked before the port changes, so a bad index leaves the colour alone
static OSStatus brushRGBColor(ThemeBrush brush, SInt16 depth, Boolean isColorDevice, RGBColor *out)
{
	CGColorRef color = NULL;
	if (HIThemeBrushCreateCGColor(brush, &color) != noErr)
		return appearanceBadBrushIndexErr;
	const CGFloat *comp = CGColorGetComponents(color);
	CGFloat rgba[4];
	if (CGColorGetNumberOfComponents(color) == 2)
		rgba[0] = rgba[1] = rgba[2] = comp[0];
	else
		rgba[0] = comp[0], rgba[1] = comp[1], rgba[2] = comp[2];
	rgba[3] = 1;
	*out = toRGBColor(rgba, depth, isColorDevice);
	CGColorRelease(color);
	return noErr;
}

// A pattern in the port overrides its colour; a solid one lets RGBBackColor and RGBForeColor show (the reference, SetThemeBackground)
OSStatus SetThemeBackground(ThemeBrush inBrush, SInt16 inDepth, Boolean inIsColorDevice)
{
	RGBColor color;
	OSStatus status = brushRGBColor(inBrush, inDepth, inIsColorDevice, &color);
	if (status != noErr)
		return status;
	Pattern white;
	BackPat(GetQDGlobalsWhite(&white));
	RGBBackColor(&color);
	return noErr;
}

OSStatus SetThemePen(ThemeBrush inBrush, SInt16 inDepth, Boolean inIsColorDevice)
{
	RGBColor color;
	OSStatus status = brushRGBColor(inBrush, inDepth, inIsColorDevice, &color);
	if (status != noErr)
		return status;
	Pattern black;
	PenPat(GetQDGlobalsBlack(&black));
	RGBForeColor(&color);
	return noErr;
}

// Appearance 1.0.1 defines text colors 1 to 38; the later ones of kThemeTextColor* and black and white are not printed
OSStatus SetThemeTextColor(ThemeTextColor inColor, SInt16 inDepth, Boolean inIsColorDevice)
{
	CGFloat rgba[4];
	if (inColor < kThemeTextColorDialogActive || inColor > kThemeTextColorPopupLabelInactive ||
		_HIThemeTextColorRGBA(inColor, rgba) != noErr)
		return appearanceBadTextColorIndexErr;
	RGBColor color = toRGBColor(rgba, inDepth, inIsColorDevice);
	RGBForeColor(&color);
	return noErr;
}

// Accent colors exist only for the platinum theme, and Darling's theme is Aqua
OSStatus GetThemeAccentColors(CTabHandle *outColors)
{
	if (outColors == NULL)
		return paramErr;
	*outColors = NULL;
	return appearanceThemeHasNoAccents;
}

#endif
