/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include "HIViewPrivate.h"
#include "MenusInternal.h"
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/Menus.h>
#include <CoreText/CoreText.h>
#include <limits.h>
#include <pthread.h>

#define comboAttributes (kHIComboBoxStandardAttributes | kHIComboBoxAutoSortAttribute)
#define searchAttributes (kHISearchFieldAttributesCancel | kHISearchFieldAttributesSearchIcon)

struct TextField {
	HIViewRef view, edit;
	CFMutableArrayRef items;
	CFStringRef description;
	MenuRef menu, activeMenu;
	EventHandlerRef keyboard;
	EventLoopTimerRef popupTimer;
	OptionBits attributes;
	bool search, listVisible;
};

static struct TextField* fieldOf(HIViewRef view, bool search)
{
	return HIObjectDynamicCast((HIObjectRef) view, search ? kHISearchFieldClassID : kHIComboBoxClassID);
}

static bool validText(CFStringRef text)
{
	return text && CFGetTypeID(text) == CFStringGetTypeID();
}

static CFStringRef fieldText(ControlRef control, void* context)
{
	struct TextField* field = context;
	return HIViewCopyText(field->edit);
}

static OSStatus setFieldText(ControlRef control, CFStringRef text, void* context)
{
	struct TextField* field = context;
	return HIViewSetText(field->edit, text);
}

static const HIControlTextOwner textOwner = { .copyText = fieldText, .setText = setFieldText };

static void layoutField(struct TextField* field)
{
	HIRect bounds;
	HIViewGetBounds(field->view, &bounds);
	CGFloat left = field->search && (field->menu || (field->attributes & kHISearchFieldAttributesSearchIcon)) ? 18 : 0;
	CGFloat right = !field->search || (field->attributes & kHISearchFieldAttributesCancel) ? 18 : 0;
	HIRect frame = CGRectMake(bounds.origin.x + left, bounds.origin.y,
		fmax(0, bounds.size.width - left - right), bounds.size.height);
	HIViewSetFrame(field->edit, &frame);
}

static OSStatus fieldEvent(struct TextField* field, UInt32 kind, CFIndex selection)
{
	EventRef event;
	OSType cls = field->search ? kEventClassSearchField : kEventClassHIComboBox;
	OSStatus status = CreateEvent(NULL, cls, kind, GetCurrentEventTime(), 0, &event);
	if (status == noErr)
	{
		SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(field->view), &field->view);
		if (!field->search)
			SetEventParameter(event, kEventParamComboBoxListSelectedItemIndex, typeCFIndex, sizeof(selection), &selection);
		status = SendEventToEventTarget(event, HIViewGetEventTarget(field->view));
		ReleaseEvent(event);
	}
	return status;
}

static OSStatus popup(struct TextField* field)
{
	HIRect bounds;
	HIViewGetBounds(field->view, &bounds);
	HIPoint location = CGPointMake(bounds.origin.x, CGRectGetMaxY(bounds));
	HIPointConvert(&location, kHICoordSpaceView, field->view, kHICoordSpace72DPIGlobal, NULL);
	if (!HIViewGetWindow(field->view) || location.x < INT16_MIN || location.x > INT16_MAX ||
		location.y < INT16_MIN || location.y > INT16_MAX)
		return paramErr;
	MenuRef menu = field->menu;
	OSStatus status = noErr;
	if (!field->search)
	{
		status = CreateNewMenu(0, 0, &menu);
		if (status != noErr)
			return status;
		for (CFIndex i = 0; i < CFArrayGetCount(field->items) && status == noErr; i++)
			status = AppendMenuItemTextWithCFString(menu, CFArrayGetValueAtIndex(field->items, i), 0, 0, NULL);
	}
	else if (menu)
		CFRetain(menu);
	else
		return paramErr;

	if (status == noErr)
	{
		field->activeMenu = menu;
		UInt32 selected = PopUpMenuSelect(menu, location.y, location.x, 0);
		field->activeMenu = NULL;
		MenuItemIndex index = (MenuItemIndex) selected;
		if (index && !field->search)
		{
			CFStringRef picked = NULL;
			if (CopyMenuItemTextAsCFString(menu, index, &picked) == noErr && picked)
			{
				HIViewSetText(field->edit, picked);
				CFRelease(picked);
				fieldEvent(field, kEventComboBoxListItemSelected, index - 1);
			}
		}
		else if (index && field->search)
		{
			MenuCommand command;
			if (GetMenuItemCommandID(menu, index, &command) == noErr)
				hiSendCommand(field->view, command, false);
		}
	}
	CFRelease(menu);
	return status;
}

