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

// The Drag Manager (Drag Manager Reference, Apple 2006; Inside Macintosh: Drag Manager)

#ifndef _HITOOLBOX_DRAG_H_
#define _HITOOLBOX_DRAG_H_

#include <CoreServices/CoreServices.h>
#include <CoreGraphics/CoreGraphics.h>
#include <HIServices/Pasteboard.h>
#include <QD/QD.h>
#include <HIToolbox/HIGeometry.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Events.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueDragRef* DragRef;
typedef DragRef DragReference;
typedef UInt32 DragItemRef;
typedef DragItemRef ItemReference;
typedef OSType FlavorType;
typedef UInt32 DragAttributes;
typedef UInt32 DragBehaviors;
typedef UInt32 DragImageFlags;
typedef UInt32 DragActions;
typedef UInt32 FlavorFlags;
typedef SInt16 DragRegionMessage;
typedef SInt16 DragTrackingMessage;
typedef SInt16 ZoomAcceleration;
typedef OSType StandardDropLocation;

enum {
	kDragHasLeftSenderWindow = 1 << 0,
	kDragInsideSenderApplication = 1 << 1,
	kDragInsideSenderWindow = 1 << 2,
	dragHasLeftSenderWindow = kDragHasLeftSenderWindow,
	dragInsideSenderApplication = kDragInsideSenderApplication,
	dragInsideSenderWindow = kDragInsideSenderWindow,
};

enum {
	kDragBehaviorNone = 0,
	kDragBehaviorZoomBackAnimation = 1 << 0,
};

enum {
	kDragRegionBegin = 1,
	kDragRegionDraw = 2,
	kDragRegionHide = 3,
	kDragRegionIdle = 4,
	kDragRegionEnd = 5,
	dragRegionBegin = kDragRegionBegin,
	dragRegionDraw = kDragRegionDraw,
	dragRegionHide = kDragRegionHide,
	dragRegionIdle = kDragRegionIdle,
	dragRegionEnd = kDragRegionEnd,
};

enum {
	kDragTrackingEnterHandler = 1,
	kDragTrackingEnterWindow = 2,
	kDragTrackingInWindow = 3,
	kDragTrackingLeaveWindow = 4,
	kDragTrackingLeaveHandler = 5,
	dragTrackingEnterHandler = kDragTrackingEnterHandler,
	dragTrackingEnterWindow = kDragTrackingEnterWindow,
	dragTrackingInWindow = kDragTrackingInWindow,
	dragTrackingLeaveWindow = kDragTrackingLeaveWindow,
	dragTrackingLeaveHandler = kDragTrackingLeaveHandler,
};

enum {
	flavorSenderOnly = 1 << 0,
	flavorSenderTranslated = 1 << 1,
	flavorNotSaved = 1 << 2,
	flavorSystemTranslated = 1 << 8,
	flavorDataPromised = 1 << 9,
};

enum {
	kDragActionNothing = 0,
	kDragActionCopy = 1 << 0,
	kDragActionAlias = 1 << 1,
	kDragActionGeneric = 1 << 2,
	kDragActionPrivate = 1 << 3,
	kDragActionMove = 1 << 4,
	kDragActionDelete = 1 << 5,
	kDragActionAll = (DragActions) 0xFFFFFFFF,
};

enum {
	kDragFlavorTypeHFS = 'hfs ',
	kDragFlavorTypePromiseHFS = 'phfs',
	flavorTypeHFS = kDragFlavorTypeHFS,
	flavorTypePromiseHFS = kDragFlavorTypePromiseHFS,
	flavorTypeDirectory = 'diry',
	kDragPromisedFlavorFindFile = 'rWm1',
	kDragPromisedFlavor = 'fssP',
	kDragPseudoCreatorVolumeOrDirectory = 'MACS',
	kDragPseudoFileTypeVolume = 'disk',
	kDragPseudoFileTypeDirectory = 'fold',
	kFlavorTypeClippingName = 'clnm',
	kFlavorTypeClippingFilename = 'clfn',
	kFlavorTypeUnicodeClippingName = 'ucln',
	kFlavorTypeUnicodeClippingFilename = 'uclf',
	kFlavorTypeDragToTrashOnly = 'fdtt',
	kFlavorTypeFinderNoTrackingBehavior = 'fntb',
};

enum {
	kDragStandardDropLocationTrash = 'trsh',
	kDragStandardDropLocationUnknown = 'unkn',
};

