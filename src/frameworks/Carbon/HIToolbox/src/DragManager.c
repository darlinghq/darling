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

// The Drag Manager (Drag Manager Reference, Apple 2006, and its appendix of deprecated functions; Inside Macintosh: Drag
// Manager). A drag runs inside the process that starts it: TrackDrag follows the mouse over the windows of this process,
// sends the tracking messages to the tracking handlers of the window under the mouse, and on the drop calls the receive
// handlers of the window under it. Drags to and from other processes or the host's window system are not done yet.

#include <HIToolbox/Drag.h>
#include <HIToolbox/CarbonEvents.h>
#include <CoreServices/CoreServices.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// UPPs are the procedure pointers themselves (as on every Mac OS X architecture)
DragTrackingHandlerUPP NewDragTrackingHandlerUPP(DragTrackingHandlerProcPtr userRoutine) { return userRoutine; }
DragReceiveHandlerUPP NewDragReceiveHandlerUPP(DragReceiveHandlerProcPtr userRoutine) { return userRoutine; }
DragSendDataUPP NewDragSendDataUPP(DragSendDataProcPtr userRoutine) { return userRoutine; }
DragInputUPP NewDragInputUPP(DragInputProcPtr userRoutine) { return userRoutine; }
DragDrawingUPP NewDragDrawingUPP(DragDrawingProcPtr userRoutine) { return userRoutine; }
void DisposeDragTrackingHandlerUPP(DragTrackingHandlerUPP userUPP) { (void) userUPP; }
void DisposeDragReceiveHandlerUPP(DragReceiveHandlerUPP userUPP) { (void) userUPP; }
void DisposeDragSendDataUPP(DragSendDataUPP userUPP) { (void) userUPP; }
void DisposeDragInputUPP(DragInputUPP userUPP) { (void) userUPP; }
void DisposeDragDrawingUPP(DragDrawingUPP userUPP) { (void) userUPP; }

OSErr InvokeDragTrackingHandlerUPP(DragTrackingMessage message, WindowRef theWindow, void* handlerRefCon, DragRef theDrag,
	DragTrackingHandlerUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(message, theWindow, handlerRefCon, theDrag);
}

OSErr InvokeDragReceiveHandlerUPP(WindowRef theWindow, void* handlerRefCon, DragRef theDrag, DragReceiveHandlerUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(theWindow, handlerRefCon, theDrag);
}

OSErr InvokeDragSendDataUPP(FlavorType theType, void* dragSendRefCon, DragItemRef theItemRef, DragRef theDrag,
	DragSendDataUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(theType, dragSendRefCon, theItemRef, theDrag);
}

OSErr InvokeDragInputUPP(Point* mouse, SInt16* modifiers, void* dragInputRefCon, DragRef theDrag, DragInputUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(mouse, modifiers, dragInputRefCon, theDrag);
}

OSErr InvokeDragDrawingUPP(DragRegionMessage message, RgnHandle showRegion, Point showOrigin, RgnHandle hideRegion,
	Point hideOrigin, void* dragDrawingRefCon, DragRef theDrag, DragDrawingUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(message, showRegion, showOrigin, hideRegion, hideOrigin, dragDrawingRefCon, theDrag);
}

#ifndef __LP64__

struct DragFlavor
{
	FlavorType type;
	FlavorFlags flags;
	UInt8* data;
	Size size;
	bool promised;   // added with no data: the send data procedure gives it when a receiver asks
	bool onPasteboard;   // the data is on the drag's pasteboard and is read when a receiver asks
};

struct DragItem
{
	DragItemRef ref;
	Rect bounds;
	bool hasBounds;
	struct DragFlavor* flavors;
	UInt16 flavorCount, flavorCapacity;
};

// The drag outline as it is on the screen: the region (in the local coordinates of the port) inverted with the gray pattern
struct DragOutline
{
	CGrafPtr port;
	RgnHandle shown;
};

struct OpaqueDragRef
{
	struct OpaqueDragRef* next;   // the list of drags that exist
	PasteboardRef pasteboard;   // NewDragWithPasteboard's, or the one GetDragPasteboard made
	bool fromPasteboard;        // the items are those of the pasteboard
	struct DragItem* items;
	UInt16 itemCount, itemCapacity;

	DragSendDataUPP sendProc;
	void* sendRefCon;
	DragInputUPP inputProc;
	void* inputRefCon;
	DragDrawingUPP drawingProc;
	void* drawingRefCon;

	PixMapHandle imagePixMap;
	RgnHandle imageRgn;
	Point imageOffset;
	DragImageFlags imageFlags;
	bool hasImage;
	CGImageRef cgImage;
	HIPoint cgImageOffset;
	DragBehaviors behaviors;

	bool started;    // TrackDrag has been called
	bool tracking;   // TrackDrag is running
	DragAttributes attributes;
	Point origin, mouse, pinned;
	SInt16 modifiers, downModifiers, upModifiers;

	AEDesc dropLocation;
	StandardDropLocation standardDropLocation;
	DragActions localActions, remoteActions, dropAction;

	struct DragOutline outline;

	// ShowDragHilite: the highlight region, in the local coordinates of its port
	CGrafPtr hilitePort;
	RgnHandle hiliteRgn;
	bool hiliteShown;
};

struct DragHandler
{
	void* proc;
	WindowRef window;   // NULL: every window of the application
	void* refCon;
};

