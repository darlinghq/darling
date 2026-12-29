/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/HIToolbar.h>
#include <HIToolbox/CarbonEvents.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdlib.h>
#include "HIToolboxPrivate.h"
#include "HIObjectInternal.h"
#include "HIToolbarInternal.h"
#include "HIViewPrivate.h"
#include <CoreText/CoreText.h>
#include <HIServices/Icons.h>

#define toolbarClassID CFSTR("com.apple.hitoolbar")
#define toolbarViewClassID CFSTR("org.darlingproject.hitoolbar.view")

struct ToolbarView {
	struct ToolbarView* next;
	HIViewRef view;
	HIToolbarRef toolbar;
	WindowRef window;
	CFMutableDictionaryRef overrides;
};

struct ToolbarOverride {
	OptionBits mask, value;
};

struct Toolbar {
	CFStringRef identifier;
	OptionBits attributes;
	HIToolbarDisplayMode mode;
	HIToolbarDisplaySize size;
	CFMutableArrayRef items;
	HIObjectRef delegate;
	bool changingItems, restoring, saving, configured;
	struct ToolbarView* views;
};

struct ToolbarItem {
	CFStringRef identifier, label, shortHelp, longHelp;
	OptionBits attributes;
	MenuCommand command;
	IconRef icon;
	CGImageRef image;
	MenuRef menu;
	HIToolbarRef toolbar;
};

static struct Toolbar* toolbarOf(HIToolbarRef toolbar)
{
	return HIObjectDynamicCast(toolbar, toolbarClassID);
}

static struct ToolbarItem* itemOf(HIToolbarItemRef item)
{
	return HIObjectDynamicCast(item, kHIToolbarItemClassID);
}

static void updateToolbar(struct Toolbar* toolbar, bool layout);
static OSStatus saveToolbar(HIToolbarRef toolbar);
static OSStatus loadToolbar(HIToolbarRef toolbar);
static OSStatus toolbarViewEvent(EventHandlerCallRef call, EventRef event, void* data);

static void detachItem(HIToolbarItemRef item)
{
	struct ToolbarItem* state = itemOf(item);
	struct Toolbar* toolbar = toolbarOf(state->toolbar);
	for (struct ToolbarView* view = toolbar ? toolbar->views : NULL; view; view = view->next)
		CFDictionaryRemoveValue(view->overrides, item);
	state->toolbar = NULL;
	_HISetEventTargetNext(HIObjectGetEventTarget(item), NULL);
}

static void freeToolbar(struct Toolbar* toolbar)
{
	if (toolbar->items)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(toolbar->items); i++)
			detachItem((HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, i));
		CFRelease(toolbar->items);
	}
	if (toolbar->delegate)
		CFRelease(toolbar->delegate);
	if (toolbar->identifier)
		CFRelease(toolbar->identifier);
	free(toolbar);
}

static void freeItem(struct ToolbarItem* item)
{
	if (item->identifier)
		CFRelease(item->identifier);
	if (item->label)
		CFRelease(item->label);
	if (item->shortHelp)
		CFRelease(item->shortHelp);
	if (item->longHelp)
		CFRelease(item->longHelp);
	if (item->icon)
		ReleaseIconRef(item->icon);
	if (item->image)
		CGImageRelease(item->image);
	if (item->menu)
		ReleaseMenu(item->menu);
	free(item);
}

static OSStatus objectEvent(EventRef event, void* data, size_t size)
{
	if (GetEventKind(event) == kEventHIObjectConstruct)
	{
		void* state = calloc(1, size);
		if (!state)
			return memFullErr;

		OSStatus status = SetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, sizeof(state), &state);
		if (status != noErr)
			free(state);
		return status;
	}
	return eventNotHandledErr;
}

static OSStatus toolbarEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	if (GetEventKind(event) == kEventHIObjectDestruct)
	{
		freeToolbar(data);
		return noErr;
	}
	return objectEvent(event, data, sizeof(struct Toolbar));
}

static OSStatus itemEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	if (GetEventKind(event) == kEventHIObjectDestruct)
	{
		freeItem(data);
		return noErr;
	}
	return objectEvent(event, data, sizeof(struct ToolbarItem));
}

static pthread_once_t toolbarOnce = PTHREAD_ONCE_INIT;
static OSStatus toolbarRegistration;

static void registerToolbarClasses(void)
{
	const EventTypeSpec events[] = { { kEventClassHIObject, kEventHIObjectDestruct } };
	HIObjectClassRef toolbarClass;
	toolbarRegistration = HIObjectRegisterSubclass(toolbarClassID, NULL, 0, toolbarEvent,
		GetEventTypeCount(events), events, NULL, &toolbarClass);
	if (toolbarRegistration != noErr)
		return;
	toolbarRegistration = HIObjectRegisterSubclass(kHIToolbarItemClassID, NULL, 0, itemEvent,
		GetEventTypeCount(events), events, NULL, NULL);
	if (toolbarRegistration != noErr)
	{
		HIObjectUnregisterClass(toolbarClass);
		return;
	}
	const EventTypeSpec viewEvents[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct }, { kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlHitTest }, { kEventClassControl, kEventControlTrack },
		{ kEventClassControl, kEventControlHit },
	};
	toolbarRegistration = HIObjectRegisterSubclass(toolbarViewClassID, kHIViewClassID, 0,
		toolbarViewEvent, GetEventTypeCount(viewEvents), viewEvents, NULL, NULL);
}

static EventRef toolbarEventWithItem(HIToolbarRef toolbar, UInt32 kind, HIToolbarItemRef item)
{
	EventRef event;

	if (CreateEvent(NULL, kEventClassToolbar, kind, GetCurrentEventTime(), 0, &event) != noErr)
		return NULL;
	OSStatus status = SetEventParameter(event, kEventParamToolbar, typeHIToolbarRef, sizeof(toolbar), &toolbar);
	if (status == noErr && item)
		status = SetEventParameter(event, kEventParamToolbarItem, typeHIToolbarItemRef, sizeof(item), &item);
	if (status != noErr)
	{
		ReleaseEvent(event);
		return NULL;
	}
	return event;
}