static void popupLater(EventLoopTimerRef timer, void* context)
{
	struct TextField* field = context;
	HIViewRef view = (HIViewRef) CFRetain(field->view);
	field->popupTimer = NULL;
	RemoveEventLoopTimer(timer);
	popup(field);
	field->listVisible = false;
	CFRelease(view);
}

static OSStatus keyEvent(EventHandlerCallRef call, EventRef event, void* context)
{
	struct TextField* field = context;
	WindowRef window = HIViewGetWindow(field->view);
	ControlRef focus = NULL;
	if (!window || GetKeyboardFocus(window, &focus) != noErr || focus != field->edit)
		return eventNotHandledErr;
	char character;
	if (GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, 1, NULL, &character) != noErr)
		return eventNotHandledErr;
	UInt32 modifiers = 0;
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	if (modifiers & cmdKey)
		return eventNotHandledErr;
	if (character == '\r' || character == '\n')
	{
		if (field->search)
			fieldEvent(field, kEventSearchFieldSearchClicked, 0);
		else
			HIComboBoxSetListVisible(field->view, false);
		return noErr;
	}
	if (!field->search && character == 0x1f)
		return HIComboBoxSetListVisible(field->view, true);
	if (((unsigned char) character < 32 && character != '\b') || character == '\t')
		return eventNotHandledErr;
	CFStringRef old = HIViewCopyText(field->edit);
	CFMutableStringRef text = old ? CFStringCreateMutableCopy(NULL, 0, old) : CFStringCreateMutable(NULL, 0);
	if (old)
		CFRelease(old);
	if (!text)
		return memFullErr;

	ControlEditTextSelectionRec selection = { 0, 0 };
	GetControlData(field->edit, kControlEntireControl, kControlEditTextSelectionTag,
		sizeof(selection), &selection, NULL);
	CFIndex length = CFStringGetLength(text);
	CFIndex start = selection.selStart >= 0 && selection.selStart <= length ? selection.selStart : length;
	CFIndex end = selection.selEnd >= start && selection.selEnd <= length ? selection.selEnd : start;
	if (character == '\b' || character == 0x7f)
	{
		if (start == end && start)
			start = CFStringGetRangeOfComposedCharactersAtIndex(text, start - 1).location;
		CFStringDelete(text, CFRangeMake(start, end - start));
	}
	else
	{
		CFStringRef inserted = CFStringCreateWithBytes(NULL, (const UInt8*) &character, 1, kCFStringEncodingMacRoman, false);
		if (inserted)
		{
			CFStringReplace(text, CFRangeMake(start, end - start), inserted);
			start += CFStringGetLength(inserted);
			CFRelease(inserted);
		}
	}
	CFIndex caret = start, completion = start;
	CFStringRef best = text;
	if (!field->search && character != '\b' && character != 0x7f &&
		(field->attributes & kHIComboBoxAutoCompletionAttribute) && start == CFStringGetLength(text))
	{
		for (CFIndex i = 0; i < CFArrayGetCount(field->items); i++)
		{
			CFStringRef candidate = CFArrayGetValueAtIndex(field->items, i);
			if (CFStringHasPrefix(candidate, text))
			{
				best = candidate;
				completion = CFStringGetLength(candidate);
				break;
			}
		}
	}
	OSStatus status = HIViewSetText(field->edit, best);
	if (status == noErr && completion <= INT16_MAX)
	{
		selection.selStart = caret;
		selection.selEnd = completion;
		SetControlData(field->edit, kControlEntireControl, kControlEditTextSelectionTag, sizeof(selection), &selection);
	}
	if (status == noErr && !field->search && (field->attributes & kHIComboBoxAutoDisclosureAttribute) &&
		!field->listVisible && completion > caret)
		HIComboBoxSetListVisible(field->view, true);
	CFRelease(text);
	HIViewSetNeedsDisplay(field->view, true);
	return status;
}