struct HandlerList
{
	struct DragHandler* entries;
	size_t count, capacity;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct OpaqueDragRef* g_drags;
static struct HandlerList g_tracking, g_receive;

// A drag that exists; called with g_lock held
static bool isDrag(DragRef drag)
{
	for (struct OpaqueDragRef* d = g_drags; d; d = d->next)
		if (d == drag)
			return true;
	return false;
}

static bool validDrag(DragRef drag)
{
	pthread_mutex_lock(&g_lock);
	bool valid = drag && isDrag(drag);
	pthread_mutex_unlock(&g_lock);
	return valid;
}

static struct DragItem* findItem(DragRef drag, DragItemRef ref)
{
	for (UInt16 i = 0; i < drag->itemCount; i++)
		if (drag->items[i].ref == ref)
			return &drag->items[i];
	return NULL;
}

static struct DragFlavor* findFlavor(struct DragItem* item, FlavorType type)
{
	for (UInt16 i = 0; i < item->flavorCount; i++)
		if (item->flavors[i].type == type)
			return &item->flavors[i];
	return NULL;
}

static void syncFromPasteboard(DragRef drag);
static CFStringRef copyFlavorIdentifier(FlavorType type);

// The item and its flavor, or the error of the one that is missing
static OSErr lookUp(DragRef drag, DragItemRef ref, FlavorType type, struct DragItem** outItem, struct DragFlavor** outFlavor)
{
	if (!validDrag(drag))
		return badDragRefErr;
	syncFromPasteboard(drag);

	struct DragItem* item = findItem(drag, ref);

	if (!item)
		return badDragItemErr;
	if (outItem)
		*outItem = item;
	if (outFlavor && !(*outFlavor = findFlavor(item, type)))
		return badDragFlavorErr;
	return noErr;
}

#pragma mark Handlers

static OSErr installHandler(struct HandlerList* list, void* proc, WindowRef window, void* refCon)
{
	OSErr err = noErr;

	if (!proc)
		return paramErr;
	pthread_mutex_lock(&g_lock);
	for (size_t i = 0; i < list->count; i++)
		if (list->entries[i].proc == proc && list->entries[i].window == window)
		{
			err = duplicateHandlerErr;
			goto out;
		}
	if (list->count == list->capacity)
	{
		size_t capacity = list->capacity ? 2 * list->capacity : 8;
		struct DragHandler* entries = realloc(list->entries, capacity * sizeof(*entries));

		if (!entries)
		{
			err = memFullErr;
			goto out;
		}
		list->entries = entries;
		list->capacity = capacity;
	}
	list->entries[list->count++] = (struct DragHandler) { proc, window, refCon };
out:
	pthread_mutex_unlock(&g_lock);
	return err;
}

static OSErr removeHandler(struct HandlerList* list, void* proc, WindowRef window)
{
	OSErr err = handlerNotFoundErr;

	pthread_mutex_lock(&g_lock);
	for (size_t i = 0; i < list->count; i++)
		if (list->entries[i].proc == proc && list->entries[i].window == window)
		{
			memmove(&list->entries[i], &list->entries[i + 1], (list->count - i - 1) * sizeof(list->entries[0]));
			list->count--;
			err = noErr;
			break;
		}
	pthread_mutex_unlock(&g_lock);
	return err;
}

OSErr InstallTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowRef theWindow, void* handlerRefCon)
{
	return installHandler(&g_tracking, (void*) trackingHandler, theWindow, handlerRefCon);
}

OSErr InstallReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowRef theWindow, void* handlerRefCon)
{
	return installHandler(&g_receive, (void*) receiveHandler, theWindow, handlerRefCon);
}

OSErr RemoveTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowRef theWindow)
{
	return removeHandler(&g_tracking, (void*) trackingHandler, theWindow);
}

OSErr RemoveReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowRef theWindow)
{
	return removeHandler(&g_receive, (void*) receiveHandler, theWindow);
}

// The handlers that serve a window: those installed on it, then those installed for every window. A snapshot, which the
// caller frees, so that a handler may install or remove handlers while it runs. No window: no handlers.
static struct DragHandler* handlersFor(struct HandlerList* list, WindowRef window, size_t* outCount)
{
	struct DragHandler* result = NULL;
	size_t count = 0;

	*outCount = 0;
	if (!window)
		return NULL;
	pthread_mutex_lock(&g_lock);
	result = malloc((list->count ? list->count : 1) * sizeof(*result));
	if (result)
	{
		for (size_t i = 0; i < list->count; i++)
			if (list->entries[i].window == window)
				result[count++] = list->entries[i];
		for (size_t i = 0; i < list->count; i++)
			if (list->entries[i].window == NULL)
				result[count++] = list->entries[i];
	}
	pthread_mutex_unlock(&g_lock);
	*outCount = count;
	return result;
}

static bool hasProc(const struct DragHandler* set, size_t count, void* proc)
{
	for (size_t i = 0; i < count; i++)
		if (set[i].proc == proc)
			return true;
	return false;
}

// Whether proc came earlier in the set: a handler that serves a window twice hears each message once
static bool seenBefore(const struct DragHandler* set, size_t index)
{
	return hasProc(set, index, set[index].proc);
}

#pragma mark Drags

OSErr NewDrag(DragRef* theDrag)
{
	if (!theDrag)
		return paramErr;

	// the reference is what a program holds and passes back: it is made in the heap of the records (MacRecordHeap.h)
	struct OpaqueDragRef* drag = _RecordNewPtr(sizeof(*drag));

	if (!drag)
		return memFullErr;
	drag->behaviors = kDragBehaviorZoomBackAnimation;
	drag->standardDropLocation = kDragStandardDropLocationUnknown;
	drag->localActions = drag->remoteActions = kDragActionAll;
	drag->dropAction = kDragActionNothing;
	drag->dropLocation.descriptorType = typeNull;
	drag->dropLocation.dataHandle = NULL;
	pthread_mutex_lock(&g_lock);
	drag->next = g_drags;
	g_drags = drag;
	pthread_mutex_unlock(&g_lock);
	*theDrag = drag;
	return noErr;
}

OSStatus NewDragWithPasteboard(PasteboardRef inPasteboard, DragRef* outDrag)
{
	if (!inPasteboard || !outDrag)
		return paramErr;

	OSErr err = NewDrag(outDrag);

	if (err != noErr)
		return err;
	CFRetain(inPasteboard);
	(*outDrag)->pasteboard = inPasteboard;
	(*outDrag)->fromPasteboard = true;
	return noErr;
}

