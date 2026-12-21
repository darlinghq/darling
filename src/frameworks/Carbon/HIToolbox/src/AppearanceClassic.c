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
#include <CarbonCore/MixedModeCallable.h>
#include "HIToolboxPrivate.h"
#include "HIToolboxInternal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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
	size_t n = CGColorGetNumberOfComponents(color);
	if (n == 2)
		rgba[0] = rgba[1] = rgba[2] = comp[0];
	else
		rgba[0] = comp[0], rgba[1] = comp[1], rgba[2] = comp[2];
	rgba[3] = comp[n - 1];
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

// The drawing state of a port: what the reference lists for NormalizeThemeDrawingState (the pen, the colors, the background
// pattern and the text mode) with the text font, size and face. GetThemeDrawingState() copies it out of the current port into a block
// that the program owns, SetThemeDrawingState() puts it back in the current port.
struct OpaqueThemeDrawingState
{
	PenState pen;
	RGBColor fore, back;
	PixPatHandle backPat;
	short textFont, textSize, textMode;
	Style textFace;
};

void GetPort(GrafPtr *port);

OSStatus GetThemeDrawingState(ThemeDrawingState *outState)
{
	if (outState == NULL)
		return paramErr;
	ThemeDrawingState state = calloc(1, sizeof *state);
	GrafPtr port;
	if (state == NULL)
		return memFullErr;
	GetPort(&port);
	GetPenState(&state->pen);
	GetForeColor(&state->fore);
	GetBackColor(&state->back);
	state->backPat = NewPixPat();
	if (state->backPat != NULL)
		GetPortBackPixPat((CGrafPtr) port, state->backPat);
	state->textFont = GetPortTextFont((CGrafPtr) port);
	state->textSize = GetPortTextSize((CGrafPtr) port);
	state->textMode = GetPortTextMode((CGrafPtr) port);
	state->textFace = GetPortTextFace((CGrafPtr) port);
	*outState = state;
	return noErr;
}

OSStatus DisposeThemeDrawingState(ThemeDrawingState inState)
{
	if (inState == NULL)
		return paramErr;
	if (inState->backPat != NULL)
		DisposePixPat(inState->backPat);
	free(inState);
	return noErr;
}

OSStatus SetThemeDrawingState(ThemeDrawingState inState, Boolean inDisposeNow)
{
	GrafPtr port;
	if (inState == NULL)
		return paramErr;
	GetPort(&port);
	SetPenState(&inState->pen);
	RGBForeColor(&inState->fore);
	RGBBackColor(&inState->back);
	if (inState->backPat != NULL)
		SetPortBackPixPat((CGrafPtr) port, inState->backPat);
	TextFont(inState->textFont);
	TextSize(inState->textSize);
	TextFace(inState->textFace);
	TextMode(inState->textMode);
	return inDisposeNow ? DisposeThemeDrawingState(inState) : noErr;
}