static OSStatus drawField(struct TextField* field, EventRef event)
{
	CGContextRef context;
	if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
		sizeof(context), NULL, &context) != noErr || !context)
		return eventNotHandledErr;
	HIRect bounds;
	HIViewGetBounds(field->view, &bounds);
	const bool enabled = IsControlEnabled(field->view);
	CGContextSetGrayFillColor(context, enabled ? 1 : 0.96, 1);
	CGContextFillRect(context, bounds);
	CGContextSetGrayStrokeColor(context, enabled ? 0.4 : 0.75, 1);
	CGContextStrokeRectWithWidth(context, CGRectInset(bounds, 0.5, 0.5), 1);
	CGFloat cy = CGRectGetMidY(bounds), right = CGRectGetMaxX(bounds) - 9, left = bounds.origin.x + 8;
	CGContextSetGrayStrokeColor(context, enabled ? 0.3 : 0.68, 1);
	if (!field->search)
	{
		CGContextMoveToPoint(context, right - 4, cy - 2);
		CGContextAddLineToPoint(context, right, cy + 2);
		CGContextAddLineToPoint(context, right + 4, cy - 2);
		CGContextStrokePath(context);
	}
	else
	{
		if (field->menu || (field->attributes & kHISearchFieldAttributesSearchIcon))
		{
			CGContextStrokeEllipseInRect(context, CGRectMake(left - 4, cy - 5, 7, 7));
			CGContextMoveToPoint(context, left + 2, cy + 1);
			CGContextAddLineToPoint(context, left + 5, cy + 4);
			CGContextStrokePath(context);
		}
		if (field->attributes & kHISearchFieldAttributesCancel)
		{
			CGContextMoveToPoint(context, right - 3, cy - 3);
			CGContextAddLineToPoint(context, right + 3, cy + 3);
			CGContextMoveToPoint(context, right + 3, cy - 3);
			CGContextAddLineToPoint(context, right - 3, cy + 3);
			CGContextStrokePath(context);
		}
	}
	return noErr;
}

static OSStatus editEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct TextField* field = data;
	OSStatus status = CallNextEventHandler(call, event);
	if (status != noErr || !field->description)
		return status;
	CFStringRef text = HIViewCopyText(field->edit);
	bool empty = !text || !CFStringGetLength(text);
	if (text)
		CFRelease(text);
	CGContextRef context;
	if (!empty || GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
		sizeof(context), NULL, &context) != noErr)
		return status;
	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSmallSystem, 0, NULL);
	if (!font)
		return status;
	const void* keys[] = { kCTFontAttributeName, kCTForegroundColorFromContextAttributeName };
	const void* values[] = { font, kCFBooleanTrue };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef textRun = attributes ? CFAttributedStringCreate(NULL, field->description, attributes) : NULL;
	CTLineRef line = textRun ? CTLineCreateWithAttributedString(textRun) : NULL;
	if (line)
	{
		HIRect bounds;
		HIViewGetBounds(field->edit, &bounds);
		CGContextSetGrayFillColor(context, IsControlEnabled(field->view) ? 0.5 : 0.68, 1);
		CGContextSetTextMatrix(context, CGAffineTransformMakeScale(1, -1));
		CGContextSetTextPosition(context, bounds.origin.x + 4, CGRectGetMidY(bounds) + 4);
		CTLineDraw(line, context);
		CFRelease(line);
	}
	if (textRun)
		CFRelease(textRun);
	if (attributes)
		CFRelease(attributes);
	CFRelease(font);
	return status;
}

