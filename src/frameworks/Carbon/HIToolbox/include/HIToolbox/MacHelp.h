/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Help Manager: the help tags of the Carbon Help Manager Reference and the balloon help of Inside Macintosh: More Macintosh
   Toolbox, "Help Manager". 32-bit only. */
#ifndef HITOOLBOX_MACHELP_H
#define HITOOLBOX_MACHELP_H

#include <CoreServices/CoreServices.h>
#include <QD/QD.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Menus.h>
#include <HIToolbox/TextEdit.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__

#pragma pack(push, 2)

/* the ID of the Help menu */
enum { kHMHelpMenuID = -16490 };

struct HMStringResType
{
	SInt16 hmmResID;
	SInt16 hmmIndex;
};
typedef struct HMStringResType HMStringResType;

/* ---- help tags ---- */

enum { kMacHelpVersion = 3 };

typedef OSType HMContentType;
enum
{
	kHMNoContent = 'none',
	kHMCFStringContent = 'cfst',
	kHMCFStringLocalizedContent = 'cfsl',
	kHMPascalStrContent = 'pstr',
	kHMStringResContent = 'str#',
	kHMTEHandleContent = 'txth',
	kHMTextResContent = 'text',
	kHMStrResContent = 'str '
};

typedef SInt16 HMTagDisplaySide;
enum
{
	kHMDefaultSide = 0,
	kHMOutsideTopScriptAligned = 1,
	kHMOutsideLeftCenterAligned = 2,
	kHMOutsideBottomScriptAligned = 3,
	kHMOutsideRightCenterAligned = 4,
	kHMOutsideTopLeftAligned = 5,
	kHMOutsideTopRightAligned = 6,
	kHMOutsideLeftTopAligned = 7,
	kHMOutsideLeftBottomAligned = 8,
	kHMOutsideBottomLeftAligned = 9,
	kHMOutsideBottomRightAligned = 10,
	kHMOutsideRightTopAligned = 11,
	kHMOutsideRightBottomAligned = 12,
	kHMOutsideTopCenterAligned = 13,
	kHMOutsideBottomCenterAligned = 14
};

enum { kHMMinimumContentIndex = 0, kHMMaximumContentIndex = 1 };

struct HMHelpContent
{
	HMContentType contentType;
	union
	{
		CFStringRef tagCFString;
		Str255 tagString;
		HMStringResType tagStringRes;
		TEHandle tagTEHandle;
		SInt16 tagTextRes;
		SInt16 tagStrRes;
	} u;
};
typedef struct HMHelpContent HMHelpContent;

struct HMHelpContentRec
{
	SInt32 version;
	Rect absHotRect;
	HMTagDisplaySide tagSide;
	HMHelpContent content[2];
};
typedef struct HMHelpContentRec HMHelpContentRec;
typedef HMHelpContentRec* HMHelpContentPtr;

typedef SInt16 HMContentRequest;
enum { kHMSupplyContent = 0, kHMDisposeContent = 1 };
typedef SInt16 HMContentProvidedType;
enum { kHMContentProvided = 0, kHMContentNotProvided = 1, kHMContentNotProvidedDontPropagate = 2 };

enum { kHMHideTagFade = 1 << 0, kHMHideTagImmediately = 1 << 1 };

struct MenuTrackingData;

typedef OSStatus (*HMControlContentProcPtr)(ControlRef inControl, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent);
typedef OSStatus (*HMWindowContentProcPtr)(WindowRef inWindow, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent);
typedef OSStatus (*HMMenuTitleContentProcPtr)(MenuRef inMenu, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent);
typedef OSStatus (*HMMenuItemContentProcPtr)(const struct MenuTrackingData* inTrackingData, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent);
typedef HMControlContentProcPtr HMControlContentUPP;
typedef HMWindowContentProcPtr HMWindowContentUPP;
typedef HMMenuTitleContentProcPtr HMMenuTitleContentUPP;
typedef HMMenuItemContentProcPtr HMMenuItemContentUPP;

HMControlContentUPP NewHMControlContentUPP(HMControlContentProcPtr userRoutine);
HMWindowContentUPP NewHMWindowContentUPP(HMWindowContentProcPtr userRoutine);
HMMenuTitleContentUPP NewHMMenuTitleContentUPP(HMMenuTitleContentProcPtr userRoutine);
HMMenuItemContentUPP NewHMMenuItemContentUPP(HMMenuItemContentProcPtr userRoutine);
void DisposeHMControlContentUPP(HMControlContentUPP userUPP);
void DisposeHMWindowContentUPP(HMWindowContentUPP userUPP);
void DisposeHMMenuTitleContentUPP(HMMenuTitleContentUPP userUPP);
void DisposeHMMenuItemContentUPP(HMMenuItemContentUPP userUPP);
OSStatus InvokeHMControlContentUPP(ControlRef inControl, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMControlContentUPP userUPP);
OSStatus InvokeHMWindowContentUPP(WindowRef inWindow, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMWindowContentUPP userUPP);
OSStatus InvokeHMMenuTitleContentUPP(MenuRef inMenu, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMMenuTitleContentUPP userUPP);
OSStatus InvokeHMMenuItemContentUPP(const MenuTrackingData* inTrackingData, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMMenuItemContentUPP userUPP);

