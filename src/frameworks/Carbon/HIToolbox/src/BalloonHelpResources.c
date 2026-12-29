// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Dialogs.h>
#include <HIToolbox/MacHelp.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <stdlib.h>
#include <string.h>
#include "MenusInternal.h"

#if !__LP64__

typedef struct {
	const UInt8* next;
	size_t left;
} ResourceReader;

typedef struct {
	HMHelpContentRec content;
	HMHelpContent states[4];
	Boolean present;
} BalloonHelpItem;

enum {
	kBalloonResourceVersion = 2,
	kBalloonSkipItem = 256,
	kBalloonTrackControl = 512
};

static const UInt8* takeBytes(ResourceReader* reader, size_t count)
{
	if (count > reader->left)
		return NULL;
	const UInt8* bytes = reader->next;
	reader->next += count;
	reader->left -= count;
	return bytes;
}

static Boolean readWord(ResourceReader* reader, UInt16* value)
{
	const UInt8* bytes = takeBytes(reader, 2);
	if (!bytes)
		return false;
	*value = ((UInt16) bytes[0] << 8) | bytes[1];
	return true;
}

static Boolean readRect(ResourceReader* reader, Rect* rect)
{
	UInt16 top, left, bottom, right;
	if (!readWord(reader, &top) || !readWord(reader, &left) ||
	    !readWord(reader, &bottom) || !readWord(reader, &right))
		return false;
	SetRect(rect, left, top, right, bottom);
	return true;
}

static OSStatus readMessage(ResourceReader* reader, UInt16 type, HMHelpContent* content)
{
	UInt16 resource, index;
	switch (type)
	{
		case khmmString:
		{
			const UInt8* size = takeBytes(reader, 1);
			if (!size)
				return paramErr;
			const UInt8* text = takeBytes(reader, *size);
			if (!text)
				return paramErr;
			if (*size)
			{
				content->contentType = kHMPascalStrContent;
				content->u.tagString[0] = *size;
				memcpy(content->u.tagString + 1, text, *size);
			}
			return noErr;
		}
		case khmmStringRes:
			if (!readWord(reader, &resource) || !readWord(reader, &index))
				return paramErr;
			if (resource && index)
			{
				content->contentType = kHMStringResContent;
				content->u.tagStringRes = (HMStringResType) { resource, index };
			}
			return noErr;
		case khmmSTRRes:
		case khmmTERes:
			if (!readWord(reader, &resource))
				return paramErr;
			if (resource)
			{
				content->contentType = type == khmmSTRRes ? kHMStrResContent : kHMTextResContent;
				content->u.tagStrRes = resource;
			}
			return noErr;
		case khmmPict:
			return hmOperationUnsupported;
	}
	return hmUnknownHelpType;
}

static OSStatus readItem(ResourceReader* reader, Boolean dialog, unsigned messages, BalloonHelpItem* result)
{
	UInt16 size, type;
	// GUESS: the byte count includes the length word and bounds each item independently.
	if (!readWord(reader, &size) || size < 4)
		return paramErr;
	const UInt8* bytes = takeBytes(reader, size - 2);
	if (!bytes)
		return paramErr;
	ResourceReader item = { bytes, size - 2 };
	if (!readWord(&item, &type))
		return paramErr;

	result->content.version = kMacHelpVersion;
	result->content.content[0].contentType = kHMNoContent;
	result->content.content[1].contentType = kHMNoContent;
	if (type == kBalloonSkipItem)
		return noErr;
	if (dialog && !(type & kBalloonTrackControl))
	{
		UInt16 y, x;
		if (!readWord(&item, &y) || !readWord(&item, &x) || !readRect(&item, &result->content.absHotRect))
			return paramErr;
	}
	type &= ~kBalloonTrackControl;
	for (unsigned i = 0; i < sizeof(result->states) / sizeof(result->states[0]); i++)
		result->states[i].contentType = kHMNoContent;
	for (unsigned i = 0; i < messages; i++)
	{
		HMHelpContent message = { .contentType = kHMNoContent };
		OSStatus status = readMessage(&item, type, &message);
		if (status != noErr)
			return status;
		result->states[i] = message;
		if (i == 0)
			result->content.content[kHMMinimumContentIndex] = message;
	}
	result->present = true;
	return noErr;
}

static OSStatus loadBalloonHelp(ResType resourceType, SInt16 resourceID, unsigned limit, BalloonHelpItem** records, unsigned* count)
{
	Handle resource = GetResource(resourceType, resourceID);
	if (!resource)
		return ResError() ? ResError() : resNotFound;

	SignedByte state = HGetState(resource);
	HLock(resource);
	ResourceReader reader = { (const UInt8*) *resource, GetHandleSize(resource) };
	UInt16 version, entries;
	OSStatus status = paramErr;
	Boolean dialog = resourceType == 'hdlg';
	BalloonHelpItem* items = NULL;

	if (readWord(&reader, &version))
	{
		if (version != kBalloonResourceVersion)
			status = hmWrongVersion;
		// GUESS: the options, definition ID and variant precede the item count.
		else if (takeBytes(&reader, 8) && readWord(&reader, &entries))
		{
			unsigned length = MIN((unsigned) entries + 1, limit + 1);
			items = calloc(length, sizeof(*items));
			status = items ? noErr : memFullErr;
			for (unsigned i = 0; i < length && status == noErr; i++)
				status = readItem(&reader, dialog, i == 0 ? 1 : (dialog ? 1 : 4), &items[i]);
			if (status == noErr)
				*count = length;
		}
	}
	HSetState(resource, state);
	ReleaseResource(resource);
	if (status == noErr)
		*records = items;
	else
		free(items);
	return status;
}

OSStatus HMSetMenuHelpFromBalloonRsrc(MenuRef inMenu, SInt16 inHmnuRsrcID)
{
	if (!IsValidMenu(inMenu))
		return paramErr;
	BalloonHelpItem* items;
	unsigned count;
	OSStatus status = loadBalloonHelp('hmnu', inHmnuRsrcID, CountMenuItems(inMenu), &items, &count);
	if (status != noErr)
		return status;
	for (unsigned i = 0; i < count && status == noErr; i++)
	{
		if (!items[i].present)
			continue;
		if (i == 0)
			status = HMSetMenuItemHelpContent(inMenu, i, &items[i].content);
		else
			status = SetMenuItemProperty(inMenu, i, kHIMenuBalloonCreator, kHIMenuBalloonStatesTag,
				sizeof(items[i].states), items[i].states);
	}
	free(items);
	return status;
}

OSStatus HMSetDialogHelpFromBalloonRsrc(DialogRef inDialog, SInt16 inHdlgRsrcID, SInt16 inItemStart)
{
	if (!inDialog || inItemStart < 1)
		return paramErr;
	WindowRef window = GetDialogWindow(inDialog);
	if (!window)
		return paramErr;
	SInt16 limit = CountDITL(inDialog);
	if (inItemStart > limit + 1)
		return paramErr;

	BalloonHelpItem* items;
	unsigned count;
	OSStatus status = loadBalloonHelp('hdlg', inHdlgRsrcID, limit + 1 - inItemStart, &items, &count);
	if (status != noErr)
		return status;
	if (items[0].present)
		status = HMSetWindowHelpContent(window, &items[0].content);
	for (unsigned i = 1; i < count && status == noErr; i++)
	{
		ControlRef control;
		if (items[i].present && GetDialogItemAsControl(inDialog, inItemStart + i - 1, &control) == noErr)
			status = HMSetControlHelpContent(control, &items[i].content);
	}
	free(items);
	return status;
}
#endif
