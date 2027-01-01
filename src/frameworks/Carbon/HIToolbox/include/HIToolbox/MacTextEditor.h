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

// Multilingual Text Engine (MLTE), 32-bit only. Contract: Multilingual Text Engine Reference. Only the calls that
// Darling implements are declared.

#ifndef _MACTEXTEDITOR_H_
#define _MACTEXTEDITOR_H_

#ifndef __LP64__

#include <HIToolbox/Events.h>
#include <HIToolbox/Drag.h>
#include <HIToolbox/Menus.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/HIView.h>
#include <CoreServices/CoreServices.h>
#include <QD/QD.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 2)

typedef struct OpaqueTXNObject* TXNObject;
typedef UInt32 TXNVersionValue;
typedef UInt32 TXNFrameID;
typedef OptionBits TXNFeatureBits;
typedef OptionBits TXNInitOptions;
typedef OptionBits TXNFrameOptions;
typedef OptionBits TXNContinuousFlags;
typedef OptionBits TXNMatchOptions;
typedef UInt32 TXNFrameType;
typedef OSType TXNFileType;
typedef OSType TXNDataType;
typedef UInt32 TXNPermanentTextEncodingType;
typedef FourCharCode TXNControlTag;
typedef FourCharCode TXNTypeRunAttributes;
typedef UInt32 TXNActionKey;
typedef UInt32 TXNOffset;
typedef UInt32 TXNBackgroundType;
typedef Boolean TXNScrollBarState;
typedef void* TXNObjectRefcon;

enum {
	kTXNWillDefaultToATSUIMask = 1 << 0,
	kTXNWillDefaultToCarbonEventMask = 1 << 1
};

enum {
	kTXNDrawGrowIconMask = 1 << 0,
	kTXNShowWindowMask = 1 << 1,
	kTXNWantHScrollBarMask = 1 << 2,
	kTXNWantVScrollBarMask = 1 << 3,
	kTXNNoTSMEverMask = 1 << 4,
	kTXNReadOnlyMask = 1 << 5,
	kTXNNoKeyboardSyncMask = 1 << 6,
	kTXNNoSelectionMask = 1 << 7,
	kTXNSaveStylesAsSTYLResourceMask = 1 << 8,
	kOutputTextInUnicodeEncodingMask = 1 << 9,
	kTXNDoNotInstallDragProcsMask = 1 << 10,
	kTXNAlwaysWrapAtViewEdgeMask = 1 << 11,
	kTXNDontDrawCaretWhenInactiveMask = 1 << 12,
	kTXNDontDrawSelectionWhenInactiveMask = 1 << 13,
	kTXNSingleLineOnlyMask = 1 << 14,
	kTXNDisableDragAndDropMask = 1 << 15,
	kTXNMonostyledTextMask = 1 << 17
};

enum {
	kTXNTextEditStyleFrameType = 1
};

enum {
	kTXNTextFile = 'TEXT',
	kTXNUnicodeTextFile = 'utxt',
	kTXNTextensionFile = 'txtn'
};

enum {
	kTXNTextData = 'TEXT',
	kTXNUnicodeTextData = 'utxt',
	kTXNRichTextFormatData = 'RTF '
};

enum {
	kTXNSystemDefaultEncoding = 0,
	kTXNMacOSEncoding = 1,
	kTXNUnicodeEncoding = 2
};

enum {
	kTXNUseCurrentSelection = 0xFFFFFFFF,
	kTXNStartOffset = 0,
	kTXNEndOffset = 0x7FFFFFFF
};

enum {
	kTXNShowStart = false,
	kTXNShowEnd = true
};

enum {
	kScrollBarsAlwaysActive = true,
	kScrollBarsSyncWithFocus = false
};

enum {
	kTXNFlushDefault = 0,
	kTXNFlushLeft = 1,
	kTXNFlushRight = 2,
	kTXNCenter = 4,
	kTXNFullJust = 8
};

enum {
	kTXNIOPrivilegesTag = 'iopv',
	kTXNSelectionStateTag = 'slst',
	kTXNWordWrapStateTag = 'wwrs',
	kTXNKeyboardSyncStateTag = 'kbsy',
	kTXNRefConTag = 'rfcn',
	kTXNMarginsTag = 'marg',
	kTXNJustificationTag = 'just',
	kTXNNoUserIOTag = 'nuio',
	kTXNDisableDragAndDropTag = 'drag'
};