/* The content is copied (a CFString is retained). NULL removes it. */
typedef struct OpaqueDialogPtr* DialogRef;
OSStatus HMSetMenuHelpFromBalloonRsrc(MenuRef inMenu, SInt16 inHmnuRsrcID);
OSStatus HMSetDialogHelpFromBalloonRsrc(DialogRef inDialog, SInt16 inHdlgRsrcID, SInt16 inItemStart);

OSStatus HMSetControlHelpContent(ControlRef inControl, const HMHelpContentRec* inContent);
OSStatus HMGetControlHelpContent(ControlRef inControl, HMHelpContentRec* outContent);
OSStatus HMSetWindowHelpContent(WindowRef inWindow, const HMHelpContentRec* inContent);
OSStatus HMGetWindowHelpContent(WindowRef inWindow, HMHelpContentRec* outContent);
OSStatus HMSetMenuItemHelpContent(MenuRef inMenu, MenuItemIndex inItem, const HMHelpContentRec* inContent);
OSStatus HMGetMenuItemHelpContent(MenuRef inMenu, MenuItemIndex inItem, HMHelpContentRec* outContent);
OSStatus HMInstallControlContentCallback(ControlRef inControl, HMControlContentUPP inContentUPP);
OSStatus HMInstallWindowContentCallback(WindowRef inWindow, HMWindowContentUPP inContentUPP);
OSStatus HMInstallMenuTitleContentCallback(MenuRef inMenu, HMMenuTitleContentUPP inContentUPP);
OSStatus HMInstallMenuItemContentCallback(MenuRef inMenu, HMMenuItemContentUPP inContentUPP);
OSStatus HMGetControlContentCallback(ControlRef inControl, HMControlContentUPP* outContentUPP);
OSStatus HMGetWindowContentCallback(WindowRef inWindow, HMWindowContentUPP* outContentUPP);
OSStatus HMGetMenuTitleContentCallback(MenuRef inMenu, HMMenuTitleContentUPP* outContentUPP);
OSStatus HMGetMenuItemContentCallback(MenuRef inMenu, HMMenuItemContentUPP* outContentUPP);
OSStatus HMGetHelpMenu(MenuRef* outHelpMenu, MenuItemIndex* outFirstCustomItemIndex);
OSStatus HMSetHelpTagsDisplayed(Boolean inDisplayTags);
Boolean HMAreHelpTagsDisplayed(void);
OSStatus HMSetTagDelay(Duration inDelay);
OSStatus HMGetTagDelay(Duration* outDelay);
OSStatus HMDisplayTag(const HMHelpContentRec* inContent);
OSStatus HMHideTag(void);
OSStatus HMHideTagWithOptions(OptionBits inOptions);

/* ---- balloon help ---- */

enum
{
	khmmString = 1,
	khmmPict = 2,
	khmmStringRes = 3,
	khmmTEHandle = 4,
	khmmPictHandle = 5,
	khmmTERes = 6,
	khmmSTRRes = 7
};

enum { kHMRegularWindow = 0, kHMSaveBitsNoWindow = 1, kHMSaveBitsWindow = 2 };

struct HMMessageRecord
{
	SInt16 hmmHelpType;
	union
	{
		Str255 hmmString;
		SInt16 hmmPict;
		HMStringResType hmmStringRes;
		TEHandle hmmTEHandle;
		PicHandle hmmPictHandle;
		SInt16 hmmTERes;
		SInt16 hmmSTRRes;
	} u;
};
typedef struct HMMessageRecord HMMessageRecord;
typedef HMMessageRecord* HMMessageRecPtr;

/* whether the user has switched balloon help on, and the program's request to do so */
Boolean HMGetBalloons(void);
OSErr HMSetBalloons(Boolean flag);
/* whether a balloon is on the screen */
Boolean HMIsBalloon(void);
/* shows the message in a balloon at the tip (global coordinates); hmHelpDisabled when balloon help is off */
OSErr HMShowBalloon(const HMMessageRecord* message, Point tip, Rect* alternateRect, Ptr tipProc, SInt16 theProc, SInt16 variant,
	SInt16 method);
OSErr HMRemoveBalloon(void);
OSErr HMGetBalloonWindow(WindowRef* window);
/* the rectangle, at (0, 0), that a balloon of the message takes */
OSErr HMBalloonRect(const HMMessageRecord* message, Rect* rect);
/* the Help menu, made and added to the menu bar when there is none */
OSErr HMGetHelpMenuHandle(MenuRef* menu);
OSErr HMGetFont(SInt16* font);
OSErr HMGetFontSize(SInt16* size);
OSErr HMSetFont(SInt16 font);
OSErr HMSetFontSize(SInt16 size);
OSErr HMSetDialogResID(SInt16 resID);
OSErr HMGetDialogResID(SInt16* resID);
OSErr HMSetMenuResID(SInt16 menuID, SInt16 resID);
OSErr HMGetMenuResID(SInt16 menuID, SInt16* resID);

#pragma pack(pop)

#endif

#ifdef __cplusplus
}
#endif

#endif