OSStatus GetDragPasteboard(DragRef inDrag, PasteboardRef* outPasteboard)
{
	if (!outPasteboard)
		return paramErr;
	*outPasteboard = NULL;
	if (!validDrag(inDrag))
		return badDragRefErr;
	if (!inDrag->pasteboard)
	{
		OSStatus status = PasteboardCreate(kPasteboardUniqueName, &inDrag->pasteboard);

		if (status == noErr)
			status = PasteboardClear(inDrag->pasteboard);
		if (status != noErr)
			return status;
	}
	// The flavors the program added itself are put on the pasteboard. A promised one is left out until it is kept.
	for (UInt16 i = 0; !inDrag->fromPasteboard && i < inDrag->itemCount; i++)
	{
		struct DragItem* item = &inDrag->items[i];

		for (UInt16 j = 0; j < item->flavorCount; j++)
		{
			CFStringRef identifier = item->flavors[j].promised ? NULL : copyFlavorIdentifier(item->flavors[j].type);

			if (!identifier)
				continue;

			CFDataRef data = CFDataCreate(NULL, item->flavors[j].data, item->flavors[j].size);

			if (data)
			{
				PasteboardPutItemFlavor(inDrag->pasteboard, (PasteboardItemID) (uintptr_t) item->ref, identifier, data,
					kPasteboardFlavorNoFlags);
				CFRelease(data);
			}
			CFRelease(identifier);
		}
	}
	*outPasteboard = inDrag->pasteboard;
	return noErr;
}

OSErr DisposeDrag(DragRef theDrag)
{
	pthread_mutex_lock(&g_lock);
	if (!theDrag || !isDrag(theDrag))
	{
		pthread_mutex_unlock(&g_lock);
		return badDragRefErr;
	}
	if (theDrag->tracking)
	{
		// The drag is in use by TrackDrag, which goes on with it
		pthread_mutex_unlock(&g_lock);
		return paramErr;
	}
	for (struct OpaqueDragRef** p = &g_drags; *p; p = &(*p)->next)
		if (*p == theDrag)
		{
			*p = theDrag->next;
			break;
		}
	pthread_mutex_unlock(&g_lock);

	for (UInt16 i = 0; i < theDrag->itemCount; i++)
	{
		for (UInt16 j = 0; j < theDrag->items[i].flavorCount; j++)
			free(theDrag->items[i].flavors[j].data);
		free(theDrag->items[i].flavors);
	}
	free(theDrag->items);
	if (theDrag->pasteboard)
		CFRelease(theDrag->pasteboard);
	if (theDrag->dropLocation.dataHandle)
		AEDisposeDesc(&theDrag->dropLocation);
	if (theDrag->cgImage)
		CGImageRelease(theDrag->cgImage);
	if (theDrag->hiliteRgn)
		DisposeRgn(theDrag->hiliteRgn);
	_RecordDisposePtr(theDrag);
	return noErr;
}

#pragma mark Items and flavors

// A new, empty flavor of an item, which is made if it is not there
static OSErr addFlavor(DragRef drag, DragItemRef ref, FlavorType type, FlavorFlags flags, struct DragFlavor** outFlavor)
{
	struct DragItem* item = findItem(drag, ref);

	if (item && findFlavor(item, type))
		return duplicateFlavorErr;
	if (!item)
	{
		if (drag->itemCount == drag->itemCapacity)
		{
			UInt16 capacity = drag->itemCapacity ? 2 * drag->itemCapacity : 4;
			struct DragItem* items = realloc(drag->items, capacity * sizeof(*items));

			if (!items)
				return memFullErr;
			drag->items = items;
			drag->itemCapacity = capacity;
		}
		item = &drag->items[drag->itemCount++];
		memset(item, 0, sizeof(*item));
		item->ref = ref;
	}
	if (item->flavorCount == item->flavorCapacity)
	{
		UInt16 capacity = item->flavorCapacity ? 2 * item->flavorCapacity : 4;
		struct DragFlavor* flavors = realloc(item->flavors, capacity * sizeof(*flavors));

		if (!flavors)
			return memFullErr;
		item->flavors = flavors;
		item->flavorCapacity = capacity;
	}

	*outFlavor = &item->flavors[item->flavorCount++];
	**outFlavor = (struct DragFlavor) { .type = type, .flags = flags };
	return noErr;
}

// The pasteboard's items become the drag's: each flavor whose type identifier has an OSType, promised until asked for
static void syncFromPasteboard(DragRef drag)
{
	ItemCount count = 0;

	if (!drag->fromPasteboard || PasteboardGetItemCount(drag->pasteboard, &count) != noErr)
		return;
	for (CFIndex i = 1; i <= (CFIndex) count && i <= UINT16_MAX; i++)
	{
		PasteboardItemID item;
		CFArrayRef flavors = NULL;

		if (PasteboardGetItemIdentifier(drag->pasteboard, i, &item) != noErr ||
			PasteboardCopyItemFlavors(drag->pasteboard, item, &flavors) != noErr)
			continue;
		for (CFIndex j = 0; j < CFArrayGetCount(flavors); j++)
		{
			PasteboardFlavorFlags flavorFlags = 0;

			// the conversions the pasteboard offers on its own are not flavors of the drag (10.14)
			if (PasteboardGetItemFlavorFlags(drag->pasteboard, item, CFArrayGetValueAtIndex(flavors, j), &flavorFlags) == noErr &&
				(flavorFlags & kPasteboardFlavorSystemTranslated))
				continue;

			CFStringRef tag = UTTypeCopyPreferredTagWithClass(CFArrayGetValueAtIndex(flavors, j), kUTTagClassOSType);

			if (!tag)
				continue;
			FlavorType type = UTGetOSTypeFromString(tag);

			CFRelease(tag);

			DragItemRef ref = (DragItemRef) (uintptr_t) item;
			struct DragItem* existing = findItem(drag, ref);

			if (type && !(existing && findFlavor(existing, type)))
			{
				struct DragFlavor* added;

				if (addFlavor(drag, ref, type, 0, &added) != noErr)
					break;
				added->promised = added->onPasteboard = true;
			}
		}
		CFRelease(flavors);
	}
}

static CFStringRef copyFlavorIdentifier(FlavorType type)
{
	CFStringRef tag = UTCreateStringForOSType(type);
	CFStringRef identifier = tag ? UTTypeCreatePreferredIdentifierForTag(kUTTagClassOSType, tag, NULL) : NULL;

	if (tag)
		CFRelease(tag);
	return identifier;
}

