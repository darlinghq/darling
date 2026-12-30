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

// The layouts are those of the compiled 'hmnu' and 'hdlg' resources (Inside Macintosh: More Macintosh Toolbox, Help Manager,
// "The Menu Help Resource" and "The Dialog-Item Help Resource"): a header, a missing-items component and then one component
// for the menu title and each item ('hmnu'), or for each dialog item ('hdlg'). A component begins with its size and the type of
// its four messages, one for each state.
// Mac OS X 10.14.4 returns noErr from HMSetMenuHelpFromBalloonRsrc for any menu and resource and stores nothing (measured);
// the conversion here is the documented one.
typedef struct {
	Boolean skip;
	HMHelpContent states[4];
} BalloonHelpItem;

enum {
	kBalloonResourceVersion = 2,
	kBalloonSkipItem = 256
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
			// A help tag shows no picture
			return takeBytes(reader, 2) ? noErr : paramErr;
	}
	return hmUnknownHelpType;
}

static OSStatus readItem(ResourceReader* reader, Boolean dialog, BalloonHelpItem* result)
{
	UInt16 size, type;
	// The size counts its own two bytes
	if (!readWord(reader, &size) || size < 4)
		return paramErr;
	const UInt8* bytes = takeBytes(reader, size - 2);
	if (!bytes)
		return paramErr;
	ResourceReader item = { bytes, size - 2 };
	if (!readWord(&item, &type))
		return paramErr;

	for (unsigned i = 0; i < 4; i++)
		result->states[i].contentType = kHMNoContent;
	// Items compared by name or using named resources are not converted
	if (type != khmmString && type != khmmStringRes && type != khmmPict && type != khmmTERes && type != khmmSTRRes)
	{
		result->skip = true;
		return noErr;
	}
	// The balloon tip and the alternate rectangle mean nothing to a help tag
	if (dialog && !takeBytes(&item, 12))
		return paramErr;
	for (unsigned i = 0; i < 4; i++)
	{
		OSStatus status = readMessage(&item, type, &result->states[i]);
		if (status != noErr)
			return status;
	}
	return noErr;
}

// The messages for the component at position: an empty message, and an item the resource does not reach, get the
// missing-items one. False when there is nothing to show.
static Boolean resolveItem(const BalloonHelpItem* items, unsigned count, unsigned position, HMHelpContent states[4])
{
	const BalloonHelpItem* item = position < count ? &items[position] : &items[0];
	Boolean any = false;

	if (item->skip)
		return false;
	for (unsigned i = 0; i < 4; i++)
	{
		states[i] = item->states[i];
		if (states[i].contentType == kHMNoContent && !items[0].skip)
			states[i] = items[0].states[i];
		any |= states[i].contentType != kHMNoContent;
	}
	return any;
}

static void makeContent(const HMHelpContent* message, HMHelpContentRec* content)
{
	memset(content, 0, sizeof(*content));
	content->version = kMacHelpVersion;
	content->content[kHMMinimumContentIndex] = *message;
	content->content[kHMMaximumContentIndex].contentType = kHMNoContent;
}

static OSStatus loadBalloonHelp(ResType resourceType, SInt16 resourceID, BalloonHelpItem** records, unsigned* count,
	SInt16* firstIndex)
{
	Handle resource = GetResource(resourceType, resourceID);
	if (!resource)
		return ResError() ? ResError() : resNotFound;

	SignedByte state = HGetState(resource);
	HLock(resource);
	ResourceReader reader = { (const UInt8*) *resource, GetHandleSize(resource) };
	UInt16 version, index = 0, entries;
	OSStatus status = paramErr;
	Boolean dialog = resourceType == 'hdlg';
	BalloonHelpItem* items = NULL;

	// The header: version; for 'hdlg' the index of its first item; options, balloon definition, variant and count
	if (readWord(&reader, &version))
	{
		if (version != kBalloonResourceVersion)
			status = hmWrongVersion;
		else if ((!dialog || readWord(&reader, &index)) && takeBytes(&reader, 8) && readWord(&reader, &entries)
			&& entries >= 1 && entries <= reader.left / 4)
		{
			items = calloc(entries, sizeof(*items));
			status = items ? noErr : memFullErr;
			for (unsigned i = 0; i < entries && status == noErr; i++)
				status = readItem(&reader, dialog, &items[i]);
			if (status == noErr)
			{
				*count = entries;
				*firstIndex = (SInt16) index;
			}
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
	SInt16 first;
	OSStatus status = loadBalloonHelp('hmnu', inHmnuRsrcID, &items, &count, &first);
	if (status != noErr)
		return status;
	unsigned menuItems = CountMenuItems(inMenu);
	// Item 0 is the menu title
	for (unsigned i = 0; i <= menuItems && status == noErr; i++)
	{
		HMHelpContent states[4];
		HMHelpContentRec content;

		if (!resolveItem(items, count, i + 1, states))
			continue;
		makeContent(&states[0], &content);
		status = HMSetMenuItemHelpContent(inMenu, i, &content);
		if (status == noErr && i)
			status = SetMenuItemProperty(inMenu, i, kHIMenuBalloonCreator, kHIMenuBalloonStatesTag, sizeof(states), states);
	}
	free(items);
	return status;
}

OSStatus HMSetDialogHelpFromBalloonRsrc(DialogRef inDialog, SInt16 inHdlgRsrcID, SInt16 inItemStart)
{
	if (!inDialog || inItemStart < 1)
		return paramErr;
	SInt16 limit = CountDITL(inDialog);
	if (inItemStart > limit + 1)
		return paramErr;

	BalloonHelpItem* items;
	unsigned count;
	SInt16 first;
	OSStatus status = loadBalloonHelp('hdlg', inHdlgRsrcID, &items, &count, &first);
	if (status != noErr)
		return status;
	for (int item = inItemStart; item <= limit && status == noErr; item++)
	{
		// The first component after the missing-items one is for item inItemStart plus the index of the header
		int position = item - inItemStart - first + 1;
		HMHelpContent states[4];
		HMHelpContentRec content;
		ControlRef control;

		if (!resolveItem(items, count, position >= 1 ? (unsigned) position : count, states)
			|| states[0].contentType == kHMNoContent || GetDialogItemAsControl(inDialog, item, &control) != noErr)
			continue;
		makeContent(&states[0], &content);
		status = HMSetControlHelpContent(control, &content);
	}
	free(items);
	return status;
}
#endif