enum {
	kTXNReadWrite = false,
	kTXNReadOnly = true
};

enum {
	kTXNAutoWrap = false,
	kTXNNoAutoWrap = true
};

enum {
	kTXNQDFontNameAttribute = 'fntn',
	kTXNQDFontFamilyIDAttribute = 'font',
	kTXNQDFontSizeAttribute = 'size',
	kTXNQDFontStyleAttribute = 'face',
	kTXNQDFontColorAttribute = 'klor'
};

enum {
	kTXNQDFontNameAttributeSize = sizeof(Str255),
	kTXNQDFontFamilyIDAttributeSize = sizeof(SInt16),
	kTXNQDFontSizeAttributeSize = sizeof(SInt16),
	kTXNFontSizeAttributeSize = sizeof(Fixed),
	kTXNQDFontStyleAttributeSize = sizeof(Style),
	kTXNQDFontColorAttributeSize = sizeof(RGBColor)
};

enum {
	kTXNFontContinuousMask = 1 << 0,
	kTXNSizeContinuousMask = 1 << 1,
	kTXNStyleContinuousMask = 1 << 2,
	kTXNColorContinuousMask = 1 << 3
};

enum {
	kTXNIgnoreCaseMask = 1 << 0,
	kTXNEntireWordMask = 1 << 1
};

enum {
	kTXNBackgroundTypeRGB = 1
};

enum {
	kTXNTypingAction = 0,
	kTXNCutAction = 1,
	kTXNPasteAction = 2,
	kTXNClearAction = 3,
	kTXNChangeFontAction = 4,
	kTXNChangeFontColorAction = 5,
	kTXNChangeFontSizeAction = 6,
	kTXNChangeStyleAction = 7,
	kTXNAlignLeftAction = 8,
	kTXNAlignCenterAction = 9,
	kTXNAlignRightAction = 10,
	kTXNDropAction = 11,
	kTXNMoveAction = 12,
	kTXNFontFeatureAction = 13,
	kTXNFontVariationAction = 14,
	kTXNUndoLastAction = 1024
};

typedef struct TXNLongRect { SInt32 top, left, bottom, right; } TXNLongRect;
typedef struct TXNMargins {
	SInt16 topMargin;
	SInt16 leftMargin;
	SInt16 bottomMargin;
	SInt16 rightMargin;
} TXNMargins;

typedef struct TXNTab {
	SInt16 value;
	SInt8 tabType;
	UInt8 filler;
} TXNTab;

typedef union TXNControlData {
	unsigned long uValue;
	long sValue;
	TXNTab tabValue;
	TXNMargins* marginsPtr;
} TXNControlData;

typedef union TXNAttributeData {
	void* dataPtr;
	UInt32 dataValue;
} TXNAttributeData;

typedef struct TXNTypeAttributes {
	TXNTypeRunAttributes tag;
	ByteCount size;
	TXNAttributeData data;
} TXNTypeAttributes;

typedef struct TXNMacOSPreferredFontDescription {
	UInt32 fontID;
	Fixed pointSize;
	TextEncoding encoding;
	Style fontStyle;
} TXNMacOSPreferredFontDescription;

typedef struct TXNBackgroundData {
	RGBColor color;
} TXNBackgroundData;

typedef struct TXNBackground {
	TXNBackgroundType bgType;
	TXNBackgroundData bg;
} TXNBackground;

typedef struct TXNMatchTextRecord {
	const void* iTextPtr;
	long iTextToMatchLength;
	TextEncoding iTextEncoding;
} TXNMatchTextRecord;

typedef UInt32 TXNCommandEventSupportOptions;
enum {
	kTXNSupportEditCommandProcessing = 1 << 0,
	kTXNSupportEditCommandUpdating = 1 << 1,
	kTXNSupportSpellCheckCommandProcessing = 1 << 2,
	kTXNSupportSpellCheckCommandUpdating = 1 << 3,
	kTXNSupportFontCommandProcessing = 1 << 4,
	kTXNSupportFontCommandUpdating = 1 << 5
};

#define kHITextViewClassID CFSTR("com.apple.HITextView")
enum { kControlKindHITextView = 'hitx' };

