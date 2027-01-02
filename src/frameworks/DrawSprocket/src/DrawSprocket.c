/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#include <DrawSprocket/DrawSprocket.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Menus.h>
#include <QD/QD.h>
#include <stdlib.h>

#define FW_EXPORT __attribute__((visibility("default")))
#define DSP_CONTEXT_MAGIC FOUR_CHAR_CODE('DSpC')

struct OpaqueDSpContextReference {
	UInt32 magic;
	struct OpaqueDSpContextReference *next;
	DSpContextAttributes attributes;
	DisplayIDType displayID;
	DSpContextState state;
	Boolean reserved;
	WindowRef window;
};

static DSpContextReference gContexts;
static DSpContextReference gCurrent;
static Boolean gStarted;
static RGBColor gBlankingColor;

// (HIToolbox, MacWindows.c) the window that covers the displays, NULL for none
extern void _HIWindowSetCoversDisplays(WindowRef window);

static Boolean valid(DSpContextReferenceConst context)
{
	return context && context->magic == DSP_CONTEXT_MAGIC;
}

static void displayDefaults(DSpContextAttributes *attributes)
{
#ifndef __LP64__
	GDHandle device = GetMainDevice();
	if ((!attributes->displayWidth || !attributes->displayHeight) && device && *device) {
		Rect bounds = (*device)->gdRect;
		if (!attributes->displayWidth)
			attributes->displayWidth = (UInt32)(bounds.right - bounds.left);
		if (!attributes->displayHeight)
			attributes->displayHeight = (UInt32)(bounds.bottom - bounds.top);
	}
#endif
	if (!attributes->displayWidth)
		attributes->displayWidth = 640;
	if (!attributes->displayHeight)
		attributes->displayHeight = 480;
	if (!attributes->frequency)
		attributes->frequency = 60 << 16;
	if (!attributes->displayBestDepth)
		attributes->displayBestDepth = 32;
	if (!attributes->backBufferBestDepth)
		attributes->backBufferBestDepth = attributes->displayBestDepth;
	if (!attributes->displayDepthMask)
		attributes->displayDepthMask = kDSpDepthMask_32;
	if (!attributes->backBufferDepthMask)
		attributes->backBufferDepthMask = attributes->displayDepthMask;
	if (!attributes->pageCount)
		attributes->pageCount = 1;
}

static OSStatus makeWindow(DSpContextReference context)
{
#ifdef __LP64__
	(void)context;
	return paramErr;
#else
	if (context->window)
		return noErr;
	if (context->attributes.displayWidth > 32767 || context->attributes.displayHeight > 32767)
		return paramErr;
	Rect bounds = { 0, 0, (SInt16)context->attributes.displayHeight, (SInt16)context->attributes.displayWidth };
	OSStatus status = CreateNewWindow(kPlainWindowClass,
		kWindowNoShadowAttribute | kWindowNoConstrainAttribute,
		&bounds, &context->window);
	if (status != noErr)
		return status;
	return noErr;
#endif
}

#ifndef __LP64__
// The depth that the main display had before a context changed it; 0 when none did
static short gDepthBefore;
// Whether a context took the menu bar off the screen
static Boolean gMenuBarHidden;

static short displayDepth(GDHandle device)
{
	return device && *device && (*device)->gdPMap && *(*device)->gdPMap ? (*(*device)->gdPMap)->pixelSize : 0;
}
#endif

// An active context's display has the depth that the context was asked for (Apple Game Sprockets Guide, "About DrawSprocket": activating a
// context sets the display to it). There is no back buffer of its own, the program draws into the display, so it is the back buffer's depth,
// which the program draws with.
static void setContextDepth(DSpContextReference context)
{
#ifndef __LP64__
	GDHandle device = GetMainDevice();
	short depth = (short)context->attributes.backBufferBestDepth;
	short now = displayDepth(device);

	if (now && depth != now && HasDepth(device, depth, 0, 0) && SetDepth(device, depth, 0, 0) == noErr && !gDepthBefore)
		gDepthBefore = now;
#else
	(void)context;
#endif
}