static OSStatus sendToolbarEvent(HIToolbarRef toolbar, EventRef event)
{
	struct Toolbar* state = toolbarOf(toolbar);
	CFRetain(toolbar);
	OSStatus status = SendEventToEventTarget(event, HIObjectGetEventTarget(toolbar));

	if (status == eventNotHandledErr && state->delegate)
	{
		HIObjectRef delegate = (HIObjectRef) CFRetain(state->delegate);
		status = SendEventToEventTarget(event, HIObjectGetEventTarget(delegate));
		CFRelease(delegate);
	}
	CFRelease(toolbar);
	return status;
}

static void notifyToolbar(HIToolbarRef toolbar, UInt32 kind, HIToolbarItemRef item)
{
	EventRef event = toolbarEventWithItem(toolbar, kind, item);
	if (event)
	{
		sendToolbarEvent(toolbar, event);
		ReleaseEvent(event);
	}
}

static void notifyItem(HIToolbarItemRef item, UInt32 kind)
{
	struct Toolbar* toolbar = toolbarOf(itemOf(item)->toolbar);
	if (toolbar && kind != kEventToolbarItemPerformAction)
		updateToolbar(toolbar, false);
	EventRef event;
	if (CreateEvent(NULL, kEventClassToolbarItem, kind, GetCurrentEventTime(), 0, &event) == noErr)
	{
		if (SetEventParameter(event, kEventParamToolbarItem, typeHIToolbarItemRef, sizeof(item), &item) == noErr)
			SendEventToEventTarget(event, HIObjectGetEventTarget(item));
		ReleaseEvent(event);
	}
}

static bool isString(CFTypeRef value)
{
	return value && CFGetTypeID(value) == CFStringGetTypeID();
}

OSStatus HIToolbarCreate(CFStringRef inIdentifier, OptionBits inAttributes, HIToolbarRef* outToolbar)
{
	if (!outToolbar)
		return paramErr;
	*outToolbar = NULL;
	if (!isString(inIdentifier) || (inAttributes & ~kHIToolbarValidAttrs))
		return paramErr;

	pthread_once(&toolbarOnce, registerToolbarClasses);
	if (toolbarRegistration != noErr)
		return toolbarRegistration;
	HIToolbarRef toolbar;
	OSStatus status = HIObjectCreate(toolbarClassID, NULL, &toolbar);
	if (status != noErr)
		return status;
	struct Toolbar* state = toolbarOf(toolbar);
	state->identifier = CFStringCreateCopy(NULL, inIdentifier);
	state->items = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	state->attributes = inAttributes;
	// icon and label, regular size (10.14)
	state->mode = kHIToolbarDisplayModeIconAndLabel;
	state->size = kHIToolbarDisplaySizeRegular;
	if (!state->identifier || !state->items)
	{
		CFRelease(toolbar);
		return memFullErr;
	}
	*outToolbar = toolbar;
	return noErr;
}

OSStatus HIToolbarGetAttributes(HIToolbarRef inToolbar, OptionBits* outAttributes)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || !outAttributes)
		return paramErr;
	*outAttributes = state->attributes;
	return noErr;
}

OSStatus HIToolbarChangeAttributes(HIToolbarRef inToolbar, OptionBits inAttrsToSet, OptionBits inAttrsToClear)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || ((inAttrsToSet | inAttrsToClear) & ~kHIToolbarValidAttrs))
		return paramErr;
	state->attributes = (state->attributes & ~inAttrsToClear) | inAttrsToSet;
	return (inAttrsToSet & kHIToolbarAutoSavesConfig) && state->configured ? saveToolbar(inToolbar) : noErr;
}

OSStatus HIToolbarGetDisplayMode(HIToolbarRef inToolbar, HIToolbarDisplayMode* outDisplayMode)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || !outDisplayMode)
		return paramErr;
	*outDisplayMode = state->mode;
	return noErr;
}

OSStatus HIToolbarSetDisplayMode(HIToolbarRef inToolbar, HIToolbarDisplayMode inDisplayMode)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || inDisplayMode > kHIToolbarDisplayModeLabelOnly)
		return paramErr;
	if (state->mode != inDisplayMode)
	{
		state->mode = inDisplayMode;
		CFRetain(inToolbar);
		notifyToolbar(inToolbar, kEventToolbarDisplayModeChanged, NULL);
		updateToolbar(state, false);
		OSStatus status = saveToolbar(inToolbar);
		CFRelease(inToolbar);
		return status;
	}
	return noErr;
}

OSStatus HIToolbarGetDisplaySize(HIToolbarRef inToolbar, HIToolbarDisplaySize* outSize)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || !outSize)
		return paramErr;
	*outSize = state->size;
	return noErr;
}

OSStatus HIToolbarSetDisplaySize(HIToolbarRef inToolbar, HIToolbarDisplaySize inSize)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || inSize > kHIToolbarDisplaySizeSmall)
		return paramErr;
	if (state->size != inSize)
	{
		state->size = inSize;
		CFRetain(inToolbar);
		notifyToolbar(inToolbar, kEventToolbarDisplaySizeChanged, NULL);
		updateToolbar(state, true);
		OSStatus status = saveToolbar(inToolbar);
		CFRelease(inToolbar);
		return status;
	}
	return noErr;
}

OSStatus HIToolbarCopyIdentifier(HIToolbarRef inToolbar, CFStringRef* outIdentifier)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || !outIdentifier)
		return paramErr;
	*outIdentifier = CFRetain(state->identifier);
	return noErr;
}

OSStatus HIToolbarCopyItems(HIToolbarRef inToolbar, CFArrayRef* outItems)
{
	struct Toolbar* state = toolbarOf(inToolbar);
	if (!state || !outItems)
		return paramErr;
	*outItems = CFArrayCreateCopy(NULL, state->items);
	return *outItems ? noErr : memFullErr;
}