typedef OptionBits TXNCountOptions;
enum {
	kTXNTextInputCountBit = 0,
	kTXNRunCountBit = 1,
	kTXNTextInputCountMask = 1L << kTXNTextInputCountBit,
	kTXNRunCountMask = 1L << kTXNRunCountBit,
	kTXNAllCountMask = kTXNTextInputCountMask | kTXNRunCountMask
};

OSStatus TXNGetCountForActionType(TXNObject iTXNObject, CFStringRef iActionTypeName, ItemCount* oCount);
OSStatus TXNClearCountForActionType(TXNObject iTXNObject, CFStringRef iActionTypeName);
OSErr TXNDragTracker(TXNObject iTXNObject, TXNFrameID iTXNFrameID, DragTrackingMessage iMessage,
	WindowRef iWindow, DragReference iDragReference, Boolean iDifferentObjectSameWindow);
OSErr TXNDragReceiver(TXNObject iTXNObject, TXNFrameID iTXNFrameID, WindowRef iWindow,
	DragReference iDragReference, Boolean iDifferentObjectSameWindow);
OSStatus TXNSetCommandEventSupport(TXNObject iTXNObject, TXNCommandEventSupportOptions iOptions);
OSStatus TXNGetCommandEventSupport(TXNObject iTXNObject, TXNCommandEventSupportOptions* oOptions);
OSStatus TXNSetSpellCheckAsYouType(TXNObject iTXNObject, Boolean iActivate);
Boolean TXNGetSpellCheckAsYouType(TXNObject iTXNObject);
OSStatus TXNSetEventTarget(TXNObject iTXNObject, HIObjectRef iEventTarget);
OSStatus TXNGetEventTarget(TXNObject iTXNObject, HIObjectRef* oEventTarget);
OSStatus TXNGetAccessibilityHIObject(TXNObject iTXNObject, HIObjectRef* oHIObjectRef);
OSStatus HITextViewCreate(const HIRect* inBoundsRect, OptionBits inOptions, TXNFrameOptions inTXNFrameOptions, HIViewRef* outTextView);
TXNObject HITextViewGetTXNObject(HIViewRef inTextView);
OSStatus HITextViewSetBackgroundColor(HIViewRef inTextView, CGColorRef inColor);
OSStatus HITextViewCopyBackgroundColor(HIViewRef inTextView, CGColorRef* outColor);
OSStatus TXNGetActionChangeCount(TXNObject iTXNObject, TXNCountOptions iOptions, ItemCount* oCount);
OSStatus TXNClearActionChangeCount(TXNObject iTXNObject, TXNCountOptions iOptions);

#pragma pack(pop)

typedef OSStatus (*TXNFindProcPtr)(const TXNMatchTextRecord* matchData, TXNDataType iDataType, TXNMatchOptions iMatchOptions,
	const void* iSearchTextPtr, TextEncoding encoding, TXNOffset absStartOffset, ByteCount searchTextLength,
	TXNOffset* oStartMatch, TXNOffset* oEndMatch, Boolean* ofound, URefCon refCon);
typedef TXNFindProcPtr TXNFindUPP;

typedef UInt32 TXNScrollBarOrientation;
enum { kTXNHorizontal = 0, kTXNVertical = 1 };

typedef UInt32 TXNScrollUnit;
enum {
	kTXNScrollUnitsInPixels = 0,
	kTXNScrollUnitsInLines = 1,
	kTXNScrollUnitsInViewRects = 2,
};

typedef UInt32 TXNRectKey;
enum {
	kTXNViewRectKey = 0,
	kTXNDestinationRectKey = 1,
	kTXNTextRectKey = 2,
	kTXNVerticalScrollBarRectKey = 3,
	kTXNHorizontalScrollBarRectKey = 4,
};

typedef OptionBits TXNDrawItems;
enum {
	kTXNDrawItemScrollbarsBit = 0,
	kTXNDrawItemTextBit = 1,
	kTXNDrawItemTextAndSelectionBit = 2,
	kTXNDrawItemScrollbarsMask = 1 << kTXNDrawItemScrollbarsBit,
	kTXNDrawItemTextMask = 1 << kTXNDrawItemTextBit,
	kTXNDrawItemTextAndSelectionMask = 1 << kTXNDrawItemTextAndSelectionBit,
	kTXNDrawItemAllMask = 0xFFFFFFFFu,
};