OSErr AddDragItemFlavor(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, const void* dataPtr, Size dataSize,
	FlavorFlags theFlags)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (dataPtr && dataSize < 0)
		return paramErr;
	syncFromPasteboard(theDrag);

	UInt8* data = NULL;

	if (dataPtr && dataSize > 0)
	{
		data = malloc((size_t) dataSize);
		if (!data)
			return memFullErr;
		memcpy(data, dataPtr, (size_t) dataSize);
	}

	struct DragFlavor* flavor;
	OSErr err = addFlavor(theDrag, theItemRef, theType, theFlags, &flavor);

	if (err != noErr)
	{
		free(data);
		return err;
	}
	flavor->data = data;
	flavor->size = data ? dataSize : 0;
	flavor->promised = dataPtr == NULL;
	return noErr;
}

OSErr SetDragItemFlavorData(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, const void* dataPtr, Size dataSize,
	UInt32 dataOffset)
{
	struct DragFlavor* flavor;
	OSErr err = lookUp(theDrag, theItemRef, theType, NULL, &flavor);

	if (err != noErr)
		return err;
	if (dataSize < 0 || (dataSize > 0 && !dataPtr))
		return paramErr;

	Size end = (Size) dataOffset + dataSize;

	if (end > flavor->size)
	{
		UInt8* data = realloc(flavor->data, (size_t) end);

		if (!data)
			return memFullErr;
		memset(data + flavor->size, 0, (size_t) (end - flavor->size));
		flavor->data = data;
		flavor->size = end;
	}
	if (dataSize > 0)
		memcpy(flavor->data + dataOffset, dataPtr, (size_t) dataSize);
	flavor->promised = flavor->onPasteboard = false;
	return noErr;
}

OSErr CountDragItems(DragRef theDrag, UInt16* numItems)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	syncFromPasteboard(theDrag);
	if (!numItems)
		return paramErr;
	*numItems = theDrag->itemCount;
	return noErr;
}

OSErr GetDragItemReferenceNumber(DragRef theDrag, UInt16 index, DragItemRef* theItemRef)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	syncFromPasteboard(theDrag);
	if (!theItemRef)
		return paramErr;
	if (index == 0 || index > theDrag->itemCount)
		return badDragItemErr;
	*theItemRef = theDrag->items[index - 1].ref;
	return noErr;
}

OSErr CountDragItemFlavors(DragRef theDrag, DragItemRef theItemRef, UInt16* numFlavors)
{
	struct DragItem* item;
	OSErr err = lookUp(theDrag, theItemRef, 0, &item, NULL);

	if (err != noErr)
		return err;
	if (!numFlavors)
		return paramErr;
	*numFlavors = item->flavorCount;
	return noErr;
}

OSErr GetFlavorType(DragRef theDrag, DragItemRef theItemRef, UInt16 index, FlavorType* theType)
{
	struct DragItem* item;
	OSErr err = lookUp(theDrag, theItemRef, 0, &item, NULL);

	if (err != noErr)
		return err;
	if (!theType)
		return paramErr;
	if (index == 0 || index > item->flavorCount)
		return badDragFlavorErr;
	*theType = item->flavors[index - 1].type;
	return noErr;
}

OSErr GetFlavorFlags(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, FlavorFlags* theFlags)
{
	struct DragFlavor* flavor;
	OSErr err = lookUp(theDrag, theItemRef, theType, NULL, &flavor);

	if (err != noErr)
		return err;
	if (!theFlags)
		return paramErr;
	*theFlags = flavor->flags;
	return noErr;
}

// The data of a promised flavor, from the sender's send data procedure, which gives it with SetDragItemFlavorData. The flavor
// is looked up again afterwards: the procedure may have added flavors, which moves them.
static OSErr keepPromise(DragRef drag, DragItemRef ref, FlavorType type, struct DragFlavor** flavor)
{
	if (!(*flavor)->promised)
		return noErr;
	if ((*flavor)->onPasteboard)
	{
		CFStringRef identifier = copyFlavorIdentifier(type);
		CFDataRef data = NULL;

		if (!identifier)
			return cantGetFlavorErr;

		OSStatus status = PasteboardCopyItemFlavorData(drag->pasteboard, (PasteboardItemID) (uintptr_t) ref, identifier, &data);

		CFRelease(identifier);
		if (status != noErr || !data)
			return cantGetFlavorErr;

		// the pasteboard can call the program, which can have added flavors
		OSErr err = lookUp(drag, ref, type, NULL, flavor);
		CFIndex size = CFDataGetLength(data);
		UInt8* copy = err == noErr && size ? malloc((size_t) size) : NULL;

		if (err == noErr && size && !copy)
			err = memFullErr;
		if (copy)
			CFDataGetBytes(data, CFRangeMake(0, size), copy);
		CFRelease(data);
		if (err != noErr)
			return err;
		free((*flavor)->data);
		(*flavor)->data = copy;
		(*flavor)->size = size;
		(*flavor)->promised = (*flavor)->onPasteboard = false;
		return noErr;
	}
	if (!drag->sendProc)
		return cantGetFlavorErr;

	OSErr err = (*_MixedModeCallableProc(drag->sendProc))(type, drag->sendRefCon, ref, drag);

	if (err != noErr)
		return err;
	err = lookUp(drag, ref, type, NULL, flavor);
	if (err != noErr)
		return err;
	return (*flavor)->promised ? cantGetFlavorErr : noErr;
}

OSErr GetFlavorDataSize(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, Size* dataSize)
{
	struct DragFlavor* flavor;
	OSErr err = lookUp(theDrag, theItemRef, theType, NULL, &flavor);

	if (err != noErr)
		return err;
	if (!dataSize)
		return paramErr;
	err = keepPromise(theDrag, theItemRef, theType, &flavor);
	if (err != noErr)
		return err;
	*dataSize = flavor->size;
	return noErr;
}