// White background, a pen of 1 by 1 pixel with patCopy and a black pattern, text mode srcOr (the reference, NormalizeThemeDrawingState)
OSStatus NormalizeThemeDrawingState(void)
{
	Pattern white, black;
	RGBColor whiteColor = { 0xFFFF, 0xFFFF, 0xFFFF }, blackColor = { 0, 0, 0 };

	BackPat(GetQDGlobalsWhite(&white));
	RGBBackColor(&whiteColor);
	RGBForeColor(&blackColor);
	PenNormal();
	PenPat(GetQDGlobalsBlack(&black));
	TextMode(srcOr);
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

// The drawing calls act on the current port, in its coordinates and inside its clip: a CG context with y down from
// the top left of the port's bounds (as Dialogs.c does), clipped to the port's clip and visible regions and to the
// rectangle and a margin around it.
typedef OSStatus (*DrawProc)(CGContextRef context, CGRect rect, ThemeDrawState state, uintptr_t flag);

// Called for each rectangle of a region's part
typedef void (*RectVisitor)(CGContextRef context, CGRect rect, uintptr_t arg);

static void addPathRect(CGContextRef context, CGRect rect, uintptr_t arg)
{
	CGContextAddRect(context, rect);
}

// Calls visit for the rectangles of the part of area that lies in the region. The walk is local because QD's region
// decoder (QDClassicRegion.h) is private to QD/src, so exporting a rectangle list is a cross-framework change. The part
// is found by halving its bounding box until a piece is all in the region: a rectangular clip costs a few region
// operations, whatever its size. Returns whether any piece was visited.
static Boolean walkRegionRects(CGContextRef context, RgnHandle region, RgnHandle part, RgnHandle box, Rect area,
	RectVisitor visit, uintptr_t arg)
{
	RectRgn(part, &area);
	SectRgn(region, part, part);
	if (EmptyRgn(part))
		return false;
	Rect bounds;
	GetRegionBounds(part, &bounds);
	RectRgn(box, &bounds);
	DiffRgn(box, part, box);
	if (EmptyRgn(box))
	{
		visit(context, CGRectMake(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top), arg);
		return true;
	}
	int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
	Rect first = bounds, second = bounds;
	if (width >= height)
		first.right = second.left = bounds.left + width / 2;
	else
		first.bottom = second.top = bounds.top + height / 2;
	Boolean visited = walkRegionRects(context, region, part, box, first, visit, arg);
	return walkRegionRects(context, region, part, box, second, visit, arg) || visited;
}

// Clips the context to the region within area; false when none of area is left
static Boolean clipToRegion(CGContextRef context, RgnHandle region, RgnHandle part, RgnHandle box, Rect area)
{
	CGContextBeginPath(context);
	if (!walkRegionRects(context, region, part, box, area, addPathRect, 0))
		return false;
	CGContextClip(context);
	return true;
}

static short clampShort(int v)
{
	return v < -32768 ? -32768 : (v > 32767 ? 32767 : (short) v);
}

// The page of every draw routine says it draws only an active or an inactive element, and does not name the error
// for another state (GUESS C126: paramErr).
static OSStatus drawInPort(const Rect *rect, ThemeDrawState state, uintptr_t flag, int margin, DrawProc draw)
{
	if (rect == NULL || rect->right < rect->left || rect->bottom < rect->top)
		return paramErr;
	if (state != kThemeStateInactive && state != kThemeStateActive)
		return paramErr;
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return paramErr;
	RgnHandle visible = NewRgn(), clip = NewRgn(), part = NewRgn(), box = NewRgn();
	CGContextRef context = NULL;
	OSStatus status = memFullErr;
	if (visible != NULL && clip != NULL && part != NULL && box != NULL)
	{
		status = QDBeginCGContext(port, &context);
		if (status == noErr)
		{
			Rect bounds, area = { clampShort(rect->top - margin), clampShort(rect->left - margin), clampShort(rect->bottom + margin),
				clampShort(rect->right + margin) };
			GetPortBounds(port, &bounds);
			GetPortVisibleRegion(port, visible);
			GetPortClipRegion(port, clip);
			SectRgn(visible, clip, clip);
			CGContextSaveGState(context);
			CGContextTranslateCTM(context, -bounds.left, bounds.bottom);
			CGContextScaleCTM(context, 1, -1);
			CGRect r = CGRectMake(rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top);
			if (clipToRegion(context, clip, part, box, area))
			{
				CGContextClipToRect(context, CGRectInset(r, -margin, -margin));
				status = draw(context, r, state, flag);
			}
			CGContextRestoreGState(context);
			QDEndCGContext(port, &context);
		}
	}
	if (visible != NULL)
		DisposeRgn(visible);
	if (clip != NULL)
		DisposeRgn(clip);
	if (part != NULL)
		DisposeRgn(part);
	if (box != NULL)
		DisposeRgn(box);
	return status;
}

// Clips to the ring between a rectangle and the same rectangle inset by a width (even-odd)
static void clipToRing(CGContextRef context, CGRect outer, CGFloat width)
{
	CGContextBeginPath(context);
	CGContextAddRect(context, outer);
	CGContextAddRect(context, CGRectInset(outer, width, width));
	CGContextEOClip(context);
}

static OSStatus drawFrame(CGContextRef context, CGRect r, HIThemeFrameKind kind, ThemeDrawState state)
{
	HIThemeFrameDrawInfo info = { 0, kind, state, false };
	return HIThemeDrawFrame(&r, &info, context, kHIThemeOrientationNormal);
}

// Drawn outside the rectangle (the pages of DrawThemeEditTextFrame and DrawThemeListBoxFrame): one pixel around it
static OSStatus drawEditText(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawFrame(context, CGRectInset(r, -1, -1), kHIThemeFrameTextFieldSquare, state);
}

static OSStatus drawListBox(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawFrame(context, CGRectInset(r, -1, -1), kHIThemeFrameListBox, state);
}

// The pages give no look for a modeless dialog frame: the square frame of the theme, inside the rectangle (GUESS C126)
static OSStatus drawModeless(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawFrame(context, r, kHIThemeFrameTextFieldSquare, state);
}

static OSStatus drawGroup(CGContextRef context, CGRect r, ThemeDrawState state, HIThemeGroupBoxKind kind)
{
	HIThemeGroupBoxDrawInfo info = { 0, state, kind };
	return HIThemeDrawGroupBox(&r, &info, context, kHIThemeOrientationNormal);
}

static OSStatus drawPrimary(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawGroup(context, r, state, kHIThemeGroupBoxKindPrimary);
}

static OSStatus drawSecondary(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawGroup(context, r, state, kHIThemeGroupBoxKindSecondary);
}

// A line along the long side of the rectangle: horizontal if it is wider than tall (the page of DrawThemeSeparator)
static OSStatus drawSeparator(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	HIThemeSeparatorDrawInfo info = { 0, state };
	return HIThemeDrawSeparator(&r, &info, context, kHIThemeOrientationNormal);
}

static OSStatus drawHeader(CGContextRef context, CGRect r, ThemeDrawState state, HIThemeHeaderKind kind)
{
	HIThemeHeaderDrawInfo info = { 0, state, kind };
	return HIThemeDrawHeader(&r, &info, context, kHIThemeOrientationNormal);
}

static OSStatus drawWindowHeader(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return drawHeader(context, r, state, kHIThemeHeaderKindWindow);
}

// Without a line on its bottom edge (the page of DrawThemeWindowListViewHeader): the theme's line is the last row
static OSStatus drawListViewHeader(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	CGContextClipToRect(context, CGRectMake(r.origin.x, r.origin.y, r.size.width, r.size.height - 1));
	return drawHeader(context, r, state, kHIThemeHeaderKindList);
}

static OSStatus drawPlacard(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	HIThemePlacardDrawInfo info = { 0, state };
	return HIThemeDrawPlacard(&r, &info, context, kHIThemeOrientationNormal);
}

// The frame of the well only, inside the rectangle; the center is white when the caller asks (the page of
// DrawThemeGenericWell does not say what false leaves, so it leaves what is there: GUESS C126)
static OSStatus drawWell(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t fillCenter)
{
	CGContextSaveGState(context);
	clipToRing(context, r, 2);
	HIThemeButtonDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.state = state;
	OSStatus status = HIThemeDrawGenericWell(&r, &info, context, kHIThemeOrientationNormal);
	CGContextRestoreGState(context);
	if (status == noErr && fillCenter)
	{
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextFillRect(context, CGRectInset(r, 2, 2));
	}
	return status;
}

struct ButtonDraw
{
	ThemeButtonKind kind;
	ThemeButtonDrawInfo info;
	CGRect label;
};

static OSStatus drawButton(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	struct ButtonDraw *button = (struct ButtonDraw *) arg;
	HIThemeButtonDrawInfo info;

	memset(&info, 0, sizeof(info));
	info.state = button->info.state;
	info.kind = button->kind;
	info.value = button->info.value;
	info.adornment = button->info.adornment;
	return HIThemeDrawButton(&r, &info, context, kHIThemeOrientationNormal, &button->label);
}

static OSStatus buttonCallbackClip(const Rect *bounds, GrafPtr *outPort, RgnHandle *outClip)
{
	GrafPtr port;
	RgnHandle oldClip = NULL, newClip = NULL;

	GetPort(&port);
	if (port == NULL)
		return paramErr;
	oldClip = NewRgn();
	newClip = NewRgn();
	if (oldClip == NULL || newClip == NULL)
	{
		if (oldClip != NULL)
			DisposeRgn(oldClip);
		if (newClip != NULL)
			DisposeRgn(newClip);
		return memFullErr;
	}
	GetClip(oldClip);
	RectRgn(newClip, bounds);
	SectRgn(newClip, oldClip, newClip);
	SetClip(newClip);
	DisposeRgn(newClip);
	*outPort = port;
	*outClip = oldClip;
	return noErr;
}

static void restoreButtonCallbackClip(GrafPtr port, RgnHandle clip)
{
	SetPort(port);
	SetClip(clip);
	DisposeRgn(clip);
}

static OSStatus callButtonErase(ThemeEraseUPP proc, const Rect *bounds, UInt32 data)
{
	GrafPtr port;
	RgnHandle clip;
	OSStatus status = buttonCallbackClip(bounds, &port, &clip);

	if (status == noErr)
	{
		SInt16 depth = GetPixDepth(GetPortPixMap(port));
		Boolean color = IsThemeInColor(depth, true);
		_MixedModeCallableProc(proc)(bounds, data, depth, color);
		restoreButtonCallbackClip(port, clip);
	}
	return status;
}

static OSStatus callButtonLabel(ThemeButtonDrawUPP proc, const Rect *bounds, ThemeButtonKind kind,
	const ThemeButtonDrawInfo *info, UInt32 data)
{
	GrafPtr port;
	RgnHandle clip;
	OSStatus status = buttonCallbackClip(bounds, &port, &clip);

	if (status == noErr)
	{
		SInt16 depth = GetPixDepth(GetPortPixMap(port));
		Boolean color = IsThemeInColor(depth, true);
		_MixedModeCallableProc(proc)(bounds, kind, info, data, depth, color);
		restoreButtonCallbackClip(port, clip);
	}
	return status;
}

// Draws the button background into the current QuickDraw port, erasing through the caller's UPP first and drawing
// its label through the other UPP in the content rectangle afterwards (Appearance Manager Reference, DrawThemeButton).
OSStatus DrawThemeButton(const Rect *inBounds, ThemeButtonKind inKind, const ThemeButtonDrawInfo *inNewInfo,
	const ThemeButtonDrawInfo *inPrevInfo, ThemeEraseUPP inEraseProc, ThemeButtonDrawUPP inLabelProc, UInt32 inUserData)
{
	(void) inPrevInfo;
	if (inBounds == NULL || inNewInfo == NULL || inBounds->right < inBounds->left || inBounds->bottom < inBounds->top
		|| inKind > kThemeRoundButtonHelp)
		return paramErr;
	if (inEraseProc != NULL)
	{
		OSStatus status = callButtonErase(inEraseProc, inBounds, inUserData);
		if (status != noErr)
			return status;
	}
	struct ButtonDraw button = { inKind, *inNewInfo, CGRectZero };
	OSStatus status = drawInPort(inBounds, kThemeStateActive, (uintptr_t) &button, 5, drawButton);
	if ((status != noErr && status != cDepthErr) || inLabelProc == NULL)
		return status;
	Rect label = { clampShort((int) button.label.origin.y), clampShort((int) button.label.origin.x),
		clampShort((int) (button.label.origin.y + button.label.size.height)),
		clampShort((int) (button.label.origin.x + button.label.size.width)) };
	if (label.right <= label.left || label.bottom <= label.top)
		return status;
	OSStatus called = callButtonLabel(inLabelProc, &label, inKind, inNewInfo, inUserData);
	return called != noErr ? called : status;
}

// Draws the ring outside the rectangle, or erases it with the port's background color
static OSStatus drawFocus(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t hasFocus)
{
	CGRect outer = CGRectInset(r, -3, -3);
	CGContextBeginPath(context);
	CGContextAddRect(context, outer);
	CGContextAddRect(context, r);
	CGContextEOClip(context);
	if (hasFocus)
		return HIThemeDrawFocusRect(&r, true, context, kHIThemeOrientationNormal);
	RGBColor back;
	GetBackColor(&back);
	CGContextSetRGBFillColor(context, back.red / 65535.0, back.green / 65535.0, back.blue / 65535.0, 1);
	CGContextFillRect(context, outer);
	return noErr;
}

OSStatus DrawThemeEditTextFrame(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 2, drawEditText);
}