static void restoreDisplay(void)
{
#ifndef __LP64__
	if (gMenuBarHidden) {
		gMenuBarHidden = false;
		ShowMenuBar();
	}
	if (gDepthBefore && SetDepth(GetMainDevice(), gDepthBefore, 0, 0) == noErr)
		gDepthBefore = 0;
#endif
}

// The context becomes active: DrawSprocket covers the displays, and the display has the blanking colour, which the program draws over (Apple
// Game Sprockets Guide, "About DrawSprocket", "DSpSetBlankingColor"). The window is not one of the program's own, and its port keeps what is
// drawn there, so the program is not asked to update it.
static void showWindow(DSpContextReference context)
{
#ifndef __LP64__
	CGrafPtr saved, port = GetWindowPort(context->window);
	GDHandle device;
	RGBColor color;
	Rect bounds;

	GetGWorld(&saved, &device);
	SetPort(port);
	GetPortBounds(port, &bounds);
	GetForeColor(&color);
	RGBForeColor(&gBlankingColor);
	PaintRect(&bounds);
	RGBForeColor(&color);
	SetGWorld(saved, device);
	_HIWindowSetCoversDisplays(context->window);
	ShowWindow(context->window);
	SelectWindow(context->window);
	ValidWindowRect(context->window, &bounds);
#endif
}

static OSStatus withPoint(DSpContextReferenceConst context, Point *point, Boolean toLocal)
{
#ifdef __LP64__
	(void)context;
	(void)point;
	(void)toLocal;
	return paramErr;
#else
	if (!valid(context) || !point || !context->window)
		return paramErr;
	CGrafPtr saved;
	GDHandle device;
	GetGWorld(&saved, &device);
	SetPort(GetWindowPort(context->window));
	if (toLocal)
		GlobalToLocal(point);
	else
		LocalToGlobal(point);
	SetGWorld(saved, device);
	return noErr;
#endif
}

FW_EXPORT OSStatus DSpStartup(void)
{
	gStarted = true;
	return noErr;
}

FW_EXPORT OSStatus DSpShutdown(void)
{
	while (gContexts)
		DSpContext_Dispose(gContexts);
	gStarted = false;
	return noErr;
}

FW_EXPORT NumVersion DSpGetVersion(void)
{
	// 2.0.3, what the framework of Mac OS X 10.14.4 returns (black-box observation). The last classic library was 1.7.x
	// (Apple's DrawSprocket 1.7.3 release notes); programs that require one of those are satisfied by 2.0.3 too.
	NumVersion version;
	version.majorRev = 2;
	version.minorAndBugRev = 0x03;
	version.stage = 0x80;
	version.nonRelRev = 0;
	return version;
}

FW_EXPORT OSStatus DSpFindBestContextOnDisplayID(DSpContextAttributesPtr desired,
	DSpContextReference *outContext, DisplayIDType displayID)
{
	if (!gStarted || !desired || !outContext)
		return paramErr;
	*outContext = NULL;
	DSpContextReference context = calloc(1, sizeof(*context));
	if (!context)
		return memFullErr;
	context->magic = DSP_CONTEXT_MAGIC;
	context->attributes = *desired;
	displayDefaults(&context->attributes);
	context->displayID = displayID ? displayID : 1;
	context->state = kDSpContextState_Inactive;
	context->next = gContexts;
	gContexts = context;
	*outContext = context;
	return noErr;
}

FW_EXPORT OSStatus DSpFindBestContext(DSpContextAttributesPtr desired, DSpContextReference *context)
{
	return DSpFindBestContextOnDisplayID(desired, context, 1);
}