static OSStatus handleFieldEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct TextField* field = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject && kind == kEventHIObjectDestruct)
	{
		if (field->keyboard)
			RemoveEventHandler(field->keyboard);
		if (field->popupTimer)
			RemoveEventLoopTimer(field->popupTimer);
		if (field->items)
			CFRelease(field->items);
		if (field->menu)
			CFRelease(field->menu);
		if (field->description)
			CFRelease(field->description);
		free(field);
		return noErr;
	}
	switch (kind)
	{
		case kEventControlBoundsChanged:
			layoutField(field);
			break;
		case kEventControlOwningWindowChanged:
		{
			const EventTypeSpec events[] = { { kEventClassKeyboard, kEventRawKeyDown },
				{ kEventClassKeyboard, kEventRawKeyRepeat } };
			if (field->keyboard)
			{
				RemoveEventHandler(field->keyboard);
				field->keyboard = NULL;
			}
			WindowRef window = HIViewGetWindow(field->view);
			if (window)
				InstallWindowEventHandler(window, keyEvent, GetEventTypeCount(events), events, field, &field->keyboard);
			break;
		}
		case kEventControlDraw:
			return drawField(field, event);
		case kEventControlEnabledStateChanged:
			// the text of a disabled field is dimmed and takes no caret or typing
			HIViewSetEnabled(field->edit, IsControlEnabled(field->view));
			if (!IsControlEnabled(field->view) && HIViewSubtreeContainsFocus(field->view))
				ClearKeyboardFocus(HIViewGetWindow(field->view));
			return eventNotHandledErr;
		case kEventControlHitTest:
		case kEventControlTrack:
		{
			HIPoint location;
			HIRect bounds;
			if (hiGetPoint(event, &location) != noErr)
				return eventNotHandledErr;
			HIViewGetBounds(field->view, &bounds);
			ControlPartCode part = 0;
			if (CGRectContainsPoint(bounds, location))
			{
				if (!field->search)
					part = kHIComboBoxDisclosurePart;
				else if ((field->attributes & kHISearchFieldAttributesCancel) && location.x >= CGRectGetMaxX(bounds) - 18)
					part = kControlSearchFieldCancelPart;
				else if (field->menu || (field->attributes & kHISearchFieldAttributesSearchIcon))
					part = kControlSearchFieldMenuPart;
			}
			return hiSetPart(event, part);
		}
		case kEventControlHit:
		{
			ControlPartCode part;
			if (GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL,
				sizeof(part), NULL, &part) != noErr)
				return eventNotHandledErr;
			if (!field->search)
				return HIComboBoxSetListVisible(field->view, !field->listVisible);
			if (part == kControlSearchFieldCancelPart)
			{
				HIViewSetText(field->edit, CFSTR(""));
				fieldEvent(field, kEventSearchFieldCancelClicked, 0);
				return noErr;
			}
			if (field->menu)
			{
				HIViewRef view = (HIViewRef) CFRetain(field->view);
				OSStatus status = popup(field);
				CFRelease(view);
				return status;
			}
			fieldEvent(field, kEventSearchFieldSearchClicked, 0);
			return noErr;
		}
	}
	return eventNotHandledErr;
}

static OSStatus constructField(EventHandlerCallRef call, EventRef event, void* data, bool search)
{
	if (GetEventClass(event) == kEventClassHIObject && GetEventKind(event) == kEventHIObjectConstruct)
	{
		void* storage;
		HIViewRef view;
		OSStatus status = hiConstructStorage(event, sizeof(struct TextField), &storage, &view);
		if (status == noErr)
		{
			struct TextField* field = storage;
			field->view = view;
			field->search = search;
		}
		return status;
	}
	return handleFieldEvent(call, event, data);
}

static OSStatus comboEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	return constructField(call, event, data, false);
}

static OSStatus searchEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	return constructField(call, event, data, true);
}

static pthread_once_t registrationOnce = PTHREAD_ONCE_INIT;
static OSStatus comboStatus, searchStatus;

static void registerFields(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct },
		{ kEventClassControl, kEventControlBoundsChanged }, { kEventClassControl, kEventControlOwningWindowChanged },
		{ kEventClassControl, kEventControlDraw }, { kEventClassControl, kEventControlHitTest },
		{ kEventClassControl, kEventControlTrack }, { kEventClassControl, kEventControlHit },
		{ kEventClassControl, kEventControlEnabledStateChanged },
	};
	comboStatus = HIObjectRegisterSubclass(kHIComboBoxClassID, kHIViewClassID, 0, comboEvent,
		GetEventTypeCount(events), events, NULL, NULL);
	searchStatus = HIObjectRegisterSubclass(kHISearchFieldClassID, kHIViewClassID, 0, searchEvent,
		GetEventTypeCount(events), events, NULL, NULL);
}

