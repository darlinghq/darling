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

// The Appearance Manager calls a program makes through QuickDraw: they act on the current port.
// Source: Inside Macintosh: Mac OS 8 Toolbox Reference (Appearance 1.0.2 edition), Appearance Manager chapter.

#ifndef __LP64__

#include <HIToolbox/HITheme.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CoreText/CoreText.h>
#include <HIServices/HIShape.h>
#include "HIToolboxPrivate.h"
#include "HIToolboxInternal.h"
#include <math.h>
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

// The background of an embedding element (a tab pane, a placard, a window header, a secondary group box) for what is drawn inside
// it (Appearance Manager Reference, ApplyThemeBackground). In this theme those elements have the color of the dialog behind them
// (HIThemeApplyBackground), active or inactive by the state; only the textured kind has a color of its own, the light gray of
// HIThemeDrawBackground. An unknown kind is a paramErr.
OSStatus ApplyThemeBackground(ThemeBackgroundKind inKind, const Rect *bounds, ThemeDrawState inState, SInt16 inDepth, Boolean inColorDev)
{
	if (inKind < kThemeBackgroundTabPane || inKind > kThemeBackgroundMetal || bounds == NULL)
		return paramErr;
	Boolean active = inState != kThemeStateInactive && inState != kThemeStateUnavailableInactive;
	if (inKind == kThemeBackgroundMetal)
	{
		CGFloat gray[4] = { active ? 0.80 : 0.90, active ? 0.80 : 0.90, active ? 0.80 : 0.90, 1 };
		RGBColor color = toRGBColor(gray, inDepth, inColorDev);
		Pattern white;
		BackPat(GetQDGlobalsWhite(&white));
		RGBBackColor(&color);
		return noErr;
	}
	return SetThemeBackground(active ? kThemeBrushDialogBackgroundActive : kThemeBrushDialogBackgroundInactive, inDepth, inColorDev);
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

// The pages say the draw routines take only an active or an inactive element; macOS takes more states.
// QUIRK: states 0, 7 and 8 (inactive, unavailable, unavailable inactive) give the inactive look and every other value
// the active one, with noErr; some calls differ (below). Black-box observation on Mac OS X 10.14.4 (i386, tier 2): the
// status of each call for states 0 to 10, 100 and above, and which states draw the same pixels.
// Test: tests/src/hitheme_appearance_draw.c
static ThemeDrawState activeOrInactive(ThemeDrawState state)
{
	return state == kThemeStateInactive || state == kThemeStateUnavailable || state == kThemeStateUnavailableInactive
		? kThemeStateInactive : kThemeStateActive;
}

// QUIRK: the edit text frame, the generic well and the popup arrow draw nothing when pressed (2), pressed down (3) or
// under the pointer (6), and return noErr. Evidence and test as for activeOrInactive().
static Boolean isBlankState(ThemeDrawState state)
{
	return state == kThemeStatePressed || state == kThemeStatePressedDown || state == kThemeStateRollover;
}

static OSStatus drawNothing(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	return noErr;
}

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
			CGContextTranslateCTM(context, 0, bounds.bottom - bounds.top);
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
	HIThemePlacardDrawInfo info = { 0, flag ? kThemeStatePressed : state };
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
	return drawInPort(inRect, activeOrInactive(inState), false, 2, isBlankState(inState) ? drawNothing : drawEditText);
}

OSStatus DrawThemeListBoxFrame(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 2, drawListBox);
}

OSStatus DrawThemeFocusRect(const Rect *inRect, Boolean inHasFocus)
{
	return drawInPort(inRect, kThemeStateActive, inHasFocus, 3, drawFocus);
}

OSStatus DrawThemeGenericWell(const Rect *inRect, ThemeDrawState inState, Boolean inFillCenter)
{
	return drawInPort(inRect, activeOrInactive(inState), inFillCenter, 0, isBlankState(inState) ? drawNothing : drawWell);
}

OSStatus DrawThemeModelessDialogFrame(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, inState, false, 0, drawModeless);
}

OSStatus DrawThemePrimaryGroup(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 0, drawPrimary);
}

OSStatus DrawThemeSecondaryGroup(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 0, drawSecondary);
}

OSStatus DrawThemeSeparator(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 0, drawSeparator);
}

OSStatus DrawThemeWindowHeader(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 0, drawWindowHeader);
}

OSStatus DrawThemeWindowListViewHeader(const Rect *inRect, ThemeDrawState inState)
{
	return drawInPort(inRect, activeOrInactive(inState), false, 0, drawListViewHeader);
}