OSStatus HIToolbarCreateItemWithIdentifier(HIToolbarRef inToolbar, CFStringRef inIdentifier, CFTypeRef inConfigData,
	HIToolbarItemRef* outItem)
{
	if (!outItem)
		return paramErr;
	*outItem = NULL;
	if (!toolbarOf(inToolbar) || !isString(inIdentifier))
		return paramErr;

	if (CFEqual(inIdentifier, kHIToolbarSeparatorIdentifier))
		return HIToolbarItemCreate(inIdentifier, kHIToolbarItemIsSeparator | kHIToolbarItemAllowDuplicates, outItem);
	if (CFEqual(inIdentifier, kHIToolbarSpaceIdentifier) || CFEqual(inIdentifier, kHIToolbarFlexibleSpaceIdentifier))
		return HIToolbarItemCreate(inIdentifier, kHIToolbarItemAllowDuplicates, outItem);

	EventRef event = toolbarEventWithItem(inToolbar, kEventToolbarCreateItemWithIdentifier, NULL);
	if (!event)
		return memFullErr;
	OSStatus status = SetEventParameter(event, kEventParamToolbarItemIdentifier, typeCFStringRef,
		sizeof(inIdentifier), &inIdentifier);
	if (status == noErr && inConfigData)
		status = SetEventParameter(event, kEventParamToolbarItemConfigData, typeCFTypeRef,
			sizeof(inConfigData), &inConfigData);
	if (status == noErr)
		status = sendToolbarEvent(inToolbar, event);
	if (status == noErr)
	{
		HIToolbarItemRef item = NULL;
		status = GetEventParameter(event, kEventParamToolbarItem, typeHIToolbarItemRef, NULL, sizeof(item), NULL, &item);
		if (status == noErr && !itemOf(item))
			status = paramErr;
		if (status == noErr)
			*outItem = item;
	}
	ReleaseEvent(event);
	return status;
}

static bool duplicateItem(CFArrayRef items, const struct ToolbarItem* state)
{
	if (state->attributes & kHIToolbarItemAllowDuplicates)
		return false;
	for (CFIndex i = 0; i < CFArrayGetCount(items); i++)
	{
		HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(items, i);
		if (CFEqual(state->identifier, itemOf(item)->identifier))
			return true;
	}
	return false;
}

static void attachItem(HIToolbarRef toolbar, HIToolbarItemRef item)
{
	itemOf(item)->toolbar = toolbar;
	_HISetEventTargetNext(HIObjectGetEventTarget(item), HIObjectGetEventTarget(toolbar));
}

OSStatus HIToolbarInsertItemAtIndex(HIToolbarRef inToolbar, HIToolbarItemRef inItem, CFIndex inIndex)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	struct ToolbarItem* item = itemOf(inItem);
	if (!toolbar || !item || item->toolbar || inIndex < 0 || inIndex > CFArrayGetCount(toolbar->items) ||
		toolbar->changingItems || duplicateItem(toolbar->items, item))
		return paramErr;

	CFArrayInsertValueAtIndex(toolbar->items, inIndex, inItem);
	attachItem(inToolbar, inItem);
	toolbar->configured = true;
	CFRetain(inToolbar);
	notifyToolbar(inToolbar, kEventToolbarItemAdded, inItem);
	updateToolbar(toolbar, false);
	OSStatus status = saveToolbar(inToolbar);
	CFRelease(inToolbar);
	return status;
}

OSStatus HIToolbarAppendItem(HIToolbarRef inToolbar, HIToolbarItemRef inItem)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	return toolbar ? HIToolbarInsertItemAtIndex(inToolbar, inItem, CFArrayGetCount(toolbar->items)) : paramErr;
}

OSStatus HIToolbarRemoveItemAtIndex(HIToolbarRef inToolbar, CFIndex inIndex)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	if (!toolbar || toolbar->changingItems || inIndex < 0 || inIndex >= CFArrayGetCount(toolbar->items))
		return paramErr;

	HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, inIndex);
	CFRetain(item);
	detachItem(item);
	CFArrayRemoveValueAtIndex(toolbar->items, inIndex);
	toolbar->configured = true;
	CFRetain(inToolbar);
	notifyToolbar(inToolbar, kEventToolbarItemRemoved, item);
	CFRelease(item);
	updateToolbar(toolbar, false);
	OSStatus status = saveToolbar(inToolbar);
	CFRelease(inToolbar);
	return status;
}

OSStatus HIToolbarSetItemsWithIdentifiers(HIToolbarRef inToolbar, CFArrayRef inArray)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	if (!toolbar || toolbar->changingItems || !inArray || CFGetTypeID(inArray) != CFArrayGetTypeID())
		return paramErr;
	CFMutableArrayRef items = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!items)
		return memFullErr;

	OSStatus status = noErr;
	CFRetain(inToolbar);
	toolbar->changingItems = true;
	for (CFIndex i = 0; i < CFArrayGetCount(inArray) && status == noErr; i++)
	{
		CFTypeRef identifier = CFArrayGetValueAtIndex(inArray, i);
		CFTypeRef data = NULL;
		if (identifier && CFGetTypeID(identifier) == CFDictionaryGetTypeID())
		{
			data = CFDictionaryGetValue(identifier, kHIToolbarDataKey);
			identifier = CFDictionaryGetValue(identifier, kHIToolbarIdentifierKey);
		}
		HIToolbarItemRef item;
		status = HIToolbarCreateItemWithIdentifier(inToolbar, identifier, data, &item);
		if (status == noErr)
		{
			struct ToolbarItem* state = itemOf(item);
			if (state->toolbar || duplicateItem(items, state) ||
				CFArrayContainsValue(items, CFRangeMake(0, CFArrayGetCount(items)), item))
				status = paramErr;
			else
				CFArrayAppendValue(items, item);
			CFRelease(item);
		}
	}
	if (status == noErr)
	{
		CFMutableArrayRef old = toolbar->items;
		notifyToolbar(inToolbar, kEventToolbarBeginMultiChange, NULL);
		toolbar->items = items;
		for (CFIndex i = 0; i < CFArrayGetCount(old); i++)
		{
			HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(old, i);
			detachItem(item);
			notifyToolbar(inToolbar, kEventToolbarItemRemoved, item);
		}
		for (CFIndex i = 0; i < CFArrayGetCount(items); i++)
		{
			HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(items, i);
			attachItem(inToolbar, item);
			notifyToolbar(inToolbar, kEventToolbarItemAdded, item);
		}
		CFRelease(old);
		notifyToolbar(inToolbar, kEventToolbarEndMultiChange, NULL);
	}
	else
		CFRelease(items);
	toolbar->changingItems = false;
	if (status == noErr)
	{
		toolbar->configured = true;
		updateToolbar(toolbar, false);
		status = saveToolbar(inToolbar);
	}
	CFRelease(inToolbar);
	return status;
}

OSStatus HIToolbarSetDelegate(HIToolbarRef inToolbar, HIObjectRef inDelegate)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	if (!toolbar || inDelegate == inToolbar || (inDelegate && !_HIObjectIsManaged(inDelegate)))
		return paramErr;
	HIObjectRef old = toolbar->delegate;
	toolbar->delegate = inDelegate ? (HIObjectRef) CFRetain(inDelegate) : NULL;
	if (old)
		CFRelease(old);
	return inDelegate && !toolbar->configured ? loadToolbar(inToolbar) : noErr;
}