OSErr GetFlavorData(DragRef theDrag, DragItemRef theItemRef, FlavorType theType, void* dataPtr, Size* dataSize, UInt32 dataOffset)
{
	struct DragFlavor* flavor;
	OSErr err = lookUp(theDrag, theItemRef, theType, NULL, &flavor);

	if (err != noErr)
		return err;
	if (!dataSize || *dataSize < 0 || (*dataSize > 0 && !dataPtr))
		return paramErr;
	err = keepPromise(theDrag, theItemRef, theType, &flavor);
	if (err != noErr)
		return err;

	// As much as the buffer holds from dataOffset on; past the end, nothing
	Size available = (Size) dataOffset < flavor->size ? flavor->size - (Size) dataOffset : 0;

	if (*dataSize > available)
		*dataSize = available;
	if (*dataSize > 0)
		memcpy(dataPtr, flavor->data + dataOffset, (size_t) *dataSize);
	return noErr;
}

// The distance the drag has moved: the pinned mouse from the mouse-down point
static Point dragOffset(DragRef drag)
{
	if (!drag->started)
		return (Point) { 0, 0 };
	return (Point) { (short) (drag->pinned.v - drag->origin.v), (short) (drag->pinned.h - drag->origin.h) };
}

OSErr GetDragItemBounds(DragRef theDrag, DragItemRef theItemRef, Rect* itemBounds)
{
	struct DragItem* item;
	OSErr err = lookUp(theDrag, theItemRef, 0, &item, NULL);

	if (err != noErr)
		return err;
	if (!itemBounds)
		return paramErr;
	if (!item->hasBounds)
	{
		// An empty rectangle under the pinned mouse
		*itemBounds = (Rect) { theDrag->pinned.v, theDrag->pinned.h, theDrag->pinned.v, theDrag->pinned.h };
		return noErr;
	}

	Point offset = dragOffset(theDrag);

	*itemBounds = item->bounds;
	OffsetRect(itemBounds, offset.h, offset.v);
	return noErr;
}

OSErr SetDragItemBounds(DragRef theDrag, DragItemRef theItemRef, const Rect* itemBounds)
{
	struct DragItem* item;
	OSErr err = lookUp(theDrag, theItemRef, 0, &item, NULL);

	if (err != noErr)
		return err;
	if (!itemBounds)
		return paramErr;

	// Kept relative to the mouse-down point, so that they move with the drag
	Point offset = dragOffset(theDrag);

	item->bounds = *itemBounds;
	OffsetRect(&item->bounds, (short) -offset.h, (short) -offset.v);
	item->hasBounds = true;
	return noErr;
}

#pragma mark Procedures, image and behavior

OSErr SetDragSendProc(DragRef theDrag, DragSendDataUPP sendProc, void* dragSendRefCon)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->sendProc = sendProc;
	theDrag->sendRefCon = dragSendRefCon;
	return noErr;
}

OSErr SetDragInputProc(DragRef theDrag, DragInputUPP inputProc, void* dragInputRefCon)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->inputProc = inputProc;
	theDrag->inputRefCon = dragInputRefCon;
	return noErr;
}

// Drag drawing procedures are not used on Mac OS X (the Carbon porting note of DragDrawingProcPtr): the procedure is kept and
// never called
OSErr SetDragDrawingProc(DragRef theDrag, DragDrawingUPP drawingProc, void* dragDrawingRefCon)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->drawingProc = drawingProc;
	theDrag->drawingRefCon = dragDrawingRefCon;
	return noErr;
}

// The image is not drawn translucently: while the drag goes on, the outline of the image (its mask region, else the bounds of
// the pixel map) is drawn in place of the drag region, or with it for kDragRegionAndImage
OSErr SetDragImage(DragRef theDrag, PixMapHandle imagePixMap, RgnHandle imageRgn, Point imageOffsetPt, DragImageFlags theImageFlags)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!imagePixMap || !*imagePixMap)
		return badImageErr;
	theDrag->imagePixMap = imagePixMap;
	theDrag->imageRgn = imageRgn;
	theDrag->imageOffset = imageOffsetPt;
	theDrag->imageFlags = theImageFlags;
	theDrag->hasImage = true;
	return noErr;
}

OSStatus SetDragImageWithCGImage(DragRef inDrag, CGImageRef inCGImage, const HIPoint* inImageOffsetPt, DragImageFlags inImageFlags)
{
	if (!validDrag(inDrag))
		return badDragRefErr;
	if (!inCGImage || !inImageOffsetPt)
		return paramErr;
	CGImageRetain(inCGImage);
	if (inDrag->cgImage)
		CGImageRelease(inDrag->cgImage);
	inDrag->cgImage = inCGImage;
	inDrag->cgImageOffset = *inImageOffsetPt;
	inDrag->imageFlags = inImageFlags;
	inDrag->hasImage = false;
	return noErr;
}

OSErr ChangeDragBehaviors(DragRef theDrag, DragBehaviors inBehaviorsToSet, DragBehaviors inBehaviorsToClear)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->behaviors = (theDrag->behaviors | inBehaviorsToSet) & ~inBehaviorsToClear;
	return noErr;
}

#pragma mark Drop location, state and actions

OSErr GetDropLocation(DragRef theDrag, AEDesc* dropLocation)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!dropLocation)
		return paramErr;
	if (theDrag->dropLocation.descriptorType == typeNull)
	{
		dropLocation->descriptorType = typeNull;
		dropLocation->dataHandle = NULL;
		return noErr;
	}
	// A copy, which the caller disposes of
	return AEDuplicateDesc(&theDrag->dropLocation, dropLocation);
}

OSErr SetDropLocation(DragRef theDrag, const AEDesc* dropLocation)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!dropLocation)
		return paramErr;

	AEDesc copy = { typeNull, NULL };

	if (dropLocation->descriptorType != typeNull)
	{
		OSErr err = AEDuplicateDesc(dropLocation, &copy);

		if (err != noErr)
			return err;
	}
	if (theDrag->dropLocation.dataHandle)
		AEDisposeDesc(&theDrag->dropLocation);
	theDrag->dropLocation = copy;
	return noErr;
}

OSStatus GetStandardDropLocation(DragRef theDrag, StandardDropLocation* outDropLocation)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!outDropLocation)
		return paramErr;
	*outDropLocation = theDrag->standardDropLocation;
	return noErr;
}