// QUIRK: the placard looks pressed for states 2 and 3 and the same for every other one, inactive included.
// Evidence and test as for activeOrInactive().
OSStatus DrawThemePlacard(const Rect *inRect, ThemeDrawState inState)
{
	Boolean pressed = inState == kThemeStatePressed || inState == kThemeStatePressedDown;
	return drawInPort(inRect, kThemeStateActive, pressed, 0, drawPlacard);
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

// QUIRK: every state but normal (0) looks selected. Black-box observation on Mac OS X 10.14.4 (i386, tier 2): no state
// is refused. Test: tests/src/hitheme_appearance_menu.c
// QUIRK: the rectangle is in the current port's coordinates, not in global ones as the reference says. Observed
// black-box on Mac OS X 10.14.4 (i386, tier 2) in a window port away from the screen's corner and in an offscreen world
// with its origin moved; DrawThemeMenuTitle does the same. Test: tests/src/hitheme_appearance_menu.c. The attributes
// the reference reserves are not checked, as on 10.14.4; the square bit of its constants page is passed on (GUESS C130)
OSStatus DrawThemeMenuBarBackground(const Rect *inBounds, ThemeMenuBarState inState, UInt32 inAttributes)
{
	if (inBounds == NULL)
		return paramErr;
	return drawInPort(inBounds, inState == kThemeMenuBarNormal ? kThemeStateInactive : kThemeStateActive,
		inAttributes & kThemeMenuSquareMenuBar, 0, drawMenuBar);
}

// HITheme's menu background reaches this far above and below the menu rectangle it is given
enum { kMenuBackgroundMargin = 4 };

static OSStatus drawMenuBackground(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t menuType)
{
	HIThemeMenuDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.menuType = (ThemeMenuType) menuType;
	return HIThemeDrawMenuBackground(&r, &info, context, kHIThemeOrientationNormal);
}

// QUIRK: the background reaches 4 above and below the menu rectangle, although the reference says it is drawn in the
// rectangle. Black-box observation on Mac OS X 10.14.4 (i386, tier 2): pixels and region of rectangles of several
// heights. Test: tests/src/hitheme_appearance_region.c
OSStatus DrawThemeMenuBackground(const Rect *inMenuRect, ThemeMenuType inMenuType)
{
	if (inMenuType != kThemeMenuTypePullDown && inMenuType != kThemeMenuTypePopUp && inMenuType != kThemeMenuTypeHierarchical)
		return paramErr;
	return drawInPort(inMenuRect, kThemeStateActive, inMenuType, kMenuBackgroundMargin, drawMenuBackground);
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

// The region DrawThemeMenuBackground fills, in the caller's coordinates (GUESS C133): the rectangle and the margin
// above and below it (QUIRK, as for DrawThemeMenuBackground)
OSStatus GetThemeMenuBackgroundRegion(const Rect *inMenuRect, ThemeMenuType inMenuType, RgnHandle outRegion)
{
	if (inMenuRect == NULL || outRegion == NULL || inMenuRect->right < inMenuRect->left || inMenuRect->bottom < inMenuRect->top)
		return paramErr;
	if (inMenuType != kThemeMenuTypePullDown && inMenuType != kThemeMenuTypePopUp && inMenuType != kThemeMenuTypeHierarchical)
		return paramErr;
	Rect filled = { clampShort(inMenuRect->top - kMenuBackgroundMargin), inMenuRect->left,
		clampShort(inMenuRect->bottom + kMenuBackgroundMargin), inMenuRect->right };
	RectRgn(outRegion, &filled);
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
// color device, the caller's data; the port's clip is left as it is, or held to the rectangle given for it, and the
// text color is the theme's for the state, in the port's depth (mode srcOr). The port, the clip, the color and the mode
// are put back after it. The UPP goes through _MixedModeCallableProc first: a PEF program gives a transition vector,
// which a direct call cannot run.
static OSStatus callContentProc(MenuContentProc proc, Rect content, const Rect *clip, ThemeTextColor color, UInt32 data)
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
		if (clip != NULL)
		{
			RectRgn(newClip, clip);
			SectRgn(newClip, oldClip, newClip);
			SetClip(newClip);
		}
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
	CGRect title = CGRectMake(t->title.left, t->title.top, t->title.right - t->title.left, t->title.bottom - t->title.top);
	// Only the title's part of the bar is drawn: the bar and the other titles stay as they are
	HIThemeMenuBarDrawInfo bar = { 0, kThemeMenuBarNormal, 0 };
	OSStatus status = HIThemeDrawMenuBarBackground(&title, &bar, context, kHIThemeOrientationNormal);
	if (status != noErr)
		return status;
	HIThemeMenuTitleDrawInfo info = { 0, t->state, 0, 0 };
	return HIThemeDrawMenuTitle(&r, &title, &info, context, kHIThemeOrientationNormal, NULL);
}

// Both rectangles are in the port's coordinates, as the menu bar's is for DrawThemeMenuBarBackground, and the title's top
// and bottom must be the bar's (the page). The bar and title backgrounds are drawn in the title rectangle, then the
// program's function is called with the title less its padding, if there is one. A title with no content to draw in
// does not call it (GUESS C134).
// QUIRK: nothing outside the title rectangle is drawn, the function's clip is not narrowed, and the attributes 0 to 3
// are taken, bit 0 asking for the squished padding. Black-box observation on Mac OS X 10.14.4 (i386, tier 2).
// Test: tests/src/hitheme_appearance_menucb.c
OSStatus DrawThemeMenuTitle(const Rect *inMenuBarRect, const Rect *inTitleRect, ThemeMenuState inState,
	UInt32 inAttributes, MenuTitleDrawingUPP inTitleProc, UInt32 inTitleData)
{
	ThemeMenuState state;
	if (inMenuBarRect == NULL || inTitleRect == NULL || inAttributes > 3 || themeMenuState(inState, &state) != noErr)
		return paramErr;
	if (inTitleRect->top != inMenuBarRect->top || inTitleRect->bottom != inMenuBarRect->bottom)
		return paramErr;
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return paramErr;
	struct MenuTitle title = { *inTitleRect, state };
	OSStatus status = drawInPort(inMenuBarRect, kThemeStateActive, (uintptr_t) &title, 0, drawMenuTitle);
	// A port with no Quartz context (cDepthErr) cannot show the background, but the program's text must still be drawn,
	// so the function is called and the depth status is returned after it (GUESS C126)
	if ((status != noErr && status != cDepthErr) || inTitleProc == NULL)
		return status;
	short inset = (short) _HIThemeMenuTitleLabelInset((inAttributes & 1) != 0);
	Rect content = { title.title.top, (short) (title.title.left + inset), title.title.bottom, (short) (title.title.right - inset) };
	if (content.right <= content.left)
		return status;
	static const ThemeTextColor colors[] = { kThemeTextColorRootMenuActive, kThemeTextColorRootMenuSelected, kThemeTextColorRootMenuDisabled };
	OSStatus called = callContentProc(inTitleProc, content, NULL, colors[state == kThemeMenuDisabled ? 2 : state], inTitleData);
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
// in the item rectangle, then the program's function, if there is one, is called in the item less
// GetThemeMenuItemExtra's padding (for a scroll arrow too, although the page says to pass NIL there). The width is taken
// from the right, the room of the submenu arrow. The virtual top and bottom of the menu say where a scrolled menu really
// ends, which the theme's flat items do not show (GUESS C134).
// QUIRK: the content starts at the item's top and ends 2 above its bottom, although the page's padding reads as one
// point on each side. An item with an icon starts 1 below its top and ends 2 above its bottom, 3 when it is higher than
// 20. The function's clip is the item rectangle, not the content. The type is judged by its low byte, so the position
// and background bits are taken. Black-box observation on Mac OS X 10.14.4 (i386, tier 2): the rectangle passed to the
// function for heights 0 to 40. Test: tests/src/hitheme_appearance_menucb.c
OSStatus DrawThemeMenuItem(const Rect *inMenuRect, const Rect *inItemRect, SInt16 inVirtualMenuTop,
	SInt16 inVirtualMenuBottom, ThemeMenuState inState, ThemeMenuItemType inItemType, MenuItemDrawingUPP inDrawProc,
	UInt32 inUserData)
{
	ThemeMenuState state;
	if (inMenuRect == NULL || inItemRect == NULL || (inItemType & 0xff) > kThemeMenuItemScrollDownArrow ||
		themeMenuState(inState, &state) != noErr)
		return paramErr;
	struct MenuItem item = { *inMenuRect, state, inItemType };
	OSStatus status = drawInPort(inItemRect, kThemeStateActive, (uintptr_t) &item, 0, drawMenuItem);
	// As for the title: with no Quartz context the function is still called and cDepthErr comes back after it (GUESS C126)
	if ((status != noErr && status != cDepthErr) || inDrawProc == NULL)
		return status;
	SInt16 extraHeight, extraWidth;
	OSStatus extraStatus = GetThemeMenuItemExtra(inItemType, &extraHeight, &extraWidth);
	if (extraStatus != noErr)
		return extraStatus;
	Boolean icon = (inItemType & kThemeMenuItemHasIcon) != 0;
	int bottom = icon && inItemRect->bottom - inItemRect->top > 20 ? 3 : 2;
	Rect content = { (short) (inItemRect->top + (icon ? 1 : 0)), inItemRect->left, (short) (inItemRect->bottom - bottom),
		(short) (inItemRect->right - extraWidth) };
	if (content.right <= content.left || content.bottom <= content.top)
		return status;
	static const ThemeTextColor colors[] = { kThemeTextColorMenuItemActive, kThemeTextColorMenuItemSelected, kThemeTextColorMenuItemDisabled };
	OSStatus called = callContentProc(inDrawProc, content, inItemRect, colors[state == kThemeMenuDisabled ? 2 : state], inUserData);
	return called != noErr ? called : status;
}

// ---------------------------------------------------------------------------
// Theme text
// ---------------------------------------------------------------------------

// Source for the calls below: the Appearance Manager Reference (Carbon).

// The CTFont a ThemeFontID stands for, or NULL: the UI font of the theme (as HITheme's text calls use it), or for
// kThemeCurrentPortFont the font, size and style of the current port
static CTFontRef createThemeFont(ThemeFontID fontID)
{
	if (fontID != kThemeCurrentPortFont)
	{
		CTFontUIFontType type = HIThemeGetUIFontType(fontID);
		return type == kCTFontUIFontNone ? NULL : CTFontCreateUIFontForLanguage(type, 0, NULL);
	}
	GrafPtr port;
	GetPort(&port);
	if (port == NULL)
		return NULL;
	Str255 name;
	GetFontName(GetPortTextFont((CGrafPtr) port), name);
	short size = GetPortTextSize((CGrafPtr) port);
	CFStringRef family = CFStringCreateWithPascalString(kCFAllocatorDefault, name, kCFStringEncodingMacRoman);
	if (family == NULL)
		return NULL;
	CTFontRef font = CTFontCreateWithName(family, size > 0 ? size : 12, NULL);
	CFRelease(family);
	Style face = GetPortTextFace((CGrafPtr) port);
	CTFontSymbolicTraits traits = (face & bold ? kCTFontBoldTrait : 0) | (face & italic ? kCTFontItalicTrait : 0);
	if (font != NULL && traits != 0)
	{
		CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, NULL, traits, traits);
		if (styled != NULL)
		{
			CFRelease(font);
			font = styled;
		}
	}
	return font;
}

// A text info that names the font by its CTFont, which the caller releases
static OSStatus themeTextInfo(ThemeFontID fontID, ThemeDrawState state, HIThemeTextInfo *info)
{
	memset(info, 0, sizeof(*info));
	info->version = kHIThemeTextInfoVersionOne;
	info->state = state;
	info->fontID = kThemeSpecifiedFont;
	info->horizontalFlushness = kHIThemeTextHorizontalFlushLeft;
	info->verticalFlushness = kHIThemeTextVerticalFlushTop;
	info->truncationPosition = kHIThemeTextTruncationNone;
	info->font = createThemeFont(fontID);
	return info->font != NULL ? noErr : paramErr;
}

OSStatus GetThemeFont(ThemeFontID inFontID, ScriptCode inScript, Str255 outFontName, SInt16 *outFontSize, Style *outStyle)
{
	(void) inScript; // the theme has the same fonts for every script
	CTFontRef font = createThemeFont(inFontID);
	if (font == NULL)
		return paramErr;
	OSStatus status = noErr;
	if (outFontName != NULL)
	{
		CFStringRef family = CTFontCopyFamilyName(font);
		if (family == NULL || !CFStringGetPascalString(family, outFontName, 256, kCFStringEncodingMacRoman))
			status = paramErr;
		if (family != NULL)
			CFRelease(family);
	}
	if (outFontSize != NULL)
		*outFontSize = (SInt16) (CTFontGetSize(font) + 0.5);
	if (outStyle != NULL)
	{
		CTFontSymbolicTraits traits = CTFontGetSymbolicTraits(font);
		*outStyle = (traits & kCTFontBoldTrait ? bold : normal) | (traits & kCTFontItalicTrait ? italic : normal);
	}
	CFRelease(font);
	return status;
}

OSStatus UseThemeFont(ThemeFontID inFontID, ScriptCode inScript)
{
	Str255 name;
	SInt16 size;
	Style style;
	OSStatus status = GetThemeFont(inFontID, inScript, name, &size, &style);
	if (status != noErr)
		return status;
	short family = 0; // the system font, if the family has no QuickDraw number
	GetFNum(name, &family);
	TextFont(family);
	TextSize(size);
	TextFace(style);
	return noErr;
}

OSStatus GetThemeTextDimensions(CFStringRef inString, ThemeFontID inFontID, ThemeDrawState inState,
	Boolean inWrapToWidth, Point *ioBounds, SInt16 *outBaseline)
{
	if (inString == NULL || ioBounds == NULL || (inWrapToWidth && ioBounds->h <= 0))
		return paramErr;
	HIThemeTextInfo info;
	OSStatus status = themeTextInfo(inFontID, inState, &info);
	if (status != noErr)
		return status;
	CGFloat width, height, baseline;
	status = HIThemeGetTextDimensions(inString, inWrapToWidth ? ioBounds->h : 0, &info, &width, &height, &baseline);
	CFRelease(info.font);
	if (status != noErr)
		return status;
	ioBounds->v = clampShort((int) height);
	if (!inWrapToWidth)
		ioBounds->h = clampShort((int) width);
	// From the bottom edge of the last line to the baseline of the first: negative
	if (outBaseline != NULL)
		*outBaseline = clampShort((int) (baseline - height));
	return noErr;
}

OSStatus DrawThemeTextBox(CFStringRef inString, ThemeFontID inFontID, ThemeDrawState inState, Boolean inWrapToWidth,
	const Rect *inBoundingBox, SInt16 inJust, CGContextRef inContext)
{
	if (inString == NULL || inBoundingBox == NULL || inBoundingBox->right < inBoundingBox->left ||
		inBoundingBox->bottom < inBoundingBox->top)
		return paramErr;
	HIThemeTextInfo info;
	OSStatus status = themeTextInfo(inFontID, inState, &info);
	if (status != noErr)
		return status;
	// teJustCenter is 1 and teJustRight -1; the others are flush left
	if (inJust == 1)
		info.horizontalFlushness = kHIThemeTextHorizontalFlushCenter;
	else if (inJust == -1)
		info.horizontalFlushness = kHIThemeTextHorizontalFlushRight;

	CGRect box = CGRectMake(inBoundingBox->left, inBoundingBox->top, inBoundingBox->right - inBoundingBox->left,
		inBoundingBox->bottom - inBoundingBox->top);
	CGFloat wrap = inWrapToWidth ? box.size.width : 0;
	GrafPtr port;
	GetPort(&port);
	if (inContext != NULL)
	{
		// The reference draws in the context's fill color. A context flipped to have y down takes the rectangle as
		// it is; one with y up has it measured from the bottom of the port (GUESS TH2).
		HIThemeOrientation orientation = kHIThemeOrientationNormal;
		if (CGContextGetCTM(inContext).d > 0)
		{
			orientation = kHIThemeOrientationInverted;
			if (port != NULL)
			{
				Rect bounds;
				GetPortBounds(port, &bounds);
				box.origin.y = (bounds.bottom - bounds.top) - inBoundingBox->bottom;
			}
		}
		status = _HIThemeDrawTextBoxWithColor(inString, &box, &info, inContext, orientation, NULL, wrap);
	}
	else if (port == NULL)
		status = paramErr;
	else
	{
		RGBColor fore;
		GetForeColor(&fore);
		CGFloat rgb[3] = { fore.red / 65535.0, fore.green / 65535.0, fore.blue / 65535.0 };
		// grayishTextOr mode dims the text: halfway to white (GUESS TH3)
		if (GetPortTextMode((CGrafPtr) port) == grayishTextOr)
			for (int i = 0; i < 3; i++)
				rgb[i] = (rgb[i] + 1) / 2;
		CGContextRef context = NULL;
		status = QDBeginCGContext(port, &context);
		if (status == noErr)
		{
			Rect bounds;
			GetPortBounds(port, &bounds);
			RgnHandle visible = NewRgn(), clip = NewRgn(), part = NewRgn(), scratch = NewRgn();
			status = memFullErr;
			if (visible != NULL && clip != NULL && part != NULL && scratch != NULL)
			{
				GetPortVisibleRegion(port, visible);
				GetPortClipRegion(port, clip);
				SectRgn(visible, clip, clip);
				CGContextSaveGState(context);
				CGContextTranslateCTM(context, 0, bounds.bottom - bounds.top);
				CGContextScaleCTM(context, 1, -1);
				status = noErr;
				if (clipToRegion(context, clip, part, scratch, *inBoundingBox))
				{
					CGColorRef color = CGColorCreateGenericRGB(rgb[0], rgb[1], rgb[2], 1);
					status = _HIThemeDrawTextBoxWithColor(inString, &box, &info, context, kHIThemeOrientationNormal,
						color, wrap);
					CGColorRelease(color);
				}
				CGContextRestoreGState(context);
			}
			if (visible != NULL)
				DisposeRgn(visible);
			if (clip != NULL)
				DisposeRgn(clip);
			if (part != NULL)
				DisposeRgn(part);
			if (scratch != NULL)
				DisposeRgn(scratch);
			QDEndCGContext(port, &context);
		}
	}
	CFRelease(info.font);
	return status;
}

static CGFloat textWidth(CFStringRef string, HIThemeTextInfo *info)
{
	CGFloat width = 0;
	HIThemeGetTextDimensions(string, 0, info, &width, NULL, NULL);
	return width;
}

// The string cut to "keep" UTF-16 units plus an ellipsis, without splitting a composed character
static CFStringRef createTruncated(CFStringRef string, CFIndex keep, Boolean middle)
{
	CFIndex length = CFStringGetLength(string);
	CFIndex head = middle ? (keep + 1) / 2 : keep;
	CFIndex tail = keep - head;
	if (head > 0 && head < length)
		head = CFStringGetRangeOfComposedCharactersAtIndex(string, head).location;
	CFIndex tailStart = length - tail;
	if (tail > 0 && tailStart > 0)
	{
		CFRange cluster = CFStringGetRangeOfComposedCharactersAtIndex(string, tailStart);
		if (cluster.location < tailStart)
			tailStart = cluster.location + cluster.length;
	}
	CFMutableStringRef result = CFStringCreateMutable(kCFAllocatorDefault, 0);
	CFStringRef first = CFStringCreateWithSubstring(kCFAllocatorDefault, string, CFRangeMake(0, head));
	CFStringRef last = CFStringCreateWithSubstring(kCFAllocatorDefault, string, CFRangeMake(tailStart, length - tailStart));
	const UniChar ellipsis = 0x2026;
	CFStringAppend(result, first);
	CFStringAppendCharacters(result, &ellipsis, 1);
	CFStringAppend(result, last);
	CFRelease(first);
	CFRelease(last);
	return result;
}

OSStatus TruncateThemeText(CFMutableStringRef inString, ThemeFontID inFontID, ThemeDrawState inState,
	SInt16 inPixelWidthLimit, TruncCode inTruncWhere, Boolean *outTruncated)
{
	if (inString == NULL || inPixelWidthLimit < 0 || (inTruncWhere != truncEnd && inTruncWhere != truncMiddle))
		return paramErr;
	HIThemeTextInfo info;
	OSStatus status = themeTextInfo(inFontID, inState, &info);
	if (status != noErr)
		return status;
	Boolean truncated = textWidth(inString, &info) > inPixelWidthLimit;
	if (truncated)
	{
		// The longest cut that fits; the ellipsis alone when nothing does (GUESS TH4)
		CFIndex low = 0, high = CFStringGetLength(inString) - 1;
		CFStringRef best = createTruncated(inString, 0, false);
		while (low < high)
		{
			CFIndex keep = (low + high + 1) / 2;
			CFStringRef candidate = createTruncated(inString, keep, inTruncWhere == truncMiddle);
			if (textWidth(candidate, &info) <= inPixelWidthLimit)
			{
				low = keep;
				CFRelease(best);
				best = candidate;
			}
			else
			{
				high = keep - 1;
				CFRelease(candidate);
			}
		}
		CFStringReplaceAll(inString, best);
		CFRelease(best);
	}
	if (outTruncated != NULL)
		*outTruncated = truncated;
	CFRelease(info.font);
	return noErr;
}

// The theme draws text without a shadow (GUESS TH5)
OSStatus GetThemeTextShadowOutset(ThemeFontID inFontID, ThemeDrawState inState, Rect *outOutset)
{
	if (outOutset == NULL || (inFontID != kThemeCurrentPortFont && HIThemeGetUIFontType(inFontID) == kCTFontUIFontNone))
		return paramErr;
	memset(outOutset, 0, sizeof(*outOutset));
	return noErr;
}

// ---------------------------------------------------------------------------
// Colors and cursors
// ---------------------------------------------------------------------------

OSStatus GetThemeBrushAsColor(ThemeBrush inBrush, SInt16 inDepth, Boolean inColorDev, RGBColor *outColor)
{
	if (outColor == NULL)
		return paramErr;
	return brushRGBColor(inBrush, inDepth, inColorDev, outColor);
}

OSStatus GetThemeTextColor(ThemeTextColor inColor, SInt16 inDepth, Boolean inColorDev, RGBColor *outColor)
{
	CGFloat rgba[4];
	if (outColor == NULL)
		return paramErr;
	if (_HIThemeTextColorRGBA(inColor, rgba) != noErr)
		return appearanceBadTextColorIndexErr;
	*outColor = toRGBColor(rgba, inDepth, inColorDev);
	return noErr;
}

// Only the watch, the counting hands and the spinning cursor animate. The theme cursors have one frame here (GUESS TH6)
OSStatus SetAnimatedThemeCursor(ThemeCursor inCursor, UInt32 inAnimationStep)
{
	if (inCursor != kThemeWatchCursor && (inCursor < kThemeCountingUpHandCursor || inCursor > kThemeSpinningCursor))
		return themeBadCursorIndexErr;
	return SetThemeCursor(inCursor);
}

// ---------------------------------------------------------------------------
// Tabs, arrows, tracks and windows
// ---------------------------------------------------------------------------

static HIRect hiRect(const Rect *r)
{
	return CGRectMake(r->left, r->top, r->right - r->left, r->bottom - r->top);
}

static Rect qdRect(CGRect r)
{
	Rect out = { clampShort((int) floor(CGRectGetMinY(r))), clampShort((int) floor(CGRectGetMinX(r))),
		clampShort((int) ceil(CGRectGetMaxY(r))), clampShort((int) ceil(CGRectGetMaxX(r))) };
	return out;
}

static HIThemeTabDrawInfo tabInfo(const Rect *rect, ThemeTabStyle style, ThemeTabDirection direction)
{
	HIThemeTabDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.version = 1;
	info.style = style;
	info.direction = direction;
	int height = direction == kThemeTabEast || direction == kThemeTabWest ? rect->right - rect->left : rect->bottom - rect->top;
	info.size = height <= kThemeSmallTabHeightMax ? kHIThemeTabSizeSmall : kHIThemeTabSizeNormal;
	info.position = kHIThemeTabPositionOnly;
	return info;
}

struct TabDraw
{
	HIThemeTabDrawInfo info;
	CGRect label;
};

static OSStatus drawTab(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	struct TabDraw *tab = (struct TabDraw *) arg;
	return HIThemeDrawTab(&r, &tab->info, context, kHIThemeOrientationNormal, &tab->label);
}

// The label function runs clipped to the label area, with the tab's text color and mode set (the reference,
// ThemeTabTitleDrawProcPtr)
static OSStatus callTabLabel(ThemeTabTitleDrawUPP proc, const Rect *bounds, ThemeTabStyle style,
	ThemeTabDirection direction, UInt32 data)
{
	static const ThemeTextColor colors[] = { kThemeTextColorTabNonFrontActive, kThemeTextColorTabNonFrontPressed,
		kThemeTextColorTabNonFrontInactive, kThemeTextColorTabFrontActive, kThemeTextColorTabFrontInactive,
		kThemeTextColorTabNonFrontInactive, kThemeTextColorTabFrontInactive };
	GrafPtr port;
	RgnHandle clip;
	OSStatus status = buttonCallbackClip(bounds, &port, &clip);
	if (status != noErr)
		return status;
	SInt16 depth = GetPixDepth(GetPortPixMap(port));
	Boolean color = IsThemeInColor(depth, true);
	RGBColor fore, text;
	short mode = GetPortTextMode((CGrafPtr) port);
	GetForeColor(&fore);
	if (GetThemeTextColor(colors[style], depth, color, &text) == noErr)
		RGBForeColor(&text);
	TextMode(srcOr);
	_MixedModeCallableProc(proc)(bounds, style, direction, depth, color, data);
	SetPort(port);
	RGBForeColor(&fore);
	TextMode(mode);
	restoreButtonCallbackClip(port, clip);
	return noErr;
}

OSStatus DrawThemeTab(const Rect *inRect, ThemeTabStyle inStyle, ThemeTabDirection inDirection,
	ThemeTabTitleDrawUPP labelProc, UInt32 userData)
{
	if (inRect == NULL || inStyle > kThemeTabFrontUnavailable || inDirection > kThemeTabWest)
		return paramErr;
	struct TabDraw tab = { tabInfo(inRect, inStyle, inDirection), CGRectZero };
	OSStatus status = drawInPort(inRect, kThemeStateActive, (uintptr_t) &tab, 0, drawTab);
	if ((status != noErr && status != cDepthErr) || labelProc == NULL)
		return status;
	Rect label = qdRect(tab.label);
	if (label.right <= label.left || label.bottom <= label.top)
		return status;
	OSStatus called = callTabLabel(labelProc, &label, inStyle, inDirection, userData);
	return called != noErr ? called : status;
}

static OSStatus drawTabPane(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t flag)
{
	HIThemeTabPaneDrawInfo info = { 1, state, kThemeTabNorth, kHIThemeTabSizeNormal, kHIThemeTabKindNormal,
		kHIThemeTabPaneAdornmentNormal };
	return HIThemeDrawTabPane(&r, &info, context, kHIThemeOrientationNormal);
}

// QUIRK: the tab pane takes the rollover and unavailable states (6 to 8) as inactive, and refuses 2 to 5 and above 8.
// Black-box observation on Mac OS X 10.14.4 (i386, tier 2). Test: tests/src/hitheme_theme_calls.c
OSStatus DrawThemeTabPane(const Rect *inRect, ThemeDrawState inState)
{
	if (inState == kThemeStateRollover || inState == kThemeStateUnavailable || inState == kThemeStateUnavailableInactive)
		inState = kThemeStateInactive;
	return drawInPort(inRect, inState, false, 0, drawTabPane);
}

// The theme's tab shape is its rectangle (HIThemeGetTabDrawShape)
OSStatus GetThemeTabRegion(const Rect *inRect, ThemeTabStyle inStyle, ThemeTabDirection inDirection, RgnHandle ioRgn)
{
	if (inRect == NULL || ioRgn == NULL || inStyle > kThemeTabFrontUnavailable || inDirection > kThemeTabWest)
		return paramErr;
	RectRgn(ioRgn, inRect);
	return noErr;
}

struct ArrowDraw
{
	HIThemePopupArrowDrawInfo info;
};

static OSStatus drawArrow(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct ArrowDraw *arrow = (const struct ArrowDraw *) arg;
	return HIThemeDrawPopupArrow(&r, &arrow->info, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemePopupArrow(const Rect *bounds, ThemeArrowOrientation orientation, ThemePopupArrowSize size,
	ThemeDrawState state, ThemeEraseUPP eraseProc, UInt32 eraseData)
{
	if (bounds == NULL || orientation > kThemeArrowUp || size > kThemeArrow9pt)
		return paramErr;
	if (eraseProc != NULL)
	{
		OSStatus status = callButtonErase(eraseProc, bounds, eraseData);
		if (status != noErr)
			return status;
	}
	struct ArrowDraw arrow = { { 0, activeOrInactive(state), orientation, size } };
	// The arrow is placed at the top left corner and may be larger than the rectangle
	return drawInPort(bounds, kThemeStateActive, (uintptr_t) &arrow, 9, isBlankState(state) ? drawNothing : drawArrow);
}

static OSStatus drawChasing(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t index)
{
	HIThemeChasingArrowsDrawInfo info = { 0, state, (UInt32) index };
	return HIThemeDrawChasingArrows(&r, &info, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeChasingArrows(const Rect *bounds, UInt32 index, ThemeDrawState state, ThemeEraseUPP eraseProc,
	UInt32 eraseData)
{
	if (bounds == NULL)
		return paramErr;
	if (eraseProc != NULL)
	{
		OSStatus status = callButtonErase(eraseProc, bounds, eraseData);
		if (status != noErr)
			return status;
	}
	return drawInPort(bounds, activeOrInactive(state), index, 0, drawChasing);
}

static HIThemeTrackDrawInfo trackInfo(const ThemeTrackDrawInfo *in)
{
	HIThemeTrackDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.kind = in->kind;
	info.bounds = hiRect(&in->bounds);
	info.min = in->min;
	info.max = in->max;
	info.value = in->value;
	info.attributes = in->attributes;
	info.enableState = in->enableState;
	// The two unions have the same members
	memcpy(&info.trackInfo, &in->trackInfo, sizeof(info.trackInfo));
	return info;
}

struct TrackDraw
{
	HIThemeTrackDrawInfo info;
	RgnHandle ghost;
	ItemCount ticks;
};

static OSStatus drawTrack(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct TrackDraw *track = (const struct TrackDraw *) arg;
	CGRect ghost;
	if (track->ghost != NULL)
	{
		Rect bounds;
		GetRegionBounds(track->ghost, &bounds);
		ghost = hiRect(&bounds);
	}
	return HIThemeDrawTrack(&track->info, track->ghost != NULL ? &ghost : NULL, context, kHIThemeOrientationNormal);
}

static OSStatus drawTicks(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct TrackDraw *track = (const struct TrackDraw *) arg;
	return HIThemeDrawTrackTickMarks(&track->info, track->ticks, context, kHIThemeOrientationNormal);
}

// Erases through the caller's function, then draws in the track's bounds and the margin around them
static OSStatus drawTrackPart(const ThemeTrackDrawInfo *drawInfo, RgnHandle ghost, ItemCount ticks, int margin,
	ThemeEraseUPP eraseProc, UInt32 eraseData, DrawProc draw)
{
	if (drawInfo == NULL)
		return paramErr;
	struct TrackDraw track = { trackInfo(drawInfo), ghost, ticks };
	CGRect bounds;
	OSStatus status = HIThemeGetTrackBounds(&track.info, &bounds);
	if (status != noErr)
		return status;
	Rect rect = qdRect(bounds);
	if (eraseProc != NULL)
	{
		status = callButtonErase(eraseProc, &rect, eraseData);
		if (status != noErr)
			return status;
	}
	return drawInPort(&rect, kThemeStateActive, (uintptr_t) &track, margin, draw);
}

OSStatus DrawThemeTrack(const ThemeTrackDrawInfo *drawInfo, RgnHandle rgnGhost, ThemeEraseUPP eraseProc, UInt32 eraseData)
{
	return drawTrackPart(drawInfo, rgnGhost, 0, 4, eraseProc, eraseData, drawTrack);
}

OSStatus DrawThemeTrackTickMarks(const ThemeTrackDrawInfo *drawInfo, ItemCount numTicks, ThemeEraseUPP eraseProc,
	UInt32 eraseData)
{
	return drawTrackPart(drawInfo, NULL, numTicks, 8, eraseProc, eraseData, drawTicks);
}

// The track's bounds are within the rectangle proposed in the info, so the theme's shadows beyond it are left out (GUESS TH1)
OSStatus GetThemeTrackBounds(const ThemeTrackDrawInfo *drawInfo, Rect *bounds)
{
	if (drawInfo == NULL || bounds == NULL)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	CGRect r;
	OSStatus status = HIThemeGetTrackBounds(&info, &r);
	if (status != noErr)
		return status;
	*bounds = qdRect(CGRectIntersection(r, info.bounds));
	return noErr;
}

OSStatus GetThemeTrackThumbRgn(const ThemeTrackDrawInfo *drawInfo, RgnHandle thumbRgn)
{
	if (drawInfo == NULL || thumbRgn == NULL)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	HIShapeRef shape = NULL;
	OSStatus status = HIThemeGetTrackThumbShape(&info, &shape);
	if (status != noErr)
		return status;
	CGRect thumb;
	HIShapeGetBounds(shape, &thumb);
	CFRelease(shape);
	Rect rect = qdRect(thumb);
	RectRgn(thumbRgn, &rect);
	return noErr;
}

// The arrows of a scroll bar are not part of its track (the reference, HitTestThemeTrack)
Boolean HitTestThemeTrack(const ThemeTrackDrawInfo *drawInfo, Point mousePoint, AppearancePartCode *partHit)
{
	if (partHit != NULL)
		*partHit = 0;
	if (drawInfo == NULL || partHit == NULL)
		return false;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	HIPoint point = CGPointMake(mousePoint.h, mousePoint.v);
	ControlPartCode part = 0;
	if (!HIThemeHitTestTrack(&info, &point, &part) || part == kAppearancePartUpButton || part == kAppearancePartDownButton)
		return false;
	*partHit = part;
	return true;
}

// A scroll bar as thick as the small metric or less is the small one, as HIThemeGetScrollBarTrackRect has it
static ThemeTrackKind scrollBarKind(const Rect *bounds, Boolean horizontal)
{
	int thickness = horizontal ? bounds->bottom - bounds->top : bounds->right - bounds->left;
	return thickness <= 12 ? kThemeScrollBarSmall : kThemeScrollBarMedium;
}

OSStatus GetThemeScrollBarTrackRect(const Rect *bounds, ThemeTrackEnableState enableState,
	ThemeTrackPressState pressState, Boolean isHoriz, Rect *trackBounds)
{
	if (bounds == NULL || trackBounds == NULL)
		return paramErr;
	HIRect r = hiRect(bounds), track;
	HIScrollBarTrackInfo info = { 0, enableState, pressState, 0 };
	OSStatus status = HIThemeGetScrollBarTrackRect(&r, &info, isHoriz, &track);
	if (status == noErr)
		*trackBounds = qdRect(track);
	return status;
}

// The theme's scroll bar, clipped to its two arrows
static OSStatus drawArrows(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const HIThemeTrackDrawInfo *info = (const HIThemeTrackDrawInfo *) arg;
	CGRect up, down;
	OSStatus status = HIThemeGetTrackPartBounds(info, kAppearancePartUpButton, &up);
	if (status == noErr)
		status = HIThemeGetTrackPartBounds(info, kAppearancePartDownButton, &down);
	if (status != noErr)
		return status;
	CGRect arrows[2] = { up, down };
	CGContextClipToRects(context, arrows, 2);
	return HIThemeDrawTrack(info, NULL, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeScrollBarArrows(const Rect *bounds, ThemeTrackEnableState enableState,
	ThemeTrackPressState pressState, Boolean isHoriz, Rect *trackBounds)
{
	if (bounds == NULL)
		return paramErr;
	HIThemeTrackDrawInfo info;
	memset(&info, 0, sizeof(info));
	info.kind = scrollBarKind(bounds, isHoriz);
	info.bounds = hiRect(bounds);
	info.attributes = isHoriz ? kThemeTrackHorizontal : 0;
	info.enableState = enableState;
	info.trackInfo.scrollbar.pressState = pressState;
	OSStatus status = drawInPort(bounds, kThemeStateActive, (uintptr_t) &info, 0, drawArrows);
	if ((status == noErr || status == cDepthErr) && trackBounds != NULL)
		GetThemeScrollBarTrackRect(bounds, enableState, pressState, isHoriz, trackBounds);
	return status;
}

struct WindowDraw
{
	HIThemeWindowDrawInfo info;
	CGRect title;
	ThemeTitleBarWidget widgets[3];
	int widgetCount;
};

static OSStatus drawWindowWidget(CGContextRef context, CGRect content, const HIThemeWindowDrawInfo *window,
	ThemeTitleBarWidget widget, ThemeDrawState widgetState)
{
	HIThemeWindowWidgetDrawInfo info = { 0, widgetState, widget, window->state, window->windowType, window->attributes,
		window->titleHeight, window->titleWidth };
	return HIThemeDrawTitleBarWidget(&content, &info, context, kHIThemeOrientationNormal);
}

static OSStatus drawWindowFrame(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	struct WindowDraw *window = (struct WindowDraw *) arg;
	OSStatus status = HIThemeDrawWindowFrame(&r, &window->info, context, kHIThemeOrientationNormal, &window->title);
	// Window types without a title bar have no widgets
	for (int i = 0; status == noErr && window->title.size.height > 0 && i < window->widgetCount; i++)
		status = drawWindowWidget(context, r, &window->info, window->widgets[i], window->info.state);
	return status;
}

static HIThemeWindowDrawInfo windowInfo(ThemeWindowType flavor, ThemeDrawState state, const ThemeWindowMetrics *metrics,
	ThemeWindowAttributes attributes)
{
	HIThemeWindowDrawInfo info = { 0, state, flavor, attributes, metrics->titleHeight, metrics->titleWidth };
	return info;
}

OSStatus DrawThemeWindowFrame(ThemeWindowType flavor, const Rect *contRect, ThemeDrawState state,
	const ThemeWindowMetrics *metrics, ThemeWindowAttributes attributes, WindowTitleDrawingUPP titleProc, UInt32 titleData)
{
	if (contRect == NULL || metrics == NULL)
		return paramErr;
	struct WindowDraw window;
	memset(&window, 0, sizeof(window));
	window.info = windowInfo(flavor, state, metrics, attributes);
	if (attributes & kThemeWindowHasCloseBox)
		window.widgets[window.widgetCount++] = (attributes & kThemeWindowHasDirty) ? kThemeWidgetDirtyCloseBox : kThemeWidgetCloseBox;
	if (attributes & kThemeWindowHasCollapseBox)
		window.widgets[window.widgetCount++] = kThemeWidgetCollapseBox;
	if (attributes & kThemeWindowHasFullZoom)
		window.widgets[window.widgetCount++] = kThemeWidgetZoomBox;
	// The margin covers the title bar and the sides of every window type
	// QUIRK: only the active state looks active; no state is refused. Black-box observation on Mac OS X 10.14.4
	// (i386, tier 2). Test: tests/src/hitheme_appearance_draw.c
	window.info.state = state == kThemeStateActive ? kThemeStateActive : kThemeStateInactive;
	OSStatus status = drawInPort(contRect, window.info.state, (uintptr_t) &window, 24, drawWindowFrame);
	if ((status != noErr && status != cDepthErr) || titleProc == NULL || !(attributes & kThemeWindowHasTitleText) ||
		window.title.size.width <= 0 || window.title.size.height <= 0)
		return status;
	Rect title = qdRect(window.title);
	GrafPtr port;
	RgnHandle clip;
	OSStatus called = buttonCallbackClip(&title, &port, &clip);
	if (called != noErr)
		return called;
	SInt16 depth = GetPixDepth(GetPortPixMap(port));
	_MixedModeCallableProc(titleProc)(&title, depth, IsThemeInColor(depth, true), titleData);
	restoreButtonCallbackClip(port, clip);
	return status;
}

struct WidgetDraw
{
	HIThemeWindowDrawInfo window;
	ThemeTitleBarWidget widget;
	ThemeDrawState state;
};

static OSStatus drawWidget(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct WidgetDraw *draw = (const struct WidgetDraw *) arg;
	return drawWindowWidget(context, r, &draw->window, draw->widget, draw->state);
}

// The state is that of the widget: an inactive one is in an inactive window (the reference). No state is refused, as
// observed on Mac OS X 10.14.4 (QUIRK, tier 2; test: tests/src/hitheme_appearance_draw.c): 0 and 8 look inactive, 2 and
// 3 pressed, 6 and 7 as HITheme shows them, and every other value active
OSStatus DrawThemeTitleBarWidget(ThemeWindowType flavor, const Rect *contRect, ThemeDrawState state,
	const ThemeWindowMetrics *metrics, ThemeWindowAttributes attributes, ThemeTitleBarWidget widget)
{
	if (contRect == NULL || metrics == NULL)
		return paramErr;
	if (state == kThemeStateUnavailableInactive)
		state = kThemeStateInactive;
	else if (state == kThemeStatePressedDown)
		state = kThemeStatePressed;
	else if (state > kThemeStateUnavailableInactive || state == 4 || state == 5)
		state = kThemeStateActive;
	struct WidgetDraw draw = { windowInfo(flavor, state == kThemeStateInactive ? kThemeStateInactive : kThemeStateActive,
		metrics, attributes), widget, state };
	return drawInPort(contRect, kThemeStateActive, (uintptr_t) &draw, 24, drawWidget);
}

struct GrowDraw
{
	HIThemeGrowBoxDrawInfo info;
	HIPoint origin;
};

static OSStatus drawGrow(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	const struct GrowDraw *grow = (const struct GrowDraw *) arg;
	if (grow->info.kind == kHIThemeGrowBoxKindNone)
	{
		// The corner filler of a window that cannot grow looks like the scroll bars around it
		HIThemeScrollBarDelimitersDrawInfo filler = { 0, grow->info.state, kThemeDocumentWindow, 0 };
		return HIThemeDrawScrollBarDelimiters(&r, &filler, context, kHIThemeOrientationNormal);
	}
	return HIThemeDrawGrowBox(&grow->origin, &grow->info, context, kHIThemeOrientationNormal);
}

// The origin is the corner of the box that is away from the direction it grows in: top left when it grows right
// and down (the reference, DrawThemeStandaloneGrowBox)
static OSStatus drawStandaloneGrow(Point origin, ThemeGrowDirection direction, Boolean isSmall, ThemeDrawState state,
	HIThemeGrowBoxKind kind)
{
	// QUIRK: states 0 to 8 are taken, above that paramErr. Black-box observation on Mac OS X 10.14.4 (i386, tier 2).
	// Test: tests/src/hitheme_appearance_draw.c
	if (state > kThemeStateUnavailableInactive)
		return paramErr;
	state = activeOrInactive(state);
	struct GrowDraw grow = { { 0, state, kind, direction, isSmall ? kHIThemeGrowBoxSizeSmall : kHIThemeGrowBoxSizeNormal },
		{ 0, 0 } };
	CGRect box;
	OSStatus status = HIThemeGetGrowBoxBounds(&grow.origin, &grow.info, &box);
	if (status != noErr)
		return status;
	grow.origin.x = origin.h;
	grow.origin.y = origin.v;
	if ((direction & kThemeGrowLeft) && !(direction & kThemeGrowRight))
		grow.origin.x -= box.size.width;
	if ((direction & kThemeGrowUp) && !(direction & kThemeGrowDown))
		grow.origin.y -= box.size.height;
	box.origin = grow.origin;
	Rect rect = qdRect(box);
	return drawInPort(&rect, state, (uintptr_t) &grow, 0, drawGrow);
}

OSStatus DrawThemeStandaloneGrowBox(Point origin, ThemeGrowDirection growDirection, Boolean isSmall, ThemeDrawState state)
{
	return drawStandaloneGrow(origin, growDirection, isSmall, state, kHIThemeGrowBoxKindNormal);
}

OSStatus DrawThemeStandaloneNoGrowBox(Point origin, ThemeGrowDirection growDirection, Boolean isSmall, ThemeDrawState state)
{
	return drawStandaloneGrow(origin, growDirection, isSmall, state, kHIThemeGrowBoxKindNone);
}

Boolean IsAppearanceClient(const ProcessSerialNumber* process)
{
	const ProcessSerialNumber current = { 0, kCurrentProcess };
	Boolean same = false;

	return g_registered && process && SameProcess(process, &current, &same) == noErr && same;
}

OSStatus GetThemeScrollBarThumbStyle(ThemeScrollBarThumbStyle* outStyle)
{
	if (!outStyle)
		return paramErr;
	*outStyle = kThemeScrollBarThumbProportional;
	return noErr;
}

OSStatus GetThemeScrollBarArrowStyle(ThemeScrollBarArrowStyle* outStyle)
{
	if (!outStyle)
		return paramErr;
	*outStyle = kThemeScrollBarArrowsLowerRight;
	return noErr;
}

OSStatus GetThemeCheckBoxStyle(ThemeCheckBoxStyle* outStyle)
{
	if (!outStyle)
		return paramErr;
	*outStyle = kThemeCheckBoxCheckMark;
	return noErr;
}

OSStatus GetTheme(Collection ioCollection)
{
	if (!ioCollection)
		return paramErr;
	ThemeScrollBarArrowStyle arrows;
	ThemeScrollBarThumbStyle thumb;

	GetThemeScrollBarArrowStyle(&arrows);
	GetThemeScrollBarThumbStyle(&thumb);
	OSStatus status = AddCollectionItem(ioCollection, kThemeScrollBarArrowStyleTag, 0, sizeof(arrows), &arrows);

	if (status == noErr)
		status = AddCollectionItem(ioCollection, kThemeScrollBarThumbStyleTag, 0, sizeof(thumb), &thumb);
	return status;
}

Boolean IsValidAppearanceFileType(OSType fileType)
{
	// GUESS: only the two theme data formats describe a theme that can be loaded on its own.
	return fileType == kThemeDataFileType || fileType == kThemePlatinumFileType;
}

// The drawing theme is built in and has no switchable theme files.
OSStatus SetTheme(Collection ioCollection)
{
	return ioCollection ? unimpErr : paramErr;
}

OSStatus IterateThemes(ThemeIteratorUPP inProc, void* inUserData)
{
	return inProc ? unimpErr : paramErr;
}

// The built-in theme has no soundtrack or drag sounds.
OSStatus PlayThemeSound(ThemeSoundKind kind)
{
	return unimpErr;
}

OSStatus BeginThemeDragSound(ThemeDragSoundKind kind)
{
	return unimpErr;
}

OSStatus EndThemeDragSound(void)
{
	return unimpErr;
}

OSStatus GetThemeTrackDragRect(const ThemeTrackDrawInfo* drawInfo, Rect* dragRect)
{
	if (!drawInfo || !dragRect)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	HIRect bounds;
	OSStatus status = HIThemeGetTrackDragRect(&info, &bounds);

	if (status == noErr)
		*dragRect = qdRect(bounds);
	return status;
}

// QUIRK: the result is the position of the thumb of the current value, moved by the offset along the track. Not
// documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test:
// tests/src/carbon_cb_appearance.c
OSStatus GetThemeTrackThumbPositionFromOffset(const ThemeTrackDrawInfo* drawInfo, Point thumbOffset, SInt32* relativePosition)
{
	if (!drawInfo || !relativePosition)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	HIShapeRef shape;

	info.attributes |= kThemeTrackShowThumb;
	OSStatus status = HIThemeGetTrackThumbShape(&info, &shape);

	if (status != noErr)
		return status;
	HIRect thumb;

	HIShapeGetBounds(shape, &thumb);
	CFRelease(shape);

	CGFloat position;

	status = HIThemeGetTrackThumbPositionFromBounds(&info, &thumb, &position);
	if (status == noErr)
	{
		Boolean horizontal = (info.attributes & kThemeTrackHorizontal) != 0;
		long length = lround(horizontal ? info.bounds.size.width : info.bounds.size.height);
		long moved = lround(position) + (horizontal ? thumbOffset.h : thumbOffset.v);

		*relativePosition = (SInt32) (moved < 0 ? 0 : moved > length ? length : moved);
	}
	return status;
}

OSStatus GetThemeTrackThumbPositionFromRegion(const ThemeTrackDrawInfo* drawInfo, RgnHandle thumbRgn, SInt32* relativePosition)
{
	if (!drawInfo || !thumbRgn || !relativePosition)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	Rect rect;
	CGFloat position;

	GetRegionBounds(thumbRgn, &rect);
	HIRect bounds = hiRect(&rect);
	OSStatus status = HIThemeGetTrackThumbPositionFromBounds(&info, &bounds, &position);

	if (status == noErr)
		*relativePosition = (SInt32) lround(position);
	return status;
}

OSStatus GetThemeTrackLiveValue(const ThemeTrackDrawInfo* drawInfo, SInt32 relativePosition, SInt32* value)
{
	if (!drawInfo || !value)
		return paramErr;
	HIThemeTrackDrawInfo info = trackInfo(drawInfo);
	HIRect far = CGRectMake(1000000, 1000000, 0, 0);
	CGFloat travel;
	OSStatus status = HIThemeGetTrackThumbPositionFromBounds(&info, &far, &travel);

	if (status != noErr)
		return status;
	// QUIRK: a position outside the travel of the thumb gives paramErr and stores the current value. Not documented.
	// Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_appearance.c
	if (relativePosition < 0 || relativePosition > lround(travel))
	{
		*value = drawInfo->value;
		return paramErr;
	}
	return HIThemeGetTrackLiveValue(&info, relativePosition, value);
}

Boolean HitTestThemeScrollBarArrows(const Rect* scrollBarBounds, ThemeTrackEnableState enableState,
	ThemeTrackPressState pressState, Boolean isHoriz, Point ptHit, Rect* trackBounds, AppearancePartCode* partcode)
{
	if (!scrollBarBounds)
		return false;
	HIRect bounds = hiRect(scrollBarBounds), track;
	HIPoint point = CGPointMake(ptHit.h, ptHit.v);
	HIScrollBarTrackInfo info = { 0, enableState, pressState, 0 };
	Boolean hit = HIThemeHitTestScrollBarArrows(&bounds, &info, isHoriz, &point, NULL, partcode);

	if (trackBounds && HIThemeGetScrollBarTrackRect(&bounds, &info, isHoriz, &track) == noErr)
		*trackBounds = qdRect(track);
	return hit;
}

OSStatus GetThemeWindowRegion(ThemeWindowType flavor, const Rect* contRect, ThemeDrawState state,
	const ThemeWindowMetrics* metrics, ThemeWindowAttributes attributes, AppearanceRegionCode winRegion, RgnHandle rgn)
{
	if (!contRect || !metrics || !rgn)
		return paramErr;
	HIThemeWindowDrawInfo info = windowInfo(flavor, state, metrics, attributes);
	HIRect content = hiRect(contRect);
	HIShapeRef shape;
	OSStatus status = HIThemeGetWindowShape(&content, &info, winRegion, &shape);

	if (status == noErr)
	{
		status = HIShapeGetAsQDRgn(shape, rgn);
		CFRelease(shape);
	}
	return status;
}

Boolean GetThemeWindowRegionHit(ThemeWindowType flavor, const Rect* inContRect, ThemeDrawState state,
	const ThemeWindowMetrics* metrics, ThemeWindowAttributes inAttributes, Point inPoint, AppearanceRegionCode* outRegionHit)
{
	if (!inContRect || !metrics)
		return false;
	HIThemeWindowDrawInfo info = windowInfo(flavor, state, metrics, inAttributes);
	HIRect content = hiRect(inContRect);
	HIPoint point = CGPointMake(inPoint.h, inPoint.v);

	return HIThemeGetWindowRegionHit(&content, &info, &point, outRegionHit);
}

static OSStatus drawDelimiters(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	return HIThemeDrawScrollBarDelimiters(&r, (const HIThemeScrollBarDelimitersDrawInfo*) arg, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeScrollBarDelimiters(ThemeWindowType flavor, const Rect* inContRect, ThemeDrawState state, ThemeWindowAttributes attributes)
{
	HIThemeScrollBarDelimitersDrawInfo info = { 0, state, flavor, attributes };

	return drawInPort(inContRect, activeOrInactive(state), (uintptr_t) &info, 0, drawDelimiters);
}

static HIThemeButtonDrawInfo buttonInfo(ThemeButtonKind kind, const ThemeButtonDrawInfo* drawInfo)
{
	return (HIThemeButtonDrawInfo) { .state = drawInfo->state, .kind = kind, .value = drawInfo->value, .adornment = drawInfo->adornment };
}

OSStatus GetThemeButtonRegion(const Rect* inBounds, ThemeButtonKind inKind, const ThemeButtonDrawInfo* inNewInfo, RgnHandle outRegion)
{
	if (!inBounds || !inNewInfo || !outRegion)
		return paramErr;
	HIThemeButtonDrawInfo info = buttonInfo(inKind, inNewInfo);
	HIRect bounds = hiRect(inBounds);
	HIShapeRef shape;
	OSStatus status = HIThemeGetButtonShape(&bounds, &info, &shape);

	if (status == noErr)
	{
		status = HIShapeGetAsQDRgn(shape, outRegion);
		CFRelease(shape);
	}
	return status;
}

OSStatus GetThemeButtonContentBounds(const Rect* inBounds, ThemeButtonKind inKind, const ThemeButtonDrawInfo* inDrawInfo, Rect* outBounds)
{
	if (!inBounds || !inDrawInfo || !outBounds)
		return paramErr;
	HIThemeButtonDrawInfo info = buttonInfo(inKind, inDrawInfo);
	HIRect bounds = hiRect(inBounds), content;
	OSStatus status = HIThemeGetButtonContentBounds(&bounds, &info, &content);

	if (status == noErr)
		*outBounds = qdRect(content);
	return status;
}

OSStatus GetThemeButtonBackgroundBounds(const Rect* inBounds, ThemeButtonKind inKind, const ThemeButtonDrawInfo* inDrawInfo, Rect* outBounds)
{
	if (!inBounds || !inDrawInfo || !outBounds)
		return paramErr;
	HIThemeButtonDrawInfo info = buttonInfo(inKind, inDrawInfo);
	HIRect bounds = hiRect(inBounds), background;
	OSStatus status = HIThemeGetButtonBackgroundBounds(&bounds, &info, &background);

	if (status == noErr)
		*outBounds = qdRect(background);
	return status;
}

static OSStatus drawTick(CGContextRef context, CGRect r, ThemeDrawState state, uintptr_t arg)
{
	HIThemeTickMarkDrawInfo info = { 0, (ThemeDrawState) arg };

	return HIThemeDrawTickMark(&r, &info, context, kHIThemeOrientationNormal);
}

OSStatus DrawThemeTickMark(const Rect* bounds, ThemeDrawState state)
{
	return drawInPort(bounds, activeOrInactive(state), state, 0, drawTick);
}

OSStatus GetThemeStandaloneGrowBoxBounds(Point origin, ThemeGrowDirection growDirection, Boolean isSmall, Rect* bounds)
{
	if (!bounds)
		return paramErr;
	HIThemeGrowBoxDrawInfo info = { 0, kThemeStateActive, kHIThemeGrowBoxKindNormal, growDirection,
		isSmall ? kHIThemeGrowBoxSizeSmall : kHIThemeGrowBoxSizeNormal };
	HIPoint point = CGPointMake(0, 0);
	HIRect box;
	OSStatus status = HIThemeGetGrowBoxBounds(&point, &info, &box);

	if (status == noErr)
	{
		box.origin = CGPointMake(origin.h, origin.v);
		if ((growDirection & kThemeGrowLeft) && !(growDirection & kThemeGrowRight))
			box.origin.x -= box.size.width;
		if ((growDirection & kThemeGrowUp) && !(growDirection & kThemeGrowDown))
			box.origin.y -= box.size.height;
		*bounds = qdRect(box);
	}
	return status;
}

#endif