HIObjectRef HIToolbarGetDelegate(HIToolbarRef inToolbar)
{
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	return toolbar ? toolbar->delegate : NULL;
}

OSStatus HIToolbarItemCreate(CFStringRef inIdentifier, OptionBits inOptions, HIToolbarItemRef* outItem)
{
	if (!outItem)
		return paramErr;
	*outItem = NULL;
	if (!isString(inIdentifier) || (inOptions & ~kHIToolbarItemValidAttrs))
		return paramErr;
	pthread_once(&toolbarOnce, registerToolbarClasses);
	if (toolbarRegistration != noErr)
		return toolbarRegistration;

	HIToolbarItemRef item;
	OSStatus status = HIObjectCreate(kHIToolbarItemClassID, NULL, &item);
	if (status != noErr)
		return status;
	struct ToolbarItem* state = itemOf(item);
	state->identifier = CFStringCreateCopy(NULL, inIdentifier);
	state->attributes = inOptions;
	if (!state->identifier)
	{
		CFRelease(item);
		return memFullErr;
	}
	*outItem = item;
	return noErr;
}

OSStatus HIToolbarItemCopyIdentifier(HIToolbarItemRef inItem, CFStringRef* outIdentifier)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outIdentifier)
		return paramErr;
	*outIdentifier = CFRetain(state->identifier);
	return noErr;
}

OSStatus HIToolbarItemGetAttributes(HIToolbarItemRef inItem, OptionBits* outAttributes)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outAttributes)
		return paramErr;
	*outAttributes = state->attributes;
	return noErr;
}

OSStatus HIToolbarItemChangeAttributes(HIToolbarItemRef inItem, OptionBits inAttrsToSet, OptionBits inAttrsToClear)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || ((inAttrsToSet | inAttrsToClear) & ~kHIToolbarItemMutableAttrs))
		return paramErr;
	OptionBits old = state->attributes;
	state->attributes = (old & ~inAttrsToClear) | inAttrsToSet;
	OptionBits changes = old ^ state->attributes;

	CFRetain(inItem);
	if (changes & kHIToolbarItemDisabled)
		notifyItem(inItem, kEventToolbarItemEnabledStateChanged);
	if (changes & kHIToolbarItemSelected)
		notifyItem(inItem, kEventToolbarItemSelectedStateChanged);
	CFRelease(inItem);
	return noErr;
}

static struct ToolbarView* viewForWindow(struct Toolbar* toolbar, WindowRef window)
{
	if (!toolbar || !IsValidWindowPtr(window))
		return NULL;
	for (struct ToolbarView* view = toolbar->views; view; view = view->next)
	{
		if (view->window == window)
			return view;
	}
	return NULL;
}

static struct ToolbarOverride itemOverride(struct ToolbarView* view, HIToolbarItemRef item)
{
	struct ToolbarOverride result = { 0 };
	CFDataRef data = CFDictionaryGetValue(view->overrides, item);
	if (data)
		CFDataGetBytes(data, CFRangeMake(0, sizeof(result)), (UInt8*) &result);
	return result;
}

static OptionBits combinedItemAttributes(struct ToolbarView* view, HIToolbarItemRef item)
{
	struct ToolbarOverride local = itemOverride(view, item);
	return (itemOf(item)->attributes & ~local.mask) | local.value;
}

OSStatus HIToolbarItemGetAttributesInWindow(HIToolbarItemRef inItem, WindowRef inWindow,
	OptionBits* outOverriddenAttributes, OptionBits* outCombinedAttributes)
{
	struct ToolbarItem* item = itemOf(inItem);
	struct ToolbarView* view = item ? viewForWindow(toolbarOf(item->toolbar), inWindow) : NULL;
	if (!view || (!outOverriddenAttributes && !outCombinedAttributes))
		return paramErr;
	struct ToolbarOverride local = itemOverride(view, inItem);
	if (outOverriddenAttributes)
		*outOverriddenAttributes = local.mask;
	if (outCombinedAttributes)
		*outCombinedAttributes = (item->attributes & ~local.mask) | local.value;
	return noErr;
}

OSStatus HIToolbarItemChangeAttributesInWindow(HIToolbarItemRef inItem, WindowRef inWindow, OptionBits inAttrsToSet,
	OptionBits inAttrsToClear, OptionBits inAttrsToNoLongerOverride)
{
	struct ToolbarItem* item = itemOf(inItem);
	struct ToolbarView* view = item ? viewForWindow(toolbarOf(item->toolbar), inWindow) : NULL;
	if (!view || ((inAttrsToSet | inAttrsToClear | inAttrsToNoLongerOverride) & ~kHIToolbarItemMutableAttrs))
		return paramErr;
	OptionBits old = combinedItemAttributes(view, inItem);
	struct ToolbarOverride local = itemOverride(view, inItem);
	local.mask = (local.mask | inAttrsToSet | inAttrsToClear) & ~inAttrsToNoLongerOverride;
	local.value = ((local.value & ~inAttrsToClear) | inAttrsToSet) & local.mask;
	if (local.mask)
	{
		CFDataRef data = CFDataCreate(NULL, (const UInt8*) &local, sizeof(local));
		if (!data)
			return memFullErr;
		CFDictionarySetValue(view->overrides, inItem, data);
		CFRelease(data);
	}
	else
		CFDictionaryRemoveValue(view->overrides, inItem);
	OptionBits changes = old ^ combinedItemAttributes(view, inItem);
	HIViewSetNeedsDisplay(view->view, true);
	CFRetain(inItem);
	if (changes & kHIToolbarItemDisabled)
		notifyItem(inItem, kEventToolbarItemEnabledStateChanged);
	if (changes & kHIToolbarItemSelected)
		notifyItem(inItem, kEventToolbarItemSelectedStateChanged);
	CFRelease(inItem);
	return noErr;
}

OSStatus HIToolbarGetSelectedItemInWindow(HIToolbarRef inToolbar, WindowRef inWindow, HIToolbarItemRef* outItem)
{
	if (!outItem)
		return paramErr;
	*outItem = NULL;
	struct Toolbar* toolbar = toolbarOf(inToolbar);
	struct ToolbarView* view = viewForWindow(toolbar, inWindow);
	if (!view)
		return paramErr;
	for (CFIndex i = 0; i < CFArrayGetCount(toolbar->items); i++)
	{
		HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, i);
		if (combinedItemAttributes(view, item) & kHIToolbarItemSelected)
		{
			*outItem = item;
			break;
		}
	}
	return noErr;
}