enum {
	kDragRegionAndImage = 1 << 4,
	kDragStandardTranslucency = 0,
	kDragDarkTranslucency = 1,
	kDragDarkerTranslucency = 2,
	kDragOpaqueTranslucency = 3,
	kDragStandardImage = kDragStandardTranslucency,
	kDragDarkImage = kDragDarkTranslucency,
	kDragDarkerImage = kDragDarkerTranslucency,
	kDragOpaqueImage = kDragOpaqueTranslucency,
};

enum {
	kZoomNoAcceleration = 0,
	kZoomAccelerate = 1,
	kZoomDecelerate = 2,
	zoomNoAcceleration = kZoomNoAcceleration,
	zoomAccelerate = kZoomAccelerate,
	zoomDecelerate = kZoomDecelerate,
};

#pragma pack(push, 2)
struct HFSFlavor {
	OSType fileType;
	OSType fileCreator;
	UInt16 fdFlags;
	FSSpec fileSpec;
};
typedef struct HFSFlavor HFSFlavor;

struct PromiseHFSFlavor {
	OSType fileType;
	OSType fileCreator;
	UInt16 fdFlags;
	FlavorType promisedFlavor;
};
typedef struct PromiseHFSFlavor PromiseHFSFlavor;
#pragma pack(pop)

typedef OSErr (*DragTrackingHandlerProcPtr)(DragTrackingMessage message, WindowRef theWindow, void* handlerRefCon, DragRef theDrag);
typedef OSErr (*DragReceiveHandlerProcPtr)(WindowRef theWindow, void* handlerRefCon, DragRef theDrag);
typedef OSErr (*DragSendDataProcPtr)(FlavorType theType, void* dragSendRefCon, DragItemRef theItemRef, DragRef theDrag);
typedef OSErr (*DragInputProcPtr)(Point* mouse, SInt16* modifiers, void* dragInputRefCon, DragRef theDrag);
typedef OSErr (*DragDrawingProcPtr)(DragRegionMessage message, RgnHandle showRegion, Point showOrigin, RgnHandle hideRegion,
	Point hideOrigin, void* dragDrawingRefCon, DragRef theDrag);
typedef DragTrackingHandlerProcPtr DragTrackingHandlerUPP;
typedef DragReceiveHandlerProcPtr DragReceiveHandlerUPP;
typedef DragSendDataProcPtr DragSendDataUPP;
typedef DragInputProcPtr DragInputUPP;
typedef DragDrawingProcPtr DragDrawingUPP;

DragTrackingHandlerUPP NewDragTrackingHandlerUPP(DragTrackingHandlerProcPtr userRoutine);
DragReceiveHandlerUPP NewDragReceiveHandlerUPP(DragReceiveHandlerProcPtr userRoutine);
DragSendDataUPP NewDragSendDataUPP(DragSendDataProcPtr userRoutine);
DragInputUPP NewDragInputUPP(DragInputProcPtr userRoutine);
DragDrawingUPP NewDragDrawingUPP(DragDrawingProcPtr userRoutine);
void DisposeDragTrackingHandlerUPP(DragTrackingHandlerUPP userUPP);
void DisposeDragReceiveHandlerUPP(DragReceiveHandlerUPP userUPP);
void DisposeDragSendDataUPP(DragSendDataUPP userUPP);
void DisposeDragInputUPP(DragInputUPP userUPP);
void DisposeDragDrawingUPP(DragDrawingUPP userUPP);
OSErr InvokeDragTrackingHandlerUPP(DragTrackingMessage message, WindowRef theWindow, void* handlerRefCon, DragRef theDrag,
	DragTrackingHandlerUPP userUPP);
OSErr InvokeDragReceiveHandlerUPP(WindowRef theWindow, void* handlerRefCon, DragRef theDrag, DragReceiveHandlerUPP userUPP);
OSErr InvokeDragSendDataUPP(FlavorType theType, void* dragSendRefCon, DragItemRef theItemRef, DragRef theDrag,
	DragSendDataUPP userUPP);
OSErr InvokeDragInputUPP(Point* mouse, SInt16* modifiers, void* dragInputRefCon, DragRef theDrag, DragInputUPP userUPP);
OSErr InvokeDragDrawingUPP(DragRegionMessage message, RgnHandle showRegion, Point showOrigin, RgnHandle hideRegion,
	Point hideOrigin, void* dragDrawingRefCon, DragRef theDrag, DragDrawingUPP userUPP);

#ifndef __LP64__

OSErr InstallTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowRef theWindow, void* handlerRefCon);
OSErr InstallReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowRef theWindow, void* handlerRefCon);
OSErr RemoveTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowRef theWindow);
OSErr RemoveReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowRef theWindow);