static OSStatus createField(const HIRect* bounds, CFStringRef text, const ControlFontStyleRec* style,
	OptionBits attributes, bool search, HIViewRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (!bounds || (text && !validText(text)) || (attributes & ~(search ? searchAttributes : comboAttributes)))
		return paramErr;
	pthread_once(&registrationOnce, registerFields);
	OSStatus status = search ? searchStatus : comboStatus;
	if (status != noErr)
		return status;
	HIViewRef view;
	status = hiCreateView(search ? kHISearchFieldClassID : kHIComboBoxClassID,
		search ? kControlKindHISearchField : kControlKindHIComboBox, NULL, &view);
	if (status != noErr)
		return status;
	struct TextField* field = fieldOf(view, search);
	field->attributes = attributes;
	Rect rect = { 0, 0, 0, 0 };
	status = CreateEditUnicodeTextControl(NULL, &rect, text, false, style, &field->edit);
	if (status == noErr)
	{
		status = HIViewAddSubview(view, field->edit);
		if (status != noErr)
			DisposeControl(field->edit);
	}
	if (status == noErr)
	{
		_HIControlSetTextOwner(view, &textOwner, field);
		if (search)
		{
			const EventTypeSpec draw = { kEventClassControl, kEventControlDraw };
			status = InstallControlEventHandler(field->edit, editEvent, 1, &draw, field, NULL);
		}
		else
		{
			field->items = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
			if (!field->items)
				status = memFullErr;
		}
	}
	if (status == noErr)
		status = HIViewSetFrame(view, bounds);
	if (status != noErr)
		CFRelease(view);
	else
		*result = view;
	return status;
}

static CFComparisonResult compareStrings(const void* a, const void* b, void* context)
{
	return CFStringCompare(a, b, kCFCompareLocalized);
}

static CFIndex insertItem(struct TextField* field, CFIndex index, CFStringRef text)
{
	if (field->attributes & kHIComboBoxAutoSortAttribute)
		index = CFArrayBSearchValues(field->items, CFRangeMake(0, CFArrayGetCount(field->items)), text, compareStrings, NULL);
	CFArrayInsertValueAtIndex(field->items, index, text);
	return index;
}

OSStatus HIComboBoxCreate(const HIRect* bounds, CFStringRef text, const ControlFontStyleRec* style,
	CFArrayRef list, OptionBits attributes, HIViewRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (list && (CFGetTypeID(list) != CFArrayGetTypeID() || CFArrayGetCount(list) > UINT16_MAX))
		return paramErr;
	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		if (!validText(CFArrayGetValueAtIndex(list, i)))
			return paramErr;
	}
	OSStatus status = createField(bounds, text, style, attributes, false, result);
	if (status == noErr && list)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(list) && status == noErr; i++)
			status = HIComboBoxAppendTextItem(*result, CFArrayGetValueAtIndex(list, i), NULL);
		if (status != noErr)
		{
			CFRelease(*result);
			*result = NULL;
		}
	}
	return status;
}

ItemCount HIComboBoxGetItemCount(HIViewRef view)
{
	struct TextField* field = fieldOf(view, false);
	return field ? CFArrayGetCount(field->items) : 0;
}

static OSStatus addItem(struct TextField* field, CFIndex index, CFStringRef text, CFIndex* outIndex)
{
	if (!field || !validText(text) || index < 0 || index > CFArrayGetCount(field->items) ||
		CFArrayGetCount(field->items) == UINT16_MAX)
		return paramErr;
	CFStringRef copy = CFStringCreateCopy(NULL, text);
	if (!copy)
		return memFullErr;
	index = insertItem(field, index, copy);
	CFRelease(copy);
	if (outIndex)
		*outIndex = index;
	return noErr;
}

OSStatus HIComboBoxInsertTextItemAtIndex(HIViewRef view, CFIndex index, CFStringRef text)
{
	return addItem(fieldOf(view, false), index, text, NULL);
}

OSStatus HIComboBoxAppendTextItem(HIViewRef view, CFStringRef text, CFIndex* outIndex)
{
	struct TextField* field = fieldOf(view, false);
	return field ? addItem(field, CFArrayGetCount(field->items), text, outIndex) : paramErr;
}

OSStatus HIComboBoxCopyTextItemAtIndex(HIViewRef view, CFIndex index, CFStringRef* result)
{
	struct TextField* field = fieldOf(view, false);
	if (!field || !result || index < 0 || index >= CFArrayGetCount(field->items))
		return paramErr;
	*result = CFRetain(CFArrayGetValueAtIndex(field->items, index));
	return noErr;
}