static void replaceString(CFStringRef* field, CFStringRef copy)
{
	CFStringRef old = *field;
	*field = copy;
	if (old)
		CFRelease(old);
}

OSStatus HIToolbarItemSetLabel(HIToolbarItemRef inItem, CFStringRef inLabel)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || (inLabel && !isString(inLabel)))
		return paramErr;
	CFStringRef copy = inLabel ? CFStringCreateCopy(NULL, inLabel) : NULL;
	if (inLabel && !copy)
		return memFullErr;
	replaceString(&state->label, copy);
	notifyItem(inItem, kEventToolbarItemLabelChanged);
	return noErr;
}

OSStatus HIToolbarItemCopyLabel(HIToolbarItemRef inItem, CFStringRef* outLabel)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outLabel)
		return paramErr;
	*outLabel = state->label ? CFRetain(state->label) : NULL;
	return noErr;
}

OSStatus HIToolbarItemSetHelpText(HIToolbarItemRef inItem, CFStringRef inShortText, CFStringRef inLongText)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || (inShortText && !isString(inShortText)) || (inLongText && !isString(inLongText)))
		return paramErr;
	CFStringRef shortText = inShortText ? CFStringCreateCopy(NULL, inShortText) : NULL;
	CFStringRef longText = inLongText ? CFStringCreateCopy(NULL, inLongText) : NULL;
	if ((inShortText && !shortText) || (inLongText && !longText))
	{
		if (shortText)
			CFRelease(shortText);
		if (longText)
			CFRelease(longText);
		return memFullErr;
	}
	replaceString(&state->shortHelp, shortText);
	replaceString(&state->longHelp, longText);
	notifyItem(inItem, kEventToolbarItemHelpTextChanged);
	return noErr;
}

OSStatus HIToolbarItemCopyHelpText(HIToolbarItemRef inItem, CFStringRef* outShortText, CFStringRef* outLongText)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state)
		return paramErr;
	if (outShortText)
		*outShortText = state->shortHelp ? CFRetain(state->shortHelp) : NULL;
	if (outLongText)
		*outLongText = state->longHelp ? CFRetain(state->longHelp) : NULL;
	return noErr;
}

OSStatus HIToolbarItemSetCommandID(HIToolbarItemRef inItem, MenuCommand inCommandID)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state)
		return paramErr;
	state->command = inCommandID;
	notifyItem(inItem, kEventToolbarItemCommandIDChanged);
	return noErr;
}

OSStatus HIToolbarItemGetCommandID(HIToolbarItemRef inItem, MenuCommand* outCommandID)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outCommandID)
		return paramErr;
	*outCommandID = state->command;
	return noErr;
}

OSStatus HIToolbarItemSetIconRef(HIToolbarItemRef inItem, IconRef inIcon)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state)
		return paramErr;
	OSStatus status = inIcon ? AcquireIconRef(inIcon) : noErr;
	if (status != noErr)
		return status;

	if (state->icon)
		ReleaseIconRef(state->icon);
	if (state->image)
		CGImageRelease(state->image);
	state->icon = inIcon;
	state->image = NULL;
	notifyItem(inItem, kEventToolbarItemImageChanged);
	return noErr;
}

OSStatus HIToolbarItemSetImage(HIToolbarItemRef inItem, CGImageRef inImage)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || (inImage && CFGetTypeID(inImage) != CGImageGetTypeID()))
		return paramErr;
	CGImageRef oldImage = state->image;
	state->image = inImage ? CGImageRetain(inImage) : NULL;
	if (oldImage)
		CGImageRelease(oldImage);
	if (state->icon)
		ReleaseIconRef(state->icon);
	state->icon = NULL;
	notifyItem(inItem, kEventToolbarItemImageChanged);
	return noErr;
}

OSStatus HIToolbarItemCopyImage(HIToolbarItemRef inItem, CGImageRef* outImage)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outImage)
		return paramErr;
	*outImage = state->image ? CGImageRetain(state->image) : NULL;
	if (!state->icon)
		return noErr;
	// GUESS: rasterize an IconRef at the standard toolbar icon size.
	const size_t side = 32;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	if (!space)
		return memFullErr;
	CGContextRef context = CGBitmapContextCreate(NULL, side, side, 8, side * 4, space,
		(CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (!context)
		return memFullErr;
	CGRect bounds = CGRectMake(0, 0, side, side);
	OSStatus status = PlotIconRefInContext(context, &bounds, kAlignNone, kTransformNone, NULL, 0, state->icon);
	if (status == noErr)
	{
		*outImage = CGBitmapContextCreateImage(context);
		if (!*outImage)
			status = memFullErr;
	}
	CGContextRelease(context);
	return status;
}

OSStatus HIToolbarItemSetMenu(HIToolbarItemRef inItem, MenuRef inMenu)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state)
		return paramErr;
	OSStatus status = inMenu ? RetainMenu(inMenu) : noErr;
	if (status != noErr)
		return status;
	if (state->menu)
		ReleaseMenu(state->menu);
	state->menu = inMenu;
	return noErr;
}

OSStatus HIToolbarItemCopyMenu(HIToolbarItemRef inItem, MenuRef* outMenu)
{
	struct ToolbarItem* state = itemOf(inItem);
	if (!state || !outMenu)
		return paramErr;
	*outMenu = state->menu;
	return state->menu ? RetainMenu(state->menu) : noErr;
}

HIToolbarRef HIToolbarItemGetToolbar(HIToolbarItemRef inItem)
{
	struct ToolbarItem* state = itemOf(inItem);
	return state ? state->toolbar : NULL;
}

Boolean HIToolbarItemIsEnabled(HIToolbarItemRef inItem)
{
	struct ToolbarItem* state = itemOf(inItem);
	return state && !(state->attributes & kHIToolbarItemDisabled);
}

OSStatus HIToolbarItemSetEnabled(HIToolbarItemRef inItem, Boolean inEnabled)
{
	return HIToolbarItemChangeAttributes(inItem, inEnabled ? 0 : kHIToolbarItemDisabled,
		inEnabled ? kHIToolbarItemDisabled : 0);
}