OSErr NewDrag(DragRef* theDrag);
OSErr DisposeDrag(DragRef theDrag);
OSStatus NewDragWithPasteboard(PasteboardRef inPasteboard, DragRef* outDrag);
OSStatus GetDragPasteboard(DragRef inDrag, PasteboardRef* outPasteboard);

OSErr AddDragItemFlavor(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, const void* dataPtr, Size dataSize,
	FlavorFlags theFlags);
OSErr SetDragItemFlavorData(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, const void* dataPtr, Size dataSize,
	UInt32 dataOffset);

OSErr SetDragSendProc(DragRef theDrag, DragSendDataUPP sendProc, void* dragSendRefCon);
OSErr SetDragInputProc(DragRef theDrag, DragInputUPP inputProc, void* dragInputRefCon);
OSErr SetDragDrawingProc(DragRef theDrag, DragDrawingUPP drawingProc, void* dragDrawingRefCon);

OSErr SetDragImage(DragRef theDrag, PixMapHandle imagePixMap, RgnHandle imageRgn, Point imageOffsetPt, DragImageFlags theImageFlags);
OSStatus SetDragImageWithCGImage(DragRef inDrag, CGImageRef inCGImage, const HIPoint* inImageOffsetPt, DragImageFlags inImageFlags);
OSErr ChangeDragBehaviors(DragRef theDrag, DragBehaviors inBehaviorsToSet, DragBehaviors inBehaviorsToClear);

OSErr TrackDrag(DragRef theDrag, const EventRecord* theEvent, RgnHandle theRegion);

OSErr CountDragItems(DragRef theDrag, UInt16* numItems);
OSErr GetDragItemReferenceNumber(DragRef theDrag, UInt16 index, DragItemRef* theItemRef);
OSErr CountDragItemFlavors(DragRef theDrag, DragItemRef theItemRef, UInt16* numFlavors);
OSErr GetFlavorType(DragRef theDrag, DragItemRef theItemRef, UInt16 index, FlavorType* theType);
OSErr GetFlavorFlags(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, FlavorFlags* theFlags);
OSErr GetFlavorDataSize(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, Size* dataSize);
OSErr GetFlavorData(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, void* dataPtr, Size* dataSize, UInt32 dataOffset);
OSErr GetDragItemBounds(DragRef theDrag, DragItemRef theItemRef, Rect* itemBounds);
OSErr SetDragItemBounds(DragRef theDrag, DragItemRef theItemRef, const Rect* itemBounds);

OSErr GetDropLocation(DragRef theDrag, AEDesc* dropLocation);
OSErr SetDropLocation(DragRef theDrag, const AEDesc* dropLocation);
OSStatus GetStandardDropLocation(DragRef theDrag, StandardDropLocation* outDropLocation);
OSStatus SetStandardDropLocation(DragRef theDrag, StandardDropLocation dropLocation);

OSErr GetDragAttributes(DragRef theDrag, DragAttributes* flags);
OSErr GetDragMouse(DragRef theDrag, Point* mouse, Point* globalPinnedMouse);
OSErr SetDragMouse(DragRef theDrag, Point globalPinnedMouse);
OSErr GetDragOrigin(DragRef theDrag, Point* globalInitialMouse);
OSErr GetDragModifiers(DragRef theDrag, SInt16* modifiers, SInt16* mouseDownModifiers, SInt16* mouseUpModifiers);

OSStatus GetDragAllowableActions(DragRef theDrag, DragActions* outActions);
OSStatus SetDragAllowableActions(DragRef theDrag, DragActions inActions, Boolean isLocal);
OSStatus GetDragDropAction(DragRef theDrag, DragActions* outAction);
OSStatus SetDragDropAction(DragRef theDrag, DragActions inAction);

OSErr ShowDragHilite(DragRef theDrag, RgnHandle hiliteFrame, Boolean inside);
OSErr HideDragHilite(DragRef theDrag);
OSErr DragPreScroll(DragRef theDrag, SInt16 dH, SInt16 dV);
OSErr DragPostScroll(DragRef theDrag);
OSErr UpdateDragHilite(DragRef theDrag, RgnHandle updateRgn);
OSErr GetDragHiliteColor(WindowRef window, RGBColor* color);

Boolean WaitMouseMoved(Point initialGlobalMouse);
OSErr ZoomRects(const Rect* fromRect, const Rect* toRect, SInt16 zoomSteps, ZoomAcceleration acceleration);
OSErr ZoomRegion(RgnHandle region, Point zoomDistance, SInt16 zoomSteps, ZoomAcceleration acceleration);

#endif // __LP64__

#ifdef __cplusplus
}
#endif

#endif // _HITOOLBOX_DRAG_H_