OSStatus SetStandardDropLocation(DragRef theDrag, StandardDropLocation dropLocation)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->standardDropLocation = dropLocation;
	return noErr;
}

OSErr GetDragAttributes(DragRef theDrag, DragAttributes* flags)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!flags)
		return paramErr;
	*flags = theDrag->attributes;
	return noErr;
}

OSErr GetDragMouse(DragRef theDrag, Point* mouse, Point* globalPinnedMouse)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (mouse)
		*mouse = theDrag->mouse;
	if (globalPinnedMouse)
		*globalPinnedMouse = theDrag->pinned;
	return noErr;
}

OSErr SetDragMouse(DragRef theDrag, Point globalPinnedMouse)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->pinned = globalPinnedMouse;
	return noErr;
}

OSErr GetDragOrigin(DragRef theDrag, Point* globalInitialMouse)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!globalInitialMouse)
		return paramErr;
	*globalInitialMouse = theDrag->origin;
	return noErr;
}

OSErr GetDragModifiers(DragRef theDrag, SInt16* modifiers, SInt16* mouseDownModifiers, SInt16* mouseUpModifiers)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (modifiers)
		*modifiers = theDrag->modifiers;
	if (mouseDownModifiers)
		*mouseDownModifiers = theDrag->downModifiers;
	if (mouseUpModifiers)
		*mouseUpModifiers = theDrag->upModifiers;
	return noErr;
}

// Every receiver is in the sender's process, so the actions it sees are the local ones
OSStatus GetDragAllowableActions(DragRef theDrag, DragActions* outActions)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!outActions)
		return paramErr;
	*outActions = theDrag->localActions;
	return noErr;
}

OSStatus SetDragAllowableActions(DragRef theDrag, DragActions inActions, Boolean isLocal)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (isLocal)
		theDrag->localActions = inActions;
	else
		theDrag->remoteActions = inActions;
	return noErr;
}

OSStatus GetDragDropAction(DragRef theDrag, DragActions* outAction)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!outAction)
		return paramErr;
	*outAction = theDrag->dropAction;
	return noErr;
}

OSStatus SetDragDropAction(DragRef theDrag, DragActions inAction)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	theDrag->dropAction = inAction;
	return noErr;
}

#pragma mark Highlighting

// Inverting is its own undoing, so the highlight is drawn and taken away the same way, in the port it was drawn in
static void invertInPort(CGrafPtr port, RgnHandle rgn)
{
	GrafPtr saved;

	GetPort(&saved);
	SetPort((GrafPtr) port);
	InvertRgn(rgn);
	QDFlushPortBuffer(port, NULL);
	SetPort(saved);
}

OSErr ShowDragHilite(DragRef theDrag, RgnHandle hiliteFrame, Boolean inside)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!hiliteFrame)
		return paramErr;
	if (theDrag->hiliteShown)
		HideDragHilite(theDrag);

	GrafPtr port;
	RgnHandle outer = NewRgn(), inner = NewRgn();

	GetPort(&port);
	if (!theDrag->hiliteRgn)
		theDrag->hiliteRgn = NewRgn();
	if (!outer || !inner || !theDrag->hiliteRgn || !port)
	{
		if (outer)
			DisposeRgn(outer);
		if (inner)
			DisposeRgn(inner);
		return port ? memFullErr : paramErr;
	}
	// Two pixels wide, inside or outside the frame, leaving out the frame's own boundary pixel
	CopyRgn(hiliteFrame, outer);
	CopyRgn(hiliteFrame, inner);
	if (inside)
	{
		InsetRgn(outer, 1, 1);
		InsetRgn(inner, 3, 3);
	}
	else
	{
		InsetRgn(outer, -3, -3);
		InsetRgn(inner, -1, -1);
	}
	DiffRgn(outer, inner, theDrag->hiliteRgn);
	DisposeRgn(outer);
	DisposeRgn(inner);
	theDrag->hilitePort = (CGrafPtr) port;
	invertInPort(theDrag->hilitePort, theDrag->hiliteRgn);
	theDrag->hiliteShown = true;
	return noErr;
}

OSErr HideDragHilite(DragRef theDrag)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (theDrag->hiliteShown)
	{
		invertInPort(theDrag->hilitePort, theDrag->hiliteRgn);
		theDrag->hiliteShown = false;
	}
	return noErr;
}

// Before scrolling, the highlight comes off; DragPostScroll puts it back
OSErr DragPreScroll(DragRef theDrag, SInt16 dH, SInt16 dV)
{
	(void) dH;
	(void) dV;
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (theDrag->hiliteShown)
	{
		invertInPort(theDrag->hilitePort, theDrag->hiliteRgn);
		theDrag->hiliteShown = false;
	}
	return noErr;
}

OSErr DragPostScroll(DragRef theDrag)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!theDrag->hiliteShown && theDrag->hilitePort && theDrag->hiliteRgn && !EmptyRgn(theDrag->hiliteRgn))
	{
		invertInPort(theDrag->hilitePort, theDrag->hiliteRgn);
		theDrag->hiliteShown = true;
	}
	return noErr;
}

// The application drew over part of the highlight (and erased the highlight there): that part is drawn again
OSErr UpdateDragHilite(DragRef theDrag, RgnHandle updateRgn)
{
	if (!validDrag(theDrag))
		return badDragRefErr;
	if (!updateRgn)
		return paramErr;
	if (theDrag->hiliteShown)
	{
		RgnHandle part = NewRgn();

		if (!part)
			return memFullErr;
		SectRgn(theDrag->hiliteRgn, updateRgn, part);
		invertInPort(theDrag->hilitePort, part);
		DisposeRgn(part);
	}
	return noErr;
}

OSErr GetDragHiliteColor(WindowRef window, RGBColor* color)
{
	if (!color)
		return paramErr;
	(void) window;
	LMGetHiliteRGB(color);
	return noErr;
}

#pragma mark Tracking