OSStatus HIToolbarItemConfigDataChanged(HIToolbarItemRef inItem)
{
	struct ToolbarItem* item = itemOf(inItem);
	if (!item)
		return paramErr;
	return item->toolbar ? saveToolbar(item->toolbar) : noErr;
}

static CFStringRef toolbarPreferenceKey(struct Toolbar* toolbar)
{
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("HIToolbar Configuration %@"), toolbar->identifier);
}

static OSStatus saveToolbar(HIToolbarRef reference)
{
	struct Toolbar* toolbar = toolbarOf(reference);
	if (!(toolbar->attributes & kHIToolbarAutoSavesConfig) || !toolbar->configured || toolbar->restoring || toolbar->saving)
		return noErr;
	CFStringRef key = toolbarPreferenceKey(toolbar);
	CFArrayRef items = CFArrayCreateCopy(NULL, toolbar->items);
	CFMutableArrayRef identifiers = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	SInt32 mode = toolbar->mode, size = toolbar->size;
	CFNumberRef numbers[] = {
		CFNumberCreate(NULL, kCFNumberSInt32Type, &mode),
		CFNumberCreate(NULL, kCFNumberSInt32Type, &size),
	};
	OSStatus status = key && items && identifiers && numbers[0] && numbers[1] ? noErr : memFullErr;
	toolbar->saving = true;
	CFRetain(reference);
	for (CFIndex i = 0; status == noErr && i < CFArrayGetCount(items); i++)
	{
		HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(items, i);
		CFStringRef identifier = itemOf(item)->identifier;
		CFTypeRef data = NULL;
		EventRef event;
		if (CreateEvent(NULL, kEventClassToolbarItem, kEventToolbarItemGetPersistentData,
			GetCurrentEventTime(), 0, &event) == noErr)
		{
			SetEventParameter(event, kEventParamToolbarItem, typeHIToolbarItemRef, sizeof(item), &item);
			if (SendEventToEventTarget(event, HIObjectGetEventTarget(item)) == noErr &&
				GetEventParameter(event, kEventParamToolbarItemConfigData, typeCFTypeRef, NULL,
					sizeof(data), NULL, &data) == noErr && data)
			{
				if (CFPropertyListIsValid(data, kCFPropertyListBinaryFormat_v1_0))
				{
					const void* keys[] = { kHIToolbarIdentifierKey, kHIToolbarDataKey };
					const void* values[] = { identifier, data };
					CFDictionaryRef entry = CFDictionaryCreate(NULL, keys, values, 2,
						&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
					if (entry)
					{
						CFArrayAppendValue(identifiers, entry);
						CFRelease(entry);
					}
					else
						status = memFullErr;
				}
				else
					status = paramErr;
			}
			else
				CFArrayAppendValue(identifiers, identifier);
			ReleaseEvent(event);
		}
		else
			status = memFullErr;
	}
	if (status == noErr)
	{
		const void* keys[] = { CFSTR("items"), CFSTR("display mode"), CFSTR("display size") };
		const void* values[] = { identifiers, numbers[0], numbers[1] };
		CFDictionaryRef config = CFDictionaryCreate(NULL, keys, values, 3,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		if (config)
		{
			CFPreferencesSetAppValue(key, config, kCFPreferencesCurrentApplication);
			if (!CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication))
				status = ioErr;
			CFRelease(config);
		}
		else
			status = memFullErr;
	}
	toolbar->saving = false;
	CFRelease(reference);
	if (key)
		CFRelease(key);
	if (items)
		CFRelease(items);
	if (identifiers)
		CFRelease(identifiers);
	if (numbers[0])
		CFRelease(numbers[0]);
	if (numbers[1])
		CFRelease(numbers[1]);
	return status;
}

static CFArrayRef toolbarIdentifiers(HIToolbarRef toolbar, UInt32 kind)
{
	EventRef event = toolbarEventWithItem(toolbar, kind, NULL);
	if (!event)
		return NULL;
	CFArrayRef result = NULL;
	CFArrayRef identifiers;
	if (sendToolbarEvent(toolbar, event) == noErr &&
		GetEventParameter(event, kEventParamDirectObject, typeCFArrayRef, NULL, sizeof(identifiers), NULL,
			&identifiers) == noErr && identifiers && CFGetTypeID(identifiers) == CFArrayGetTypeID())
		result = CFArrayCreateCopy(NULL, identifiers);
	ReleaseEvent(event);
	return result;
}

static OSStatus loadToolbar(HIToolbarRef reference)
{
	struct Toolbar* toolbar = toolbarOf(reference);
	if (toolbar->configured || toolbar->restoring)
		return noErr;
	CFRetain(reference);
	toolbar->restoring = true;
	CFPropertyListRef config = NULL;
	if (toolbar->attributes & kHIToolbarAutoSavesConfig)
	{
		CFStringRef key = toolbarPreferenceKey(toolbar);
		if (key)
		{
			config = CFPreferencesCopyAppValue(key, kCFPreferencesCurrentApplication);
			CFRelease(key);
		}
	}
	OSStatus status = eventNotHandledErr;
	if (config && CFGetTypeID(config) == CFDictionaryGetTypeID())
	{
		CFArrayRef items = CFDictionaryGetValue(config, CFSTR("items"));
		if (items && CFGetTypeID(items) == CFArrayGetTypeID())
			status = HIToolbarSetItemsWithIdentifiers(reference, items);
		if (status == noErr)
		{
			CFNumberRef mode = CFDictionaryGetValue(config, CFSTR("display mode"));
			CFNumberRef size = CFDictionaryGetValue(config, CFSTR("display size"));
			SInt32 value;
			if (mode && CFGetTypeID(mode) == CFNumberGetTypeID() &&
				CFNumberGetValue(mode, kCFNumberSInt32Type, &value))
				HIToolbarSetDisplayMode(reference, value);
			if (size && CFGetTypeID(size) == CFNumberGetTypeID() &&
				CFNumberGetValue(size, kCFNumberSInt32Type, &value))
				HIToolbarSetDisplaySize(reference, value);
		}
	}
	if (config)
		CFRelease(config);
	if (status != noErr)
	{
		CFArrayRef defaults = toolbarIdentifiers(reference, kEventToolbarGetDefaultIdentifiers);
		if (defaults)
		{
			status = HIToolbarSetItemsWithIdentifiers(reference, defaults);
			CFRelease(defaults);
		}
		else if (status == eventNotHandledErr)
			status = noErr;
	}
	toolbar->restoring = false;
	CFRelease(reference);
	return status;
}

static CGFloat toolbarHeight(const struct Toolbar* toolbar)
{
	// GUESS: size the bar from the icon and text dimensions.
	return toolbar->size == kHIToolbarDisplaySizeSmall ? 33 : 46;
}

static void updateToolbar(struct Toolbar* toolbar, bool layout)
{
	CFMutableArrayRef views = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!views)
		return;
	for (struct ToolbarView* view = toolbar->views; view; view = view->next)
		CFArrayAppendValue(views, view->view);
	for (CFIndex i = 0; i < CFArrayGetCount(views); i++)
	{
		HIViewRef view = (HIViewRef) CFArrayGetValueAtIndex(views, i);
		HIViewSetNeedsDisplay(view, true);
		if (layout)
		{
			HIRect frame;
			HIViewGetFrame(view, &frame);
			frame.size.height = toolbarHeight(toolbar);
			HIViewSetFrame(view, &frame);
			_HILayoutWindowToolbar(HIViewGetWindow(view));
		}
	}
	CFRelease(views);
}

