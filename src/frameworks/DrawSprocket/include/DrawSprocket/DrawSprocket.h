/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#ifndef _DRAWSPROCKET_DRAWSPROCKET_H_
#define _DRAWSPROCKET_DRAWSPROCKET_H_

#include <Carbon/Carbon.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 DisplayIDType;

typedef enum DSpDepthMask {
	kDSpDepthMask_1 = 1 << 0,
	kDSpDepthMask_2 = 1 << 1,
	kDSpDepthMask_4 = 1 << 2,
	kDSpDepthMask_8 = 1 << 3,
	kDSpDepthMask_16 = 1 << 4,
	kDSpDepthMask_32 = 1 << 5,
	kDSpDepthMask_All = -1
} DSpDepthMask;

typedef enum DSpColorNeeds {
	kDSpColorNeeds_DontCare = 0,
	kDSpColorNeeds_Request = 1,
	kDSpColorNeeds_Require = 2
} DSpColorNeeds;

typedef enum DSpContextState {
	kDSpContextState_Active = 0,
	kDSpContextState_Paused = 1,
	kDSpContextState_Inactive = 2
} DSpContextState;

typedef enum DSpContextOption {
	kDSpContextOption_PageFlip = 1 << 1,
	kDSpContextOption_DontSyncVBL = 1 << 2,
	kDSpContextOption_Stereoscopic = 1 << 3
} DSpContextOption;

typedef enum DSpBufferKind {
	kDSpBufferKind_Normal = 0
} DSpBufferKind;

typedef struct OpaqueDSpContextReference *DSpContextReference;
typedef const struct OpaqueDSpContextReference *DSpContextReferenceConst;
#define kDSpEveryContext ((DSpContextReference)NULL)

typedef struct DSpContextAttributes {
	Fixed frequency;
	UInt32 displayWidth;
	UInt32 displayHeight;
	UInt32 reserved1;
	UInt32 reserved2;
	UInt32 colorNeeds;
	CTabHandle colorTable;
	OptionBits contextOptions;
	OptionBits backBufferDepthMask;
	OptionBits displayDepthMask;
	UInt32 backBufferBestDepth;
	UInt32 displayBestDepth;
	UInt32 pageCount;
	char filler[3];
	Boolean gameMustConfirmSwitch;
	UInt32 reserved3[4];
} DSpContextAttributes, *DSpContextAttributesPtr;

typedef Boolean (*DSpCallbackUPP)(DSpContextReference context, void *refCon);

OSStatus DSpStartup(void);
OSStatus DSpShutdown(void);
NumVersion DSpGetVersion(void);
OSStatus DSpGetFirstContext(DisplayIDType displayID, DSpContextReference *context);
OSStatus DSpGetNextContext(DSpContextReference current, DSpContextReference *context);
OSStatus DSpGetCurrentContext(DisplayIDType displayID, DSpContextReference *context);
OSStatus DSpFindBestContext(DSpContextAttributesPtr desired, DSpContextReference *context);
OSStatus DSpFindBestContextOnDisplayID(DSpContextAttributesPtr desired, DSpContextReference *context, DisplayIDType displayID);
OSStatus DSpProcessEvent(EventRecord *event, Boolean *processed);
OSStatus DSpSetBlankingColor(const RGBColor *color);
OSStatus DSpSetDebugMode(Boolean debugMode);
OSStatus DSpFindContextFromPoint(Point point, DSpContextReference *context);
OSStatus DSpGetMouse(Point *point);

OSStatus DSpContext_GetAttributes(DSpContextReferenceConst context, DSpContextAttributesPtr attributes);
OSStatus DSpContext_Reserve(DSpContextReference context, DSpContextAttributesPtr desired);
OSStatus DSpContext_Queue(DSpContextReference parent, DSpContextReference child, DSpContextAttributesPtr desired);
OSStatus DSpContext_Switch(DSpContextReference oldContext, DSpContextReference newContext);
OSStatus DSpContext_Release(DSpContextReference context);
OSStatus DSpContext_Dispose(DSpContextReference context);
OSStatus DSpContext_GetDisplayID(DSpContextReferenceConst context, DisplayIDType *displayID);
OSStatus DSpContext_GlobalToLocal(DSpContextReferenceConst context, Point *point);
OSStatus DSpContext_LocalToGlobal(DSpContextReferenceConst context, Point *point);
OSStatus DSpContext_GetMonitorFrequency(DSpContextReferenceConst context, Fixed *frequency);
OSStatus DSpContext_SetState(DSpContextReference context, DSpContextState state);
OSStatus DSpContext_GetState(DSpContextReferenceConst context, DSpContextState *state);
OSStatus DSpContext_IsBusy(DSpContextReferenceConst context, Boolean *busy);
OSStatus DSpContext_FadeGammaOut(DSpContextReference context, RGBColor *zeroColor);
OSStatus DSpContext_FadeGammaIn(DSpContextReference context, RGBColor *zeroColor);
OSStatus DSpContext_FadeGamma(DSpContextReference context, SInt32 percent, RGBColor *zeroColor);
OSStatus DSpContext_SwapBuffers(DSpContextReference context, DSpCallbackUPP busyProc, void *refCon);
OSStatus DSpContext_GetBackBuffer(DSpContextReference context, DSpBufferKind kind, CGrafPtr *buffer);
OSStatus DSpContext_GetFrontBuffer(DSpContextReferenceConst context, CGrafPtr *buffer);
OSStatus DSpContext_SetCLUTEntries(DSpContextReference context, const ColorSpec *entries, UInt16 first, UInt16 last);
OSStatus DSpContext_GetCLUTEntries(DSpContextReferenceConst context, ColorSpec *entries, UInt16 first, UInt16 last);

#ifdef __cplusplus
}
#endif

#endif