// The drag outline in the window under the mouse: the drag region (and the outline of the image), moved by the distance the
// mouse went from the mouse-down point, inverted with the gray pattern so that drawing it again takes it away (the Drag
// Manager draws the region with PaintRgn, Drag Manager Reference, TrackDrag)
static void outlineHide(struct DragOutline* outline)
{
	if (!outline->port || !outline->shown)
		return;

	GrafPtr saved;
	PenState pen;
	Pattern gray;

	GetPort(&saved);
	SetPort((GrafPtr) outline->port);
	GetPenState(&pen);
	PenPat(GetQDGlobalsGray(&gray));
	PenMode(patXor);
	PaintRgn(outline->shown);
	SetPenState(&pen);
	QDFlushPortBuffer(outline->port, NULL);
	SetPort(saved);
	DisposeRgn(outline->shown);
	outline->shown = NULL;
	outline->port = NULL;
}

// The outline of the image, in global coordinates at the mouse-down point
static void addImageOutline(DragRef drag, RgnHandle into)
{
	RgnHandle image = NewRgn();

	if (!image)
		return;
	if (drag->hasImage)
	{
		if (drag->imageRgn)
			CopyRgn(drag->imageRgn, image);
		else
		{
			Rect bounds = (**drag->imagePixMap).bounds;

			RectRgn(image, &bounds);
		}
		OffsetRgn(image, drag->imageOffset.h, drag->imageOffset.v);
	}
	else if (drag->cgImage)
	{
		Rect r;

		r.left = (short) (drag->origin.h + drag->cgImageOffset.x);
		r.top = (short) (drag->origin.v + drag->cgImageOffset.y);
		r.right = (short) (r.left + CGImageGetWidth(drag->cgImage));
		r.bottom = (short) (r.top + CGImageGetHeight(drag->cgImage));
		RectRgn(image, &r);
	}
	UnionRgn(into, image, into);
	DisposeRgn(image);
}

static void outlineShow(DragRef drag, RgnHandle dragRgn, WindowRef window)
{
	outlineHide(&drag->outline);
	if (!window)
		return;

	RgnHandle shown = NewRgn();
	CGrafPtr port = GetWindowPort(window);

	if (!shown || !port)
	{
		if (shown)
			DisposeRgn(shown);
		return;
	}
	bool image = drag->hasImage || drag->cgImage;

	if (!image || (drag->imageFlags & kDragRegionAndImage))
		CopyRgn(dragRgn, shown);
	if (image)
		addImageOutline(drag, shown);

	// From global coordinates at the mouse-down point to the port's local coordinates at the pinned mouse
	Point local = { 0, 0 };

	QDGlobalToLocalPoint(port, &local);
	OffsetRgn(shown, (short) (drag->pinned.h - drag->origin.h + local.h), (short) (drag->pinned.v - drag->origin.v + local.v));
	if (EmptyRgn(shown))
	{
		DisposeRgn(shown);
		return;
	}

	GrafPtr saved;
	PenState pen;
	Pattern gray;

	GetPort(&saved);
	SetPort((GrafPtr) port);
	GetPenState(&pen);
	PenPat(GetQDGlobalsGray(&gray));
	PenMode(patXor);
	PaintRgn(shown);
	SetPenState(&pen);
	QDFlushPortBuffer(port, NULL);
	SetPort(saved);
	drag->outline.port = port;
	drag->outline.shown = shown;
}

// The window of this process under a global point, NULL over the desktop or the menu bar
static WindowRef windowAt(Point where)
{
	WindowRef window = NULL;
	WindowPartCode part = FindWindow(where, &window);

	if (part == inDesk || part == inMenuBar || part == inNoWindow)
		return NULL;
	return window;
}

// Calls the tracking handlers of set with message; the port is the window's
static void sendTracking(DragRef drag, const struct DragHandler* set, size_t count, DragTrackingMessage message, WindowRef window,
	const struct DragHandler* other, size_t otherCount, bool onlyIfNotInOther)
{
	GrafPtr saved;

	GetPort(&saved);
	for (size_t i = 0; i < count; i++)
	{
		if (onlyIfNotInOther && hasProc(other, otherCount, set[i].proc))
			continue;
		if ((message == kDragTrackingEnterHandler || message == kDragTrackingLeaveHandler) && seenBefore(set, i))
			continue;
		SetPortWindowPort(window);
		(*_MixedModeCallableProc((DragTrackingHandlerUPP) set[i].proc))(message, window, set[i].refCon, drag);
	}
	SetPort(saved);
}

// From the window the drag was over (with its handlers) to another one: the leave messages of the old window, then the enter
// messages of the new one. A handler that serves both windows is not told that the drag left or entered its domain.
static void changeWindow(DragRef drag, WindowRef from, struct DragHandler* fromSet, size_t fromCount, WindowRef to,
	struct DragHandler* toSet, size_t toCount)
{
	if (from)
	{
		sendTracking(drag, fromSet, fromCount, kDragTrackingLeaveWindow, from, NULL, 0, false);
		sendTracking(drag, fromSet, fromCount, kDragTrackingLeaveHandler, from, toSet, toCount, true);
	}
	if (to)
	{
		sendTracking(drag, toSet, toCount, kDragTrackingEnterHandler, to, fromSet, fromCount, true);
		sendTracking(drag, toSet, toCount, kDragTrackingEnterWindow, to, NULL, 0, false);
	}
}

// The state of the mouse and the keys, as an EventRecord's modifiers (btnState set while the button is up), taken by the input
// procedure if the drag has one. Returns false if the user cancelled (Escape or Command-period).
static bool sampleInput(DragRef drag, Point* mouse, SInt16* modifiers)
{
	MouseTrackingResult result = 0;
	UInt32 keys = 0;
	Point where = *mouse;
	bool cancelled = false;

	if (TrackMouseLocationWithOptions((GrafPtr) -1, 0, 0.05, &where, &keys, &result) == noErr)
	{
		if (result == kMouseTrackingUserCancelled)
			cancelled = true;
		*mouse = where;
	}
	*modifiers = (SInt16) (keys & ~btnState);
	if (result == kMouseTrackingMouseUp || (result != kMouseTrackingMouseDown && result != kMouseTrackingMouseDragged
		&& !(GetCurrentEventButtonState() & 1)))
		*modifiers |= btnState;
	if (drag->inputProc)
		(*_MixedModeCallableProc(drag->inputProc))(mouse, modifiers, drag->inputRefCon, drag);
	return !cancelled;
}