void _HIToolbarDetachView(HIViewRef ref)
{
	struct ToolbarView* view = HIObjectDynamicCast((HIObjectRef) ref, toolbarViewClassID);
	if (!view || !view->toolbar)
		return;
	HIToolbarRef reference = view->toolbar;
	struct ToolbarView** link = &toolbarOf(reference)->views;
	while (*link && *link != view)
		link = &(*link)->next;
	if (*link)
		*link = view->next;
	view->window = NULL;
	view->toolbar = NULL;
	CFRelease(reference);
}

OSStatus _HIToolbarCreateView(HIToolbarRef reference, WindowRef window, HIViewRef* out)
{
	struct Toolbar* toolbar = toolbarOf(reference);
	if (!toolbar)
		return paramErr;
	CFRetain(reference);
	OSStatus status = loadToolbar(reference);
	if (status == noErr)
	{
		HIRect bounds = CGRectMake(0, 0, 0, toolbarHeight(toolbar));
		status = hiCreateView(toolbarViewClassID, 'tbar', &bounds, out);
		if (status == noErr)
		{
			struct ToolbarView* view = HIObjectDynamicCast((HIObjectRef) *out, toolbarViewClassID);
			view->overrides = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
			if (!view->overrides)
			{
				CFRelease(*out);
				*out = NULL;
				status = memFullErr;
			}
			else
			{
				view->window = window;
				view->toolbar = (HIToolbarRef) CFRetain(reference);
				view->next = toolbar->views;
				toolbar->views = view;
			}
		}
	}
	CFRelease(reference);
	return status;
}

static CGFloat toolbarItemWidth(const struct Toolbar* toolbar, const struct ToolbarItem* item)
{
	if (item->attributes & kHIToolbarItemIsSeparator)
		return 10;
	if (CFEqual(item->identifier, kHIToolbarSpaceIdentifier) || CFEqual(item->identifier, kHIToolbarFlexibleSpaceIdentifier))
		return 24;
	return toolbar->size == kHIToolbarDisplaySizeSmall ? 48 : 64;
}

static ControlPartCode toolbarPartAt(struct ToolbarView* view, HIPoint point)
{
	struct Toolbar* toolbar = toolbarOf(view->toolbar);
	HIRect bounds;
	HIViewGetBounds(view->view, &bounds);
	if (!CGRectContainsPoint(bounds, point))
		return 0;
	CGFloat x = bounds.origin.x + 4;
	for (CFIndex i = 0; i < CFArrayGetCount(toolbar->items) && i < INT16_MAX; i++)
	{
		HIToolbarItemRef ref = (HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, i);
		struct ToolbarItem* item = itemOf(ref);
		x += toolbarItemWidth(toolbar, item);
		if (point.x < x)
			return (combinedItemAttributes(view, ref) & (kHIToolbarItemIsSeparator | kHIToolbarItemDisabled)) ? 0 : i + 1;
	}
	return 0;
}

static OSStatus drawToolbar(struct ToolbarView* view, EventRef event)
{
	CGContextRef context;
	if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL, sizeof(context), NULL, &context) != noErr)
		return eventNotHandledErr;
	HIRect bounds;
	HIViewGetBounds(view->view, &bounds);
	struct Toolbar* toolbar = toolbarOf(view->toolbar);
	CGContextSaveGState(context);
	CGContextSetGrayFillColor(context, 0.9, 1);
	CGContextFillRect(context, bounds);
	CGContextSetGrayFillColor(context, 0.62, 1);
	CGContextFillRect(context, CGRectMake(bounds.origin.x, CGRectGetMaxY(bounds) - 1, bounds.size.width, 1));
	CGFloat x = bounds.origin.x + 4;
	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSmallSystem, 0, NULL);
	const void* keys[] = { kCTFontAttributeName, kCTForegroundColorFromContextAttributeName };
	const void* values[] = { font, kCFBooleanTrue };
	CFDictionaryRef attrs = font ? CFDictionaryCreate(NULL, keys, values, 2,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
	for (CFIndex i = 0; i < CFArrayGetCount(toolbar->items) && x < CGRectGetMaxX(bounds); i++)
	{
		HIToolbarItemRef ref = (HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, i);
		struct ToolbarItem* item = itemOf(ref);
		CGFloat width = toolbarItemWidth(toolbar, item);
		OptionBits attributes = combinedItemAttributes(view, ref);
		if (attributes & kHIToolbarItemSelected)
		{
			CGContextSetGrayFillColor(context, 0.73, 1);
			CGContextFillRect(context, CGRectMake(x, bounds.origin.y + 2, width, bounds.size.height - 4));
		}
		if (attributes & kHIToolbarItemIsSeparator)
		{
			CGContextSetGrayFillColor(context, 0.62, 1);
			CGContextFillRect(context, CGRectMake(x + width / 2, bounds.origin.y + 5, 1, bounds.size.height - 10));
		}
		if (toolbar->mode != kHIToolbarDisplayModeLabelOnly && (item->image || item->icon))
		{
			CGFloat side = toolbar->size == kHIToolbarDisplaySizeSmall ? 16 : 24;
			CGRect icon = CGRectMake(x + (width - side) / 2, bounds.origin.y + 3, side, side);
			CGContextSaveGState(context);
			if (attributes & kHIToolbarItemDisabled)
				CGContextSetAlpha(context, 0.5);
			CGContextTranslateCTM(context, icon.origin.x, CGRectGetMaxY(icon));
			CGContextScaleCTM(context, 1, -1);
			CGRect local = CGRectMake(0, 0, side, side);
			if (item->image)
				CGContextDrawImage(context, local, item->image);
			else
				PlotIconRefInContext(context, &local, kAlignNone, kTransformNone, NULL, 0, item->icon);
			CGContextRestoreGState(context);
		}
		if (attrs && item->label && toolbar->mode != kHIToolbarDisplayModeIconOnly)
		{
			CFAttributedStringRef text = CFAttributedStringCreate(NULL, item->label, attrs);
			CTLineRef line = text ? CTLineCreateWithAttributedString(text) : NULL;
			if (line)
			{
				CGContextSaveGState(context);
				CGContextClipToRect(context, CGRectMake(x, bounds.origin.y, width, bounds.size.height));
				CGContextSetGrayFillColor(context, attributes & (kHIToolbarItemDisabled | kHIToolbarItemLabelDisabled) ? 0.5 : 0.12, 1);
				CGContextSetTextMatrix(context, CGAffineTransformMakeScale(1, -1));
				CGFloat labelWidth = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
				CGContextSetTextPosition(context, x + fmax(2, (width - labelWidth) / 2), CGRectGetMaxY(bounds) - 5);
				CTLineDraw(line, context);
				CGContextRestoreGState(context);
				CFRelease(line);
			}
			if (text)
				CFRelease(text);
		}
		x += width;
	}
	if (attrs)
		CFRelease(attrs);
	if (font)
		CFRelease(font);
	CGContextRestoreGState(context);
	return noErr;
}