typedef CFStringRef (*TXNActionNameMapperProcPtr)(CFStringRef actionName, UInt32 commandID, void* inUserData);
typedef CFStringRef (*TXNActionKeyMapperProcPtr)(TXNActionKey actionKey, UInt32 commandID);
typedef void (*TXNContextualMenuSetupProcPtr)(MenuRef iContextualMenu, TXNObject object, void* inUserData);
typedef void (*TXNScrollInfoProcPtr)(SInt32 iValue, SInt32 iMaximumValue, TXNScrollBarOrientation iScrollBarOrientation,
	SInt32 iRefCon);
typedef TXNActionNameMapperProcPtr TXNActionNameMapperUPP;
typedef TXNActionKeyMapperProcPtr TXNActionKeyMapperUPP;
typedef TXNContextualMenuSetupProcPtr TXNContextualMenuSetupUPP;
OSStatus TXNSetContextualMenuSetup(TXNObject iTXNObject, TXNContextualMenuSetupUPP iMenuSetupProc, const void* iUserData);
typedef TXNScrollInfoProcPtr TXNScrollInfoUPP;

TXNFindUPP NewTXNFindUPP(TXNFindProcPtr userRoutine);
TXNActionNameMapperUPP NewTXNActionNameMapperUPP(TXNActionNameMapperProcPtr userRoutine);
TXNContextualMenuSetupUPP NewTXNContextualMenuSetupUPP(TXNContextualMenuSetupProcPtr userRoutine);
TXNScrollInfoUPP NewTXNScrollInfoUPP(TXNScrollInfoProcPtr userRoutine);
void DisposeTXNFindUPP(TXNFindUPP userUPP);
void DisposeTXNActionNameMapperUPP(TXNActionNameMapperUPP userUPP);
void DisposeTXNContextualMenuSetupUPP(TXNContextualMenuSetupUPP userUPP);
void DisposeTXNScrollInfoUPP(TXNScrollInfoUPP userUPP);
OSStatus InvokeTXNFindUPP(const TXNMatchTextRecord* matchData, TXNDataType iDataType, TXNMatchOptions
	iMatchOptions, const void* iSearchTextPtr, TextEncoding encoding, TXNOffset absStartOffset, ByteCount
	searchTextLength, TXNOffset* oStartMatch, TXNOffset* oEndMatch, Boolean* ofound, UInt32 refCon, TXNFindUPP
	userUPP);
CFStringRef InvokeTXNActionNameMapperUPP(CFStringRef actionName, UInt32 commandID, void* inUserData,
	TXNActionNameMapperUPP userUPP);
void InvokeTXNContextualMenuSetupUPP(MenuRef iContextualMenu, TXNObject object, void* inUserData,
	TXNContextualMenuSetupUPP userUPP);
void InvokeTXNScrollInfoUPP(SInt32 iValue, SInt32 iMaximumValue, TXNScrollBarOrientation iScrollBarOrientation,
	SInt32 iRefCon, TXNScrollInfoUPP userUPP);
OSStatus TXNDrawObject(TXNObject iTXNObject, const HIRect* iClipRect, TXNDrawItems iDrawItems);
OSStatus TXNBeginActionGroup(TXNObject iTXNObject, CFStringRef iActionGroupName);
OSStatus TXNEndActionGroup(TXNObject iTXNObject);
Boolean TXNCanUndoAction(TXNObject iTXNObject, CFStringRef* oActionName);
Boolean TXNCanRedoAction(TXNObject iTXNObject, CFStringRef* oActionName);
OSStatus TXNSetActionNameMapper(TXNObject iTXNObject, TXNActionNameMapperUPP iStringForKeyProc, const void*
	iUserData);
OSStatus TXNCountRunsInRange(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, ItemCount*
	oRunCount);
OSStatus TXNGetIndexedRunInfoFromRange(TXNObject iTXNObject, ItemCount iIndex, TXNOffset iStartOffset, TXNOffset
	iEndOffset, TXNOffset* oRunStartOffset, TXNOffset* oRunEndOffset, TXNDataType* oRunDataType, ItemCount
	iTypeAttributeCount, TXNTypeAttributes* ioTypeAttributes);