OSErr TrackDrag(DragRef theDrag, const EventRecord* theEvent, RgnHandle theRegion)
{
	if (!theEvent)
		return paramErr;
	pthread_mutex_lock(&g_lock);
	if (!theDrag || !isDrag(theDrag) || theDrag->tracking)
	{
		bool tracking = theDrag && isDrag(theDrag);

		pthread_mutex_unlock(&g_lock);
		return tracking ? paramErr : badDragRefErr;
	}
	theDrag->tracking = true;
	pthread_mutex_unlock(&g_lock);

	RgnHandle dragRgn = NewRgn();

	if (!dragRgn)
	{
		theDrag->tracking = false;
		return memFullErr;
	}
	if (theRegion)
		CopyRgn(theRegion, dragRgn);

	theDrag->started = true;
	theDrag->origin = theDrag->mouse = theDrag->pinned = theEvent->where;
	theDrag->downModifiers = theDrag->modifiers = (SInt16) theEvent->modifiers;
	theDrag->upModifiers = 0;
	theDrag->attributes = 0;
	theDrag->dropAction = kDragActionNothing;

	WindowRef sender = windowAt(theDrag->origin), current = NULL;
	struct DragHandler* currentSet = NULL;
	size_t currentCount = 0;
	bool cancelled = false, released = false;

	while (!released)
	{
		WindowRef under = windowAt(theDrag->mouse);

		// The attributes describe where the drag is now
		theDrag->attributes &= kDragHasLeftSenderWindow;
		if (under)
			theDrag->attributes |= kDragInsideSenderApplication;
		if (under && under == sender)
			theDrag->attributes |= kDragInsideSenderWindow;
		else
			theDrag->attributes |= kDragHasLeftSenderWindow;

		theDrag->pinned = theDrag->mouse;
		outlineHide(&theDrag->outline);
		if (under != current)
		{
			size_t underCount;
			struct DragHandler* underSet = handlersFor(&g_tracking, under, &underCount);

			changeWindow(theDrag, current, currentSet, currentCount, under, underSet, underCount);
			free(currentSet);
			current = under;
			currentSet = underSet;
			currentCount = underCount;
		}
		if (current)
			sendTracking(theDrag, currentSet, currentCount, kDragTrackingInWindow, current, NULL, 0, false);
		outlineShow(theDrag, dragRgn, current);

		Point mouse = theDrag->mouse;
		SInt16 modifiers = 0;

		if (!sampleInput(theDrag, &mouse, &modifiers))
		{
			cancelled = true;
			break;
		}
		theDrag->mouse = mouse;
		theDrag->modifiers = modifiers;
		released = (modifiers & btnState) != 0;
	}

	outlineHide(&theDrag->outline);
	theDrag->pinned = theDrag->mouse;
	if (released)
		theDrag->upModifiers = theDrag->modifiers;

	// The drop: the window under it may have moved under the mouse since the last look
	WindowRef target = cancelled ? NULL : windowAt(theDrag->mouse);

	if (target != current && !cancelled)
	{
		size_t targetCount;
		struct DragHandler* targetSet = handlersFor(&g_tracking, target, &targetCount);

		changeWindow(theDrag, current, currentSet, currentCount, target, targetSet, targetCount);
		free(currentSet);
		current = target;
		currentSet = targetSet;
		currentCount = targetCount;
	}
	// The tracking handlers are done before the receive handlers run
	changeWindow(theDrag, current, currentSet, currentCount, NULL, NULL, 0);
	free(currentSet);
	DisposeRgn(dragRgn);

	OSErr result = userCanceledErr;

	if (target)
	{
		size_t count;
		struct DragHandler* receivers = handlersFor(&g_receive, target, &count);
		GrafPtr saved;

		// The receive handlers are called in turn until one accepts the drop (GUESS: the reference says all of the window's
		// handlers are called, and that any result other than noErr refuses the drag; the first that accepts ends it)
		GetPort(&saved);
		for (size_t i = 0; i < count && result != noErr; i++)
		{
			SetPortWindowPort(target);
			if ((*_MixedModeCallableProc((DragReceiveHandlerUPP) receivers[i].proc))(target, receivers[i].refCon, theDrag) == noErr)
				result = noErr;
		}
		SetPort(saved);
		free(receivers);
	}

	pthread_mutex_lock(&g_lock);
	theDrag->tracking = false;
	pthread_mutex_unlock(&g_lock);
	return result;
}

#pragma mark Utilities

Boolean WaitMouseMoved(Point initialGlobalMouse)
{
	for (;;)
	{
		MouseTrackingResult result = 0;
		Point where = initialGlobalMouse;

		if (TrackMouseLocationWithOptions((GrafPtr) -1, 0, 0.05, &where, NULL, &result) != noErr)
			return false;
		if (result == kMouseTrackingMouseUp || result == kMouseTrackingUserCancelled)
			return false;
		if (result == kMouseTrackingTimedOut && !(GetCurrentEventButtonState() & 1))
			return false;
		if (where.h != initialGlobalMouse.h || where.v != initialGlobalMouse.v)
			return true;
	}
}

// The zoom animations draw nothing here; the step count is kept in the range the reference gives
static OSErr checkZoom(SInt16 zoomSteps, ZoomAcceleration acceleration)
{
	(void) zoomSteps;
	if (acceleration != kZoomNoAcceleration && acceleration != kZoomAccelerate && acceleration != kZoomDecelerate)
		return paramErr;
	return noErr;
}

OSErr ZoomRects(const Rect* fromRect, const Rect* toRect, SInt16 zoomSteps, ZoomAcceleration acceleration)
{
	if (!fromRect || !toRect)
		return paramErr;
	return checkZoom(zoomSteps, acceleration);
}

OSErr ZoomRegion(RgnHandle region, Point zoomDistance, SInt16 zoomSteps, ZoomAcceleration acceleration)
{
	(void) zoomDistance;
	if (!region)
		return paramErr;
	return checkZoom(zoomSteps, acceleration);
}

#endif // __LP64__