static void toolbarPerformItem(struct ToolbarView* view, HIToolbarItemRef item)
{
	HIToolbarRef reference = (HIToolbarRef) CFRetain(view->toolbar);
	HIViewRef held = (HIViewRef) CFRetain(view->view);
	CFRetain(item);
	CFArrayRef selectable = toolbarIdentifiers(reference, kEventToolbarGetSelectableIdentifiers);
	if (selectable && view->toolbar == reference &&
		CFArrayContainsValue(selectable, CFRangeMake(0, CFArrayGetCount(selectable)), itemOf(item)->identifier))
	{
		CFArrayRef items = CFArrayCreateCopy(NULL, toolbarOf(reference)->items);
		if (items)
		{
			for (CFIndex i = 0; i < CFArrayGetCount(items) && view->toolbar == reference; i++)
			{
				HIToolbarItemRef candidate = (HIToolbarItemRef) CFArrayGetValueAtIndex(items, i);
				HIToolbarItemChangeAttributesInWindow(candidate, view->window,
					candidate == item ? kHIToolbarItemSelected : 0, candidate == item ? 0 : kHIToolbarItemSelected, 0);
			}
			CFRelease(items);
		}
	}
	if (selectable)
		CFRelease(selectable);
	notifyItem(item, kEventToolbarItemPerformAction);
	struct ToolbarItem* state = itemOf(item);
	if (view->toolbar == reference && state->menu)
	{
		MenuRef menu = state->menu;
		RetainMenu(menu);
		HIRect frame;
		HIViewGetBounds(view->view, &frame);
		Point mouse;
		GetGlobalMouse(&mouse);
		HIPoint location = CGPointMake(frame.origin.x, CGRectGetMaxY(frame));
		HIPointConvert(&location, kHICoordSpaceView, view->view, kHICoordSpace72DPIGlobal, NULL);
		long choice = PopUpMenuSelect(menu, location.y, mouse.h, 0);
		MenuCommand command;
		if (choice && view->toolbar == reference && GetMenuItemCommandID(menu, (MenuItemIndex) choice, &command) == noErr)
			hiSendCommand(view->view, command, state->attributes & kHIToolbarItemSendCmdToUserFocus);
		ReleaseMenu(menu);
	}
	else if (view->toolbar == reference)
		hiSendCommand(view->view, state->command, state->attributes & kHIToolbarItemSendCmdToUserFocus);
	CFRelease(item);
	CFRelease(reference);
	CFRelease(held);
}

static OSStatus toolbarViewEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct ToolbarView* view = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (kind == kEventHIObjectConstruct)
		{
			HIViewRef ref;
			OSStatus status = hiConstructStorage(event, sizeof(*view), (void**) &view, &ref);
			if (status == noErr)
				view->view = ref;
			return status;
		}
		if (kind == kEventHIObjectDestruct)
		{
			_HIToolbarDetachView(view->view);
			if (view->overrides)
				CFRelease(view->overrides);
			free(view);
			return noErr;
		}
	}
	if (!view || !view->toolbar)
		return eventNotHandledErr;
	if (kind == kEventControlDraw)
		return drawToolbar(view, event);
	if (kind == kEventControlHitTest || kind == kEventControlTrack)
	{
		HIPoint location;
		if (hiGetPoint(event, &location) != noErr)
			return eventNotHandledErr;
		ControlPartCode part = toolbarPartAt(view, location);
		if (kind == kEventControlTrack && part)
		{
			Point point;
			MouseTrackingResult tracking;
			HIViewRef held = (HIViewRef) CFRetain(view->view);
			do
			{
				if (TrackMouseLocation((GrafPtr) -1, &point, &tracking) != noErr)
				{
					CFRelease(held);
					return hiSetPart(event, 0);
				}
			} while (tracking != kMouseTrackingMouseUp && tracking != kMouseTrackingUserCancelled);
			location = CGPointMake(point.h, point.v);
			HIPointConvert(&location, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceView, view->view);
			if (!view->toolbar || tracking != kMouseTrackingMouseUp || toolbarPartAt(view, location) != part)
				part = 0;
			CFRelease(held);
		}
		return hiSetPart(event, part);
	}
	if (kind == kEventControlHit)
	{
		ControlPartCode part;
		struct Toolbar* toolbar = toolbarOf(view->toolbar);
		if (GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part) == noErr &&
			part > 0 && part <= CFArrayGetCount(toolbar->items))
		{
			HIToolbarItemRef item = (HIToolbarItemRef) CFArrayGetValueAtIndex(toolbar->items, part - 1);
			toolbarPerformItem(view, item);
			return noErr;
		}
	}
	return eventNotHandledErr;
}
#endif