OSStatus TXNFlattenObjectToCFDataRef(TXNObject iTXNObject, TXNDataType iTXNDataType, CFDataRef* oDataRef);
void TXNSetHIRectBounds(TXNObject iTXNObject, const HIRect* iViewRect, const HIRect* iDestinationRect, Boolean
	iUpdate);
OSStatus TXNGetHIRect(TXNObject iTXNObject, TXNRectKey iTXNRectKey, HIRect* oRectangle);
void TXNRecalcTextLayout(TXNObject iTXNObject);
OSStatus TXNScroll(TXNObject iTXNObject, TXNScrollUnit iVerticalScrollUnit, TXNScrollUnit iHorizontalScrollUnit,
	SInt32* ioVerticalDelta, SInt32* ioHorizontalDelta);
void TXNRegisterScrollInfoProc(TXNObject iTXNObject, TXNScrollInfoUPP iTXNScrollInfoUPP, SInt32 iRefCon);
OSStatus TXNSetScrollbarState(TXNObject iTXNObject, TXNScrollBarState iActiveState);
OSStatus TXNHIPointToOffset(TXNObject iTXNObject, const HIPoint* iHIPoint, TXNOffset* oOffset);
OSStatus TXNOffsetToHIPoint(TXNObject iTXNObject, TXNOffset iOffset, HIPoint* oHIPoint);
TXNActionKeyMapperUPP NewTXNActionKeyMapperUPP(TXNActionKeyMapperProcPtr userRoutine);
void DisposeTXNActionKeyMapperUPP(TXNActionKeyMapperUPP userUPP);
CFStringRef InvokeTXNActionKeyMapperUPP(TXNActionKey actionKey, UInt32 commandID, TXNActionKeyMapperUPP userUPP);
OSStatus TXNIsObjectAttachedToSpecificWindow(TXNObject iTXNObject, WindowRef iWindow, Boolean* oAttached);
OSStatus TXNGetRectBounds(TXNObject iTXNObject, Rect* oViewRect, TXNLongRect* oDestinationRect, TXNLongRect*
	oTextRect);

typedef struct OpaqueTXNFontMenuObject* TXNFontMenuObject;
#define TXNGetFontMenuRef TXNGetFontMenuHandle

OSStatus TXNWriteRangeToCFURL(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, CFDictionaryRef
	iDataOptions, CFDictionaryRef iDocumentAttributes, CFURLRef iFileURL);
OSStatus TXNReadFromCFURL(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, CFDictionaryRef
	iDataOptions, CFURLRef iFileURL, CFDictionaryRef* oDocumentAttributes);
OSStatus TXNCopyTypeIdentifiersForRange(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset,
	CFArrayRef* oTypeIdentifiersForRange);
OSStatus TXNPageSetup(TXNObject iTXNObject);
OSStatus TXNPrint(TXNObject iTXNObject);
OSStatus TXNSetFontDefaults(TXNObject iTXNObject, ItemCount iCount, const TXNMacOSPreferredFontDescription
	iFontDefaults[]);
OSStatus TXNGetFontDefaults(TXNObject iTXNObject, ItemCount* ioCount, TXNMacOSPreferredFontDescription
	oFontDefaults[]);
OSStatus TXNNewFontMenuObject(MenuRef iFontMenuHandle, SInt16 iMenuID, SInt16 iStartHierMenuID, TXNFontMenuObject*
	oTXNFontMenuObject);
OSStatus TXNGetFontMenuHandle(TXNFontMenuObject iTXNFontMenuObject, MenuRef* oFontMenuHandle);
OSStatus TXNDisposeFontMenuObject(TXNFontMenuObject iTXNFontMenuObject);
OSStatus TXNDoFontMenuSelection(TXNObject iTXNObject, TXNFontMenuObject iTXNFontMenuObject, SInt16 iMenuID, SInt16
	iMenuItem);
OSStatus TXNPrepareFontMenu(TXNObject iTXNObject, TXNFontMenuObject iTXNFontMenuObject);
OSStatus TXNSetDataFromCFURLRef(TXNObject iTXNObject, CFURLRef iURL, TXNOffset iStartOffset, TXNOffset iEndOffset);

OSStatus TXNInitTextension(const TXNMacOSPreferredFontDescription iDefaultFonts[], ItemCount iCountDefaultFonts, TXNInitOptions iUsageFlags);
void TXNTerminateTextension(void);
TXNVersionValue TXNVersionInformation(TXNFeatureBits* oFeatureFlags);