OSStatus DrawThemeListBoxFrame(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 2, drawListBox);
}

OSStatus DrawThemeFocusRect(const Rect *inRect, Boolean inHasFocus)
{
	return drawInPort(inRect, kThemeStateActive, inHasFocus, 3, drawFocus);
}

OSStatus DrawThemeGenericWell(const Rect *inRect, ThemeDrawState inState, Boolean inFillCenter)
{
	return drawInPort(inRect, inState, inFillCenter, 0, drawWell);
}

OSStatus DrawThemeModelessDialogFrame(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawModeless);
}

OSStatus DrawThemePrimaryGroup(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawPrimary);
}

OSStatus DrawThemeSecondaryGroup(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawSecondary);
}

OSStatus DrawThemeSeparator(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawSeparator);
}

OSStatus DrawThemeWindowHeader(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawWindowHeader);
}

OSStatus DrawThemeWindowListViewHeader(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawListViewHeader);
}

OSStatus DrawThemePlacard(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawPlacard);
}

// The page prints no height: the optimal one is the one the menu bar is laid out with, whether it is shown or not
OSStatus GetThemeMenuBarHeight(SInt16 *outHeight)
{
	if (outHeight == NULL)
		return paramErr;
	*outHeight = _HIMenuBarPreferredHeight();
	return noErr;
}