OSStatus HIComboBoxRemoveItemAtIndex(HIViewRef view, CFIndex index)
{
	struct TextField* field = fieldOf(view, false);
	if (!field || index < 0 || index >= CFArrayGetCount(field->items))
		return paramErr;
	CFArrayRemoveValueAtIndex(field->items, index);
	return noErr;
}

OSStatus HIComboBoxChangeAttributes(HIViewRef view, OptionBits set, OptionBits clear)
{
	struct TextField* field = fieldOf(view, false);
	if (!field || ((set | clear) & ~comboAttributes))
		return paramErr;
	field->attributes = (field->attributes | set) & ~clear;
	if (field->attributes & kHIComboBoxAutoSortAttribute)
		CFArraySortValues(field->items, CFRangeMake(0, CFArrayGetCount(field->items)), compareStrings, NULL);
	return noErr;
}

OSStatus HIComboBoxGetAttributes(HIViewRef view, OptionBits* attributes)
{
	struct TextField* field = fieldOf(view, false);
	if (!field || !attributes)
		return paramErr;
	*attributes = field->attributes;
	return noErr;
}

Boolean HIComboBoxIsListVisible(HIViewRef view)
{
	struct TextField* field = fieldOf(view, false);
	return field && field->listVisible;
}

OSStatus HIComboBoxSetListVisible(HIViewRef view, Boolean visible)
{
	struct TextField* field = fieldOf(view, false);
	if (!field)
		return paramErr;
	if (field->listVisible == !!visible)
		return noErr;
	if (visible)
	{
		if (!HIViewGetWindow(view))
			return paramErr;
		OSStatus status = InstallEventLoopTimer(GetCurrentEventLoop(), 0, 0, popupLater, field, &field->popupTimer);
		if (status != noErr)
			return status;
	}
	else if (field->popupTimer)
	{
		RemoveEventLoopTimer(field->popupTimer);
		field->popupTimer = NULL;
	}
	else if (field->activeMenu)
		CancelMenuTracking(field->activeMenu, true, kHIMenuDismissedByCancelMenuTracking);
	field->listVisible = visible;
	return noErr;
}

OSStatus HISearchFieldCreate(const HIRect* bounds, OptionBits attributes, MenuRef menu, CFStringRef description, HIViewRef* result)
{
	OSStatus status = createField(bounds, NULL, NULL, attributes, true, result);
	if (status == noErr)
		status = HISearchFieldSetSearchMenu(*result, menu);
	if (status == noErr)
		status = HISearchFieldSetDescriptiveText(*result, description);
	if (status != noErr && result && *result)
	{
		CFRelease(*result);
		*result = NULL;
	}
	return status;
}

OSStatus HISearchFieldSetSearchMenu(HIViewRef view, MenuRef menu)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || (menu && !_HIIsMenu(menu)))
		return paramErr;
	if (menu)
		CFRetain(menu);
	if (field->menu)
		CFRelease(field->menu);
	field->menu = menu;
	layoutField(field);
	return HIViewSetNeedsDisplay(view, true);
}

OSStatus HISearchFieldGetSearchMenu(HIViewRef view, MenuRef* menu)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || !menu)
		return paramErr;
	*menu = field->menu;
	return noErr;
}

OSStatus HISearchFieldChangeAttributes(HIViewRef view, OptionBits set, OptionBits clear)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || ((set | clear) & ~searchAttributes))
		return paramErr;
	field->attributes = (field->attributes | set) & ~clear;
	layoutField(field);
	return HIViewSetNeedsDisplay(view, true);
}

OSStatus HISearchFieldGetAttributes(HIViewRef view, OptionBits* attributes)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || !attributes)
		return paramErr;
	*attributes = field->attributes;
	return noErr;
}

OSStatus HISearchFieldSetDescriptiveText(HIViewRef view, CFStringRef description)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || (description && !validText(description)))
		return paramErr;
	CFStringRef copy = description ? CFStringCreateCopy(NULL, description) : NULL;
	if (description && !copy)
		return memFullErr;
	if (field->description)
		CFRelease(field->description);
	field->description = copy;
	return HIViewSetNeedsDisplay(field->edit, true);
}

OSStatus HISearchFieldCopyDescriptiveText(HIViewRef view, CFStringRef* description)
{
	struct TextField* field = fieldOf(view, true);
	if (!field || !description)
		return paramErr;
	*description = field->description ? CFRetain(field->description) : NULL;
	return noErr;
}
#endif