OSStatus TXNNewObject(const FSSpec* iFileSpec, WindowRef iWindow, const Rect* iFrame, TXNFrameOptions iFrameOptions,
	TXNFrameType iFrameType, TXNFileType iFileType, TXNPermanentTextEncodingType iPermanentEncoding, TXNObject* oTXNObject,
	TXNFrameID* oTXNFrameID, TXNObjectRefcon iRefCon);
OSStatus TXNCreateObject(const HIRect* iFrameRect, TXNFrameOptions iFrameOptions, TXNObject* oTXNObject);
void TXNDeleteObject(TXNObject iTXNObject);
OSStatus TXNAttachObjectToWindow(TXNObject iTXNObject, GWorldPtr iWindow, Boolean iIsActualWindow);
OSStatus TXNAttachObjectToWindowRef(TXNObject iTXNObject, WindowRef iWindowRef);
Boolean TXNIsObjectAttachedToWindow(TXNObject iTXNObject);
WindowRef TXNGetWindowRef(TXNObject iTXNObject);
void TXNSetFrameBounds(TXNObject iTXNObject, SInt32 iTop, SInt32 iLeft, SInt32 iBottom, SInt32 iRight, TXNFrameID iTXNFrameID);
void TXNResizeFrame(TXNObject iTXNObject, UInt32 iWidth, UInt32 iHeight, TXNFrameID iTXNFrameID);
void TXNGetViewRect(TXNObject iTXNObject, Rect* oViewRect);
void TXNSetViewRect(TXNObject iTXNObject, const Rect* iViewRect);
void TXNSetRectBounds(TXNObject iTXNObject, const Rect* iViewRect, const TXNLongRect* iDestinationRect, Boolean iUpdate);

OSStatus TXNSetData(TXNObject iTXNObject, TXNDataType iDataType, const void* iDataPtr, ByteCount iDataSize,
	TXNOffset iStartOffset, TXNOffset iEndOffset);
OSStatus TXNGetData(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, Handle* oDataHandle);
OSStatus TXNGetDataEncoded(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, Handle* oDataHandle, TXNDataType iEncoding);
ByteCount TXNDataSize(TXNObject iTXNObject);
OSStatus TXNSetSelection(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset);
void TXNGetSelection(TXNObject iTXNObject, TXNOffset* oStartOffset, TXNOffset* oEndOffset);
void TXNShowSelection(TXNObject iTXNObject, Boolean iShowEnd);
void TXNSelectAll(TXNObject iTXNObject);
Boolean TXNIsSelectionEmpty(TXNObject iTXNObject);
OSStatus TXNOffsetToPoint(TXNObject iTXNObject, TXNOffset iOffset, Point* oPoint);
OSStatus TXNPointToOffset(TXNObject iTXNObject, Point iPoint, TXNOffset* oOffset);

void TXNClick(TXNObject iTXNObject, const EventRecord* iEvent);
void TXNKeyDown(TXNObject iTXNObject, const EventRecord* iEvent);
void TXNAdjustCursor(TXNObject iTXNObject, RgnHandle ioCursorRgn);
void TXNFocus(TXNObject iTXNObject, Boolean iBecomingFocused);
OSStatus TXNActivate(TXNObject iTXNObject, TXNFrameID iTXNFrameID, TXNScrollBarState iActiveState);
void TXNIdle(TXNObject iTXNObject);
UInt32 TXNGetSleepTicks(TXNObject iTXNObject);
void TXNUpdate(TXNObject iTXNObject);
void TXNDraw(TXNObject iTXNObject, GWorldPtr iDrawPort);

typedef OptionBits TXNTextBoxOptions;
enum
{
	kTXNSetFlushnessMask = 1 << 0,
	kTXNSetJustificationMask = 1 << 1,
	kTXNUseFontFallBackMask = 1 << 2,
	kTXNRotateTextMask = 1 << 3,
	kTXNUseVerticalTextMask = 1 << 4,
	kTXNDontUpdateBoxRectMask = 1 << 5,
	kTXNDontDrawTextMask = 1 << 6,
	kTXNUseCGContextRefMask = 1 << 7,
	kTXNDontWrapTextMask = 1 << 9
};