// The theme has one look for the normal and the selected bar and no rounded corners, so the square bit changes nothing
static OSStatus drawMenuBar(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t attributes)
{
	HIThemeMenuBarDrawInfo info = { 0, (ThemeMenuBarState) state, attributes };
	return HIThemeDrawMenuBarBackground(&r, &info, context, kHIThemeOrientationNormal);
}

// The rectangle is in global coordinates (the page); only normal (0) and selected (1) are legacy states, and the
// attribute the reference defines is the square bit (the page of the call says "reserved, pass 0": GUESS C130)
OSStatus DrawThemeMenuBarBackground(const Rect *inBounds, ThemeMenuBarState inState, UInt32 inAttributes)
{
	if (inBounds == NULL || (inAttributes & ~(UInt32) kThemeMenuSquareMenuBar) != 0)
		return paramErr;
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return paramErr;
	Rect local = *inBounds;
	QDGlobalToLocalRect(port, &local);
	return drawInPort(&local, inState, inAttributes, 0, drawMenuBar);
}

// HITheme's menu background reaches 4 above and below the menu rectangle it is given; the page says the background is
// drawn in the rectangle, which should contain the whole menu, so the theme gets the rectangle less that margin
static OSStatus drawMenuBackground(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t menuType)
{
	HIThemeMenuDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.menuType = (ThemeMenuType) menuType;
	CGFloat inner = r.size.height > 8 ? r.size.height - 8 : 0;
	CGRect menu = CGRectMake(r.origin.x, r.origin.y + (r.size.height - inner) / 2, r.size.width, inner);
	return HIThemeDrawMenuBackground(&menu, &info, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeMenuBackground(const Rect *inMenuRect, ThemeMenuType inMenuType)
{
	if (inMenuType != kThemeMenuTypePullDown && inMenuType != kThemeMenuTypePopUp && inMenuType != kThemeMenuTypeHierarchical)
		return paramErr;
	return drawInPort(inMenuRect, kThemeStateActive, inMenuType, 0, drawMenuBackground);
}

// The rectangle should be as high as GetThemeMenuSeparatorHeight says; the line is drawn in the middle of whatever is given
static OSStatus drawMenuSeparator(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	HIThemeMenuItemDrawInfo info = { 0, kThemeMenuItemPlain, kThemeMenuActive };
	return HIThemeDrawMenuSeparator(&r, &r, &info, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeMenuSeparator(const Rect *inItemRect)
{
	return drawInPort(inItemRect, kThemeStateActive, 0, 0, drawMenuSeparator);
}

struct FocusRegion
{
	RgnHandle region;
	Boolean hasFocus;
};

// The ring of one piece of the region: the theme's ring, or the port's background color over the margin it covers
static void focusPiece(CGContextRef context, CGRect piece, uintptr_t hasFocus)
{
	if (hasFocus)
	{
		HIThemeDrawFocusRect(&piece, true, context, kHIThemeOrientationNormal);
		return;
	}
	RGBColor back;
	GetBackColor(&back);
	CGContextSetRGBFillColor(context, back.red / 65535.0, back.green / 65535.0, back.blue / 65535.0, 1);
	CGContextFillRect(context, CGRectInset(piece, -3, -3));
}

// The ring lies outside the region: the context is clipped to the outside of its pieces (even-odd), then each piece
// draws its ring, so the rings of neighboring pieces do not show inside the region
static OSStatus drawFocusRegion(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct FocusRegion *focus = (const struct FocusRegion *) arg;
	RgnHandle part = NewRgn(), box = NewRgn();
	OSStatus status = memFullErr;
	if (part != NULL && box != NULL)
	{
		Rect bounds = { (short) r.origin.y, (short) r.origin.x, (short) (r.origin.y + r.size.height), (short) (r.origin.x + r.size.width) };
		CGContextBeginPath(context);
		CGContextAddRect(context, CGRectInset(r, -3, -3));
		walkRegionRects(context, focus->region, part, box, bounds, addPathRect, 0);
		CGContextEOClip(context);
		walkRegionRects(context, focus->region, part, box, bounds, focusPiece, focus->hasFocus);
		status = noErr;
	}
	if (part != NULL)
		DisposeRgn(part);
	if (box != NULL)
		DisposeRgn(box);
	return status;
}

// A ring around the region, outside it (as DrawThemeFocusRect's is outside its rectangle), or its erasure with the
// port's background color; the region is in the port's coordinates (GUESS C132)
OSStatus DrawThemeFocusRegion(RgnHandle inRegion, Boolean inHasFocus)
{
	if (inRegion == NULL)
		return paramErr;
	if (EmptyRgn(inRegion))
		return noErr;
	struct FocusRegion focus = { inRegion, inHasFocus };
	Rect bounds;
	GetRegionBounds(inRegion, &bounds);
	return drawInPort(&bounds, kThemeStateActive, (uintptr_t) &focus, 3, drawFocusRegion);
}

// The region DrawThemeMenuBackground fills: the rectangle, in the caller's coordinates (GUESS C133)
OSStatus GetThemeMenuBackgroundRegion(const Rect *inMenuRect, ThemeMenuType inMenuType, RgnHandle outRegion)
{
	if (inMenuRect == NULL || outRegion == NULL || inMenuRect->right < inMenuRect->left || inMenuRect->bottom < inMenuRect->top)
		return paramErr;
	if (inMenuType != kThemeMenuTypePullDown && inMenuType != kThemeMenuTypePopUp && inMenuType != kThemeMenuTypeHierarchical)
		return paramErr;
	RectRgn(outRegion, inMenuRect);
	return noErr;
}

// A ThemeMenuState of the reference: active 0, selected 1, disabled 2; the header's own constant for disabled (3) is
// taken as well (GUESS C134). The theme's constants are the same but for disabled.
static OSStatus themeMenuState(ThemeMenuState in, ThemeMenuState *out)
{
	switch (in)
	{
		case 0: *out = kThemeMenuActive; return noErr;
		case 1: *out = kThemeMenuSelected; return noErr;
		case 2:
		case kThemeMenuDisabled: *out = kThemeMenuDisabled; return noErr;
		default: return paramErr;
	}
}

typedef void (*MenuContentProc)(const Rect *inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData);

// Calls the program's drawing function as its page says: the rectangle it draws in, the port's depth, whether that is a
// color device, the caller's data; the port's clip is the content rectangle less what the port clips already, and the
// text color is the theme's for the state, in the port's depth (mode srcOr). The port, the clip, the color and the mode
// are put back after it. The UPP goes through _MixedModeCallableProc first: a PEF program gives a transition vector,
// which a direct call cannot run.
static OSStatus callContentProc(MenuContentProc proc, Rect content, ThemeTextColor color, UInt32 data)
{
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return paramErr;
	RgnHandle oldClip = NewRgn(), newClip = NewRgn();
	OSStatus status = memFullErr;
	if (oldClip != NULL && newClip != NULL)
	{
		SInt16 depth = GetPixDepth(GetPortPixMap(port));
		Boolean isColor = IsThemeInColor(depth, true);
		RGBColor fore;
		short mode = GetPortTextMode(port);
		GetForeColor(&fore);
		GetClip(oldClip);
		RectRgn(newClip, &content);
		SectRgn(newClip, oldClip, newClip);
		SetClip(newClip);
		status = SetThemeTextColor(color, depth, isColor);
		if (status == noErr)
		{
			TextMode(srcOr);
			_MixedModeCallableProc(proc)(&content, depth, isColor, (SInt32) data);
		}
		SetPort(port);
		TextMode(mode);
		RGBForeColor(&fore);
		SetClip(oldClip);
	}
	if (oldClip != NULL)
		DisposeRgn(oldClip);
	if (newClip != NULL)
		DisposeRgn(newClip);
	return status;
}

struct MenuTitle
{
	Rect title;
	ThemeMenuState state;
};

static OSStatus drawMenuTitle(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct MenuTitle *t = (const struct MenuTitle *) arg;
	HIThemeMenuBarDrawInfo bar = { 0, kThemeMenuBarNormal, 0 };
	OSStatus status = HIThemeDrawMenuBarBackground(&r, &bar, context, kHIThemeOrientationNormal);
	if (status != noErr)
		return status;
	CGRect title = CGRectMake(t->title.left, t->title.top, t->title.right - t->title.left, t->title.bottom - t->title.top);
	HIThemeMenuTitleDrawInfo info = { 0, t->state, 0, 0 };
	return HIThemeDrawMenuTitle(&r, &title, &info, context, kHIThemeOrientationNormal, NULL);
}

// Both rectangles are in global coordinates, as the menu bar's is for DrawThemeMenuBarBackground, and the title's top
// and bottom must be the bar's (the page). The bar is drawn, then the title's background, then the program's function
// in the title less its padding, if there is one. A title with no content to draw in does not call it (GUESS C134).
OSStatus DrawThemeMenuTitle(const Rect *inMenuBarRect, const Rect *inTitleRect, ThemeMenuState inState,
	UInt32 inAttributes, MenuTitleDrawingUPP inTitleProc, UInt32 inTitleData)
{
	ThemeMenuState state;
	if (inMenuBarRect == NULL || inTitleRect == NULL || inAttributes != 0 || themeMenuState(inState, &state) != noErr)
		return paramErr;
	if (inTitleRect->top != inMenuBarRect->top || inTitleRect->bottom != inMenuBarRect->bottom)
		return paramErr;
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return paramErr;
	Rect bar = *inMenuBarRect;
	struct MenuTitle title = { *inTitleRect, state };
	QDGlobalToLocalRect(port, &bar);
	QDGlobalToLocalRect(port, &title.title);
	OSStatus status = drawInPort(&bar, kThemeStateActive, (uintptr_t) &title, 0, drawMenuTitle);
	// A port with no Quartz context (cDepthErr) cannot show the background, but the program's text must still be drawn,
	// so the function is called and the depth status is returned after it (GUESS C126)
	if ((status != noErr && status != cDepthErr) || inTitleProc == NULL)
		return status;
	SInt16 extra;
	OSStatus extraStatus = GetThemeMenuTitleExtra(&extra, false);
	if (extraStatus != noErr)
		return extraStatus;
	Rect content = { title.title.top, (short) (title.title.left + extra / 2), title.title.bottom, (short) (title.title.right - extra / 2) };
	if (content.right <= content.left)
		return status;
	static const ThemeTextColor colors[] = { kThemeTextColorRootMenuActive, kThemeTextColorRootMenuSelected, kThemeTextColorRootMenuDisabled };
	OSStatus called = callContentProc(inTitleProc, content, colors[state == kThemeMenuDisabled ? 2 : state], inTitleData);
	return called != noErr ? called : status;
}

struct MenuItem
{
	Rect menu;
	ThemeMenuState state;
	ThemeMenuItemType type;
};

static OSStatus drawMenuItem(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct MenuItem *i = (const struct MenuItem *) arg;
	CGRect menu = CGRectMake(i->menu.left, i->menu.top, i->menu.right - i->menu.left, i->menu.bottom - i->menu.top);
	HIThemeMenuItemDrawInfo info = { 0, i->type, i->state };
	return HIThemeDrawMenuItem(&menu, &r, &info, context, kHIThemeOrientationNormal, NULL);
}

// Both rectangles are in the port's coordinates. The item's background (and the arrow of a hierarchical item) is drawn
// in the item rectangle, then the program's function is called in the item less GetThemeMenuItemExtra's padding,
// unless it is NIL or the item is a scroll arrow, which has no content (the page says to pass NIL). The page gives the
// padding only as a total (of the top and bottom, of the left and right): the height is taken half from each side, the
// whole width from the right, as the theme's width is the room of the submenu arrow there. The virtual top and bottom of the menu say where a scrolled menu really ends,
// which the theme's flat items do not show (GUESS C134).
OSStatus DrawThemeMenuItem(const Rect *inMenuRect, const Rect *inItemRect, SInt16 inVirtualMenuTop,
	SInt16 inVirtualMenuBottom, ThemeMenuState inState, ThemeMenuItemType inItemType, MenuItemDrawingUPP inDrawProc,
	UInt32 inUserData)
{
	ThemeMenuState state;
	if (inMenuRect == NULL || inItemRect == NULL || inItemType > kThemeMenuItemScrollDownArrow ||
		themeMenuState(inState, &state) != noErr)
		return paramErr;
	struct MenuItem item = { *inMenuRect, state, inItemType };
	OSStatus status = drawInPort(inItemRect, kThemeStateActive, (uintptr_t) &item, 0, drawMenuItem);
	// As for the title: with no Quartz context the function is still called and cDepthErr comes back after it (GUESS C126)
	if ((status != noErr && status != cDepthErr) || inDrawProc == NULL || inItemType == kThemeMenuItemScrollUpArrow ||
		inItemType == kThemeMenuItemScrollDownArrow)
		return status;
	SInt16 extraHeight, extraWidth;
	OSStatus extraStatus = GetThemeMenuItemExtra(inItemType, &extraHeight, &extraWidth);
	if (extraStatus != noErr)
		return extraStatus;
	Rect content = { (short) (inItemRect->top + extraHeight / 2), inItemRect->left, (short) (inItemRect->bottom - extraHeight / 2),
		(short) (inItemRect->right - extraWidth) };
	if (content.right <= content.left || content.bottom <= content.top)
		return status;
	static const ThemeTextColor colors[] = { kThemeTextColorMenuItemActive, kThemeTextColorMenuItemSelected, kThemeTextColorMenuItemDisabled };
	OSStatus called = callContentProc(inDrawProc, content, colors[state == kThemeMenuDisabled ? 2 : state], inUserData);
	return called != noErr ? called : status;
}

#endif