FW_EXPORT OSStatus DSpGetFirstContext(DisplayIDType displayID, DSpContextReference *context)
{
	if (!context)
		return paramErr;
	*context = gContexts;
	while (*context && displayID && (*context)->displayID != displayID)
		*context = (*context)->next;
	return *context ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpGetNextContext(DSpContextReference current, DSpContextReference *context)
{
	if (!valid(current) || !context)
		return paramErr;
	*context = current->next;
	return *context ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpGetCurrentContext(DisplayIDType displayID, DSpContextReference *context)
{
	if (!context)
		return paramErr;
	*context = valid(gCurrent) && (!displayID || gCurrent->displayID == displayID) ? gCurrent : NULL;
	return *context ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpContext_Reserve(DSpContextReference context, DSpContextAttributesPtr desired)
{
	if (!valid(context))
		return paramErr;
	if (desired) {
		context->attributes = *desired;
		displayDefaults(&context->attributes);
	}
	OSStatus status = makeWindow(context);
	if (status != noErr)
		return status;
	context->reserved = true;
	gCurrent = context;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_Release(DSpContextReference context)
{
	if (!valid(context))
		return paramErr;
	context->reserved = false;
	if (context->state == kDSpContextState_Active)
		restoreDisplay();
	context->state = kDSpContextState_Inactive;
	if (context->window)
		HideWindow(context->window);
	if (gCurrent == context)
		gCurrent = NULL;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_Dispose(DSpContextReference context)
{
	if (!valid(context))
		return paramErr;
	DSpContextReference *link = &gContexts;
	while (*link && *link != context)
		link = &(*link)->next;
	if (*link)
		*link = context->next;
	if (context->state == kDSpContextState_Active)
		restoreDisplay();
	if (gCurrent == context)
		gCurrent = NULL;
	if (context->window)
		DisposeWindow(context->window);
	context->magic = 0;
	free(context);
	return noErr;
}

FW_EXPORT OSStatus DSpContext_GetAttributes(DSpContextReferenceConst context, DSpContextAttributesPtr attributes)
{
	if (!valid(context) || !attributes)
		return paramErr;
	*attributes = context->attributes;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_GetDisplayID(DSpContextReferenceConst context, DisplayIDType *displayID)
{
	if (!valid(context) || !displayID)
		return paramErr;
	*displayID = context->displayID;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_SetState(DSpContextReference context, DSpContextState state)
{
	if (!valid(context) || state < kDSpContextState_Active || state > kDSpContextState_Inactive)
		return paramErr;
	if (state == kDSpContextState_Active) {
		OSStatus status = makeWindow(context);
		if (status != noErr)
			return status;
		if (context->state != kDSpContextState_Active) {
			setContextDepth(context);
#ifndef __LP64__
			// the menu bar is hidden with the desktop while a context is active (Apple Game Sprockets Guide, "Play State")
			if (IsMenuBarVisible()) {
				gMenuBarHidden = true;
				HideMenuBar();
			}
#endif
			showWindow(context);
		}
		gCurrent = context;
	} else if (context->window) {
		HideWindow(context->window);
		if (context->state == kDSpContextState_Active)
			restoreDisplay();
		if (gCurrent == context)
			gCurrent = NULL;
	}
	context->state = state;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_GetState(DSpContextReferenceConst context, DSpContextState *state)
{
	if (!valid(context) || !state)
		return paramErr;
	*state = context->state;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_IsBusy(DSpContextReferenceConst context, Boolean *busy)
{
	if (!valid(context) || !busy)
		return paramErr;
	*busy = false;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_GetFrontBuffer(DSpContextReferenceConst context, CGrafPtr *buffer)
{
	if (!buffer)
		return paramErr;
	*buffer = NULL;
	if (!valid(context) || !context->window)
		return paramErr;
#ifdef __LP64__
	return paramErr;
#else
	*buffer = GetWindowPort(context->window);
	return *buffer ? noErr : paramErr;
#endif
}

FW_EXPORT OSStatus DSpContext_GetBackBuffer(DSpContextReference context, DSpBufferKind kind, CGrafPtr *buffer)
{
	if (kind != kDSpBufferKind_Normal)
		return paramErr;
	return DSpContext_GetFrontBuffer(context, buffer);
}

FW_EXPORT OSStatus DSpContext_GetMonitorFrequency(DSpContextReferenceConst context, Fixed *frequency)
{
	if (!valid(context) || !frequency)
		return paramErr;
	*frequency = context->attributes.frequency;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_GlobalToLocal(DSpContextReferenceConst context, Point *point)
{
	return withPoint(context, point, true);
}

FW_EXPORT OSStatus DSpContext_LocalToGlobal(DSpContextReferenceConst context, Point *point)
{
	return withPoint(context, point, false);
}

FW_EXPORT OSStatus DSpContext_Switch(DSpContextReference oldContext, DSpContextReference newContext)
{
	if (!valid(oldContext) || !valid(newContext))
		return paramErr;
	DSpContext_SetState(oldContext, kDSpContextState_Inactive);
	return DSpContext_SetState(newContext, kDSpContextState_Active);
}

FW_EXPORT OSStatus DSpContext_Queue(DSpContextReference parent, DSpContextReference child, DSpContextAttributesPtr desired)
{
	(void)parent;
	return DSpContext_Reserve(child, desired);
}

FW_EXPORT OSStatus DSpContext_SwapBuffers(DSpContextReference context, DSpCallbackUPP busyProc, void *refCon)
{
	(void)busyProc;
	(void)refCon;
	if (!valid(context) || !context->window)
		return paramErr;
#ifndef __LP64__
	QDFlushPortBuffer(GetWindowPort(context->window), NULL);
	return noErr;
#else
	return paramErr;
#endif
}

FW_EXPORT OSStatus DSpProcessEvent(EventRecord *event, Boolean *processed)
{
	if (!event || !processed)
		return paramErr;
	*processed = false;
#ifndef __LP64__
	// An update of a context's window is DrawSprocket's: the window's port still has the pixels
	if (event->what == updateEvt) {
		for (DSpContextReference context = gContexts; context; context = context->next) {
			if (!context->window || context->window != (WindowRef)event->message)
				continue;
			BeginUpdate(context->window);
			QDFlushPortBuffer(GetWindowPort(context->window), NULL);
			EndUpdate(context->window);
			*processed = true;
			break;
		}
	}
#endif
	return noErr;
}

FW_EXPORT OSStatus DSpFindContextFromPoint(Point point, DSpContextReference *context)
{
	(void)point;
	if (!context)
		return paramErr;
	*context = gCurrent;
	return *context ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpGetMouse(Point *point)
{
	if (!point)
		return paramErr;
#ifndef __LP64__
	// in global coordinates, whatever the current port is (Apple Game Sprockets Guide, "DSpGetMouse")
	GetGlobalMouse(point);
	return noErr;
#else
	return paramErr;
#endif
}

FW_EXPORT OSStatus DSpSetBlankingColor(const RGBColor *color)
{
	if (!color)
		return paramErr;
	gBlankingColor = *color;
	return noErr;
}

FW_EXPORT OSStatus DSpSetDebugMode(Boolean debugMode)
{
	(void)debugMode;
	return noErr;
}

FW_EXPORT OSStatus DSpContext_FadeGamma(DSpContextReference context, SInt32 percent, RGBColor *zeroColor)
{
	(void)percent;
	(void)zeroColor;
	return context == kDSpEveryContext || valid(context) ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpContext_FadeGammaIn(DSpContextReference context, RGBColor *zeroColor)
{
	return DSpContext_FadeGamma(context, 100, zeroColor);
}

FW_EXPORT OSStatus DSpContext_FadeGammaOut(DSpContextReference context, RGBColor *zeroColor)
{
	return DSpContext_FadeGamma(context, 0, zeroColor);
}

FW_EXPORT OSStatus DSpContext_SetCLUTEntries(DSpContextReference context, const ColorSpec *entries, UInt16 first, UInt16 last)
{
	(void)entries;
	(void)first;
	(void)last;
	return valid(context) ? noErr : paramErr;
}

FW_EXPORT OSStatus DSpContext_GetCLUTEntries(DSpContextReferenceConst context, ColorSpec *entries, UInt16 first, UInt16 last)
{
	(void)context;
	(void)entries;
	(void)first;
	(void)last;
	return paramErr;
}