struct TXNTextBoxOptionsData
{
	TXNTextBoxOptions optionTags;
	Fract flushness;
	Fract justification;
	Fixed rotation;
	void* options;
};
typedef struct TXNTextBoxOptionsData TXNTextBoxOptionsData;

struct OpaqueATSUStyle;
OSStatus TXNDrawUnicodeTextBox(const UniChar iText[], UniCharCount iLen, Rect* ioBox, struct OpaqueATSUStyle* iStyle,
	const TXNTextBoxOptionsData* iOptions);
OSStatus TXNDrawCFStringTextBox(CFStringRef iText, Rect* ioBox, struct OpaqueATSUStyle* iStyle, const TXNTextBoxOptionsData* iOptions);
void TXNForceUpdate(TXNObject iTXNObject);
void TXNZoomWindow(TXNObject iTXNObject, SInt16 iPart);
void TXNGrowWindow(TXNObject iTXNObject, const EventRecord* iEvent);

OSStatus TXNCut(TXNObject iTXNObject);
OSStatus TXNCopy(TXNObject iTXNObject);
OSStatus TXNPaste(TXNObject iTXNObject);
OSStatus TXNClear(TXNObject iTXNObject);
Boolean TXNCanUndo(TXNObject iTXNObject, TXNActionKey* oTXNActionKey);
Boolean TXNCanRedo(TXNObject iTXNObject, TXNActionKey* oTXNActionKey);
void TXNUndo(TXNObject iTXNObject);
void TXNRedo(TXNObject iTXNObject);
OSStatus TXNClearUndo(TXNObject iTXNObject);
Boolean TXNIsScrapPastable(void);
OSStatus TXNConvertToPublicScrap(void);
OSStatus TXNConvertFromPublicScrap(void);
ItemCount TXNGetChangeCount(TXNObject iTXNObject);

OSStatus TXNSetTXNObjectControls(TXNObject iTXNObject, Boolean iClearAll, ItemCount iControlCount,
	const TXNControlTag iControlTags[], const TXNControlData iControlData[]);
OSStatus TXNGetTXNObjectControls(TXNObject iTXNObject, ItemCount iControlCount, const TXNControlTag iControlTags[],
	TXNControlData oControlData[]);
OSStatus TXNSetTypeAttributes(TXNObject iTXNObject, ItemCount iAttrCount, const TXNTypeAttributes iAttributes[],
	TXNOffset iStartOffset, TXNOffset iEndOffset);
OSStatus TXNGetContinuousTypeAttributes(TXNObject iTXNObject, TXNContinuousFlags* oContinuousFlags, ItemCount iCount,
	TXNTypeAttributes ioTypeAttributes[]);
OSStatus TXNSetBackground(TXNObject iTXNObject, const TXNBackground* iBackgroundInfo);
OSStatus TXNEchoMode(TXNObject iTXNObject, UniChar iEchoCharacter, TextEncoding iEncoding, Boolean iOn);

OSStatus TXNFind(TXNObject iTXNObject, const TXNMatchTextRecord* iMatchTextDataPtr, TXNDataType iDataType,
	TXNMatchOptions iMatchOptions, TXNOffset iStartSearchOffset, TXNOffset iEndSearchOffset, TXNFindUPP iFindProc,
	SRefCon iRefCon, TXNOffset* oStartMatchOffset, TXNOffset* oEndMatchOffset);
OSStatus TXNSave(TXNObject iTXNObject, TXNFileType iType, OSType iResType, TXNPermanentTextEncodingType iPermanentEncoding,
	const FSSpec* iFileSpecification, SInt16 iDataReference, SInt16 iResourceReference);
OSStatus TXNRevert(TXNObject iTXNObject);
OSStatus TXNSetDataFromFile(TXNObject iTXNObject, SInt16 iFileRefNum, OSType iFileType, ByteCount iFileLength,
	TXNOffset iStartOffset, TXNOffset iEndOffset);
OSStatus TXNGetLineCount(TXNObject iTXNObject, ItemCount* oLineTotal);
OSStatus TXNGetLineMetrics(TXNObject iTXNObject, unsigned long iLineNumber, Fixed* oLineWidth, Fixed* oLineHeight);

#ifdef __cplusplus
}
#endif

#endif // !__LP64__

#endif
