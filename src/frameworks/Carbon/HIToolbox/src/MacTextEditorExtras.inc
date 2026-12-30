/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

static ItemCount actionTypeCount(Object* o, CFStringRef name)
{
	CFNumberRef count = CFDictionaryGetValue(o->actions, name);
	SInt64 value = 0;
	if (count)
		CFNumberGetValue(count, kCFNumberSInt64Type, &value);
	return value;
}

static void recordAction(Object* o, TXNActionKey action, CFStringRef name)
{
	// GUESS: count actual edits independently of the undo stack and its coalescing.
	ItemCount* count = (action >= kTXNChangeFontAction && action <= kTXNAlignRightAction) ||
		action == kTXNFontFeatureAction || action == kTXNFontVariationAction ? &o->styleActions : &o->textActions;
	if (*count < UINT_MAX)
		(*count)++;
	if (!name)
		name = o->actionGroupName ? o->actionGroupName : actionName(action);
	SInt64 value = (SInt64) actionTypeCount(o, name) + 1;
	if (value > UINT_MAX)
		return;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
	if (number)
	{
		CFDictionarySetValue(o->actions, name, number);
		CFRelease(number);
	}
}

OSStatus TXNGetCountForActionType(TXNObject iTXNObject, CFStringRef iActionTypeName, ItemCount* oCount)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !oCount || !iActionTypeName || CFGetTypeID(iActionTypeName) != CFStringGetTypeID())
		return paramErr;
	*oCount = actionTypeCount(o, iActionTypeName);
	return noErr;
}

OSStatus TXNClearCountForActionType(TXNObject iTXNObject, CFStringRef iActionTypeName)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !iActionTypeName || CFGetTypeID(iActionTypeName) != CFStringGetTypeID())
		return paramErr;
	CFDictionaryRemoveValue(o->actions, iActionTypeName);
	return noErr;
}

OSStatus TXNGetActionChangeCount(TXNObject iTXNObject, TXNCountOptions iOptions, ItemCount* oCount)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !oCount || !iOptions || (iOptions & ~kTXNAllCountMask))
		return paramErr;
	UInt64 count = (iOptions & kTXNTextInputCountMask ? o->textActions : 0) +
		(UInt64) (iOptions & kTXNRunCountMask ? o->styleActions : 0);
	*oCount = count > UINT_MAX ? UINT_MAX : count;
	return noErr;
}

OSStatus TXNClearActionChangeCount(TXNObject iTXNObject, TXNCountOptions iOptions)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !iOptions || (iOptions & ~kTXNAllCountMask))
		return paramErr;
	if (iOptions & kTXNTextInputCountMask)
		o->textActions = 0;
	if (iOptions & kTXNRunCountMask)
		o->styleActions = 0;
	return noErr;
}

static OSErr dragTextFlavor(DragRef drag, DragItemRef item, FlavorType* type, Size* size)
{
	static const FlavorType flavors[] = { kTXNUnicodeTextData, kTXNTextData };
	for (unsigned i = 0; i < sizeof(flavors) / sizeof(*flavors); i++)
	{
		OSErr status = GetFlavorDataSize(drag, item, flavors[i], size);
		if (status == noErr)
		{
			*type = flavors[i];
			return noErr;
		}
		if (status == badDragRefErr)
			return status;
	}
	return dragNotAcceptedErr;
}

static OSErr dragTextOffset(Object* o, WindowRef window, DragRef drag, CFIndex* offset)
{
	Point mouse;
	OSErr status = GetDragMouse(drag, &mouse, NULL);
	if (status != noErr)
		return status;
	HIPoint location = CGPointMake(mouse.h, mouse.v);
	if (o->view)
		HIPointConvert(&location, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceView, o->view);
	else
		HIPointConvert(&location, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceWindow, window);
	if (status != noErr)
		return status;
	Rect view;
	viewRect(o, &view);
	if (!CGRectContainsPoint(CGRectMake(view.left, view.top, view.right - view.left, view.bottom - view.top), location))
		return dragNotAcceptedErr;
	*offset = offsetAt(o, location.x, location.y);
	return noErr;
}

OSErr TXNDragTracker(TXNObject iTXNObject, TXNFrameID iTXNFrameID, DragTrackingMessage iMessage,
	WindowRef iWindow, DragReference iDragReference, Boolean iDifferentObjectSameWindow)
{
	Object* o = objectOf(iTXNObject);
	if (!o || iTXNFrameID != 1 || !IsValidWindowPtr(iWindow) || o->window != iWindow)
		return paramErr;
	if (!iDragReference)
		return badDragRefErr;
	if (iMessage == kDragTrackingLeaveHandler || iMessage == kDragTrackingLeaveWindow)
	{
		if (o->dropDrag == iDragReference)
		{
			o->dropDrag = NULL;
			redraw(o);
		}
		return noErr;
	}
	if (iMessage < kDragTrackingEnterHandler || iMessage > kDragTrackingInWindow)
		return paramErr;
	if (o->readOnly || o->noUserIO || o->noDragAndDrop)
		return dragNotAcceptedErr;
	UInt16 count;
	OSErr status = CountDragItems(iDragReference, &count);
	if (status != noErr || iMessage == kDragTrackingEnterHandler)
		return status;
	bool accepts = false;
	for (unsigned i = 1; i <= count && !accepts; i++)
	{
		DragItemRef item;
		FlavorType type;
		Size size;
		if (GetDragItemReferenceNumber(iDragReference, i, &item) == noErr &&
			dragTextFlavor(iDragReference, item, &type, &size) == noErr)
			accepts = true;
	}
	if (!accepts)
		return dragNotAcceptedErr;
	CFIndex offset;
	status = dragTextOffset(o, iWindow, iDragReference, &offset);
	if (status == noErr)
	{
		o->dropDrag = iDragReference;
		o->dropOffset = offset;
	}
	else if (o->dropDrag == iDragReference)
		o->dropDrag = NULL;
	redraw(o);
	return status;
}

OSErr TXNDragReceiver(TXNObject iTXNObject, TXNFrameID iTXNFrameID, WindowRef iWindow,
	DragReference iDragReference, Boolean iDifferentObjectSameWindow)
{
	Object* o = objectOf(iTXNObject);
	if (!o || iTXNFrameID != 1 || !IsValidWindowPtr(iWindow) || o->window != iWindow)
		return paramErr;
	if (!iDragReference)
		return badDragRefErr;
	if (o->readOnly || o->noUserIO || o->noDragAndDrop)
		return dragNotAcceptedErr;
	o->dropDrag = NULL;
	CFIndex offset;
	OSErr status = dragTextOffset(o, iWindow, iDragReference, &offset);
	if (status != noErr)
	{
		redraw(o);
		return status;
	}
	UInt16 count;
	status = CountDragItems(iDragReference, &count);
	if (status != noErr)
		return status;
	CFMutableStringRef text = CFStringCreateMutable(NULL, 0);
	if (!text)
		return memFullErr;
	bool found = false;
	for (unsigned i = 1; i <= count && status == noErr; i++)
	{
		DragItemRef item;
		status = GetDragItemReferenceNumber(iDragReference, i, &item);
		if (status != noErr)
			break;
		Size size;
		FlavorType type;
		OSErr flavor = dragTextFlavor(iDragReference, item, &type, &size);
		if (flavor == dragNotAcceptedErr)
			continue;
		if (flavor != noErr || size < 0)
		{
			status = flavor != noErr ? flavor : paramErr;
			break;
		}
		void* bytes = malloc(size ? size : 1);
		if (!bytes)
		{
			status = memFullErr;
			break;
		}
		status = GetFlavorData(iDragReference, item, type, bytes, &size, 0);
		CFStringRef string = status == noErr && size >= 0 ? copyDecoded(bytes, size, type) : NULL;
		free(bytes);
		if (string)
		{
			CFStringAppend(text, string);
			CFRelease(string);
			found = true;
		}
		else if (status == noErr)
			status = paramErr;
	}
	if (status == noErr && !objectOf(iTXNObject))
		status = paramErr;
	if (status == noErr && found)
	{
		DragActions action = 0;
		DragAttributes attrs = 0;
		GetDragDropAction(iDragReference, &action);
		GetDragAttributes(iDragReference, &attrs);
		bool move = !iDifferentObjectSameWindow && (attrs & kDragInsideSenderWindow) &&
			(action & kDragActionMove) && o->selStart != o->selEnd;
		if (move)
		{
			CFIndex start = o->selStart, end = o->selEnd;
			if (offset >= start && offset <= end)
				status = dragNotAcceptedErr;
			else
			{
				willChange(o, kTXNMoveAction);
				recordAction(o, kTXNMoveAction, NULL);
				replaceText(o, start, end, CFSTR(""), NULL);
				if (offset > end)
					offset -= end - start;
				replaceText(o, offset, offset, text, NULL);
				setSelection(o, offset, offset + CFStringGetLength(text));
				scrollToOffset(o, o->selEnd);
			}
		}
		else
		{
			setSelection(o, offset, offset);
			editSelection(o, text, kTXNDropAction);
		}
	}
	CFRelease(text);
	if (objectOf(iTXNObject))
		redraw(o);
	return status == noErr && !found ? dragNotAcceptedErr : status;
}

static void updateSpelling(Object* o)
{
	o->checkSpelling = false;
	if (o->spelling)
		CFRelease(o->spelling);
	o->spelling = NULL;
	if (o->echo)
		return;
	CFStringRef text = CFAttributedStringGetString(o->text);
	CFArrayRef ranges = _HIMLTECopyMisspelledRanges(text);
	if (!ranges)
		return;
	CFMutableArrayRef checked = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (checked)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(ranges); i++)
		{
			AXValueRef value = CFArrayGetValueAtIndex(ranges, i);
			CFRange range;
			if (!AXValueGetValue(value, kAXValueCFRangeType, &range))
				continue;
			CFStringRef word = CFStringCreateWithSubstring(NULL, text, range);
			if (!word || !o->ignoredSpelling || !CFSetContainsValue(o->ignoredSpelling, word))
				CFArrayAppendValue(checked, value);
			if (word)
				CFRelease(word);
		}
		o->spelling = checked;
	}
	CFRelease(ranges);
}

OSStatus TXNSetSpellCheckAsYouType(TXNObject iTXNObject, Boolean iActivate)
{
	Object* o = objectOf(iTXNObject);
	if (!o)
		return paramErr;
	if (iActivate && !_HIMLTESpellCheckingAvailable())
		return unimpErr; // No Foundation spelling engine is installed for the user's language.
	o->liveSpelling = iActivate;
	o->checkSpelling = iActivate;
	if (!iActivate && o->spelling)
	{
		CFRelease(o->spelling);
		o->spelling = NULL;
	}
	redraw(o);
	return noErr;
}

Boolean TXNGetSpellCheckAsYouType(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);
	return o && o->liveSpelling;
}

// The print dialogs are in Print.framework, which lies above this one (it draws them with HIToolbox): it is
// loaded when a dialog is asked for, not linked.
static void* printDialog(const char* name)
{
	void* print = dlopen("/System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/Print.framework/Versions/A/Print",
		RTLD_LAZY);
	return print ? dlsym(print, name) : NULL;
}

static OSStatus openTextPrintSession(Object* o)
{
	if (o->printSession)
		return noErr;
	PMPrintSession session = NULL;
	PMPageFormat format = NULL;
	PMPrintSettings settings = NULL;
	OSStatus status = PMCreateSession(&session);
	if (status == noErr)
		status = PMCreatePageFormat(&format);
	if (status == noErr)
		status = PMSessionDefaultPageFormat(session, format);
	if (status == noErr)
		status = PMCreatePrintSettings(&settings);
	if (status == noErr)
		status = PMSessionDefaultPrintSettings(session, settings);
	if (status == noErr)
	{
		o->printSession = session;
		o->pageFormat = format;
		o->printSettings = settings;
	}
	else
	{
		if (settings)
			PMRelease(settings);
		if (format)
			PMRelease(format);
		if (session)
			PMRelease(session);
	}
	return status;
}

OSStatus TXNPageSetup(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);
	if (!o)
		return paramErr;
	OSStatus status = openTextPrintSession(o);
	if (status != noErr)
		return status;
	PMPrintSession session = o->printSession;
	PMPageFormat format = o->pageFormat;
	PMRetain(session);
	PMRetain(format);
	Boolean accepted = false;
	__typeof__(PMSessionPageSetupDialog)* dialog = printDialog("PMSessionPageSetupDialog");
	status = dialog ? dialog(session, format, &accepted) : unimpErr;
	PMRelease(format);
	PMRelease(session);
	return status == noErr && !accepted ? userCanceledErr : status;
}

static CFIndex endOfPrintPage(Object* print, CFIndex line, double height)
{
	CFIndex end = line + 1;
	CGFloat top = print->lines[line].top;
	while (end < print->nLines && print->lines[end].top + print->lines[end].height - top <= height)
		end++;
	return end;
}

OSStatus TXNPrint(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);
	if (!o)
		return paramErr;
	OSStatus status = openTextPrintSession(o);
	if (status != noErr)
		return status;
	PMPrintSession session = o->printSession;
	PMPageFormat format = o->pageFormat;
	PMPrintSettings settings = o->printSettings;
	PMRetain(session);
	PMRetain(format);
	PMRetain(settings);

	Object* print = newObject(o->options & kTXNSingleLineOnlyMask);
	if (!print)
		status = memFullErr;
	else
	{
		setWholeText(print, o->text);
		print->defaultStyle = o->defaultStyle;
		print->echo = o->echo;
		print->margins = o->margins;
		print->justification = o->justification;
	}
	PMRect page;
	if (status == noErr)
		status = PMGetAdjustedPageRect(format, &page);
	double width = status == noErr ? page.right - page.left : 0;
	double height = status == noErr ? page.bottom - page.top : 0;
	if (status == noErr && (!isfinite(width) || !isfinite(height) || width < 1 || height < 1 ||
		width > SHRT_MAX || height > SHRT_MAX))
		status = paramErr;
	if (status == noErr)
	{
		print->frame = (Rect) { 0, 0, height, width };
		layout(print);
		if (!print->layoutValid)
			status = memFullErr;
	}
	UInt32 pages = 0;
	if (status == noErr)
	{
		for (CFIndex line = 0; line < print->nLines; line = endOfPrintPage(print, line, height))
			pages++;
		status = PMSetPageRange(settings, 1, pages);
	}
	Boolean accepted = false;
	if (status == noErr)
	{
		__typeof__(PMSessionPrintDialog)* dialog = printDialog("PMSessionPrintDialog");
		status = dialog ? dialog(session, settings, format, &accepted) : unimpErr;
	}
	if (status == noErr && !accepted)
		status = userCanceledErr;
	UInt32 first, last;
	if (status == noErr)
		status = PMGetFirstPage(settings, &first);
	if (status == noErr)
		status = PMGetLastPage(settings, &last);
	if (status == noErr)
		status = PMSessionBeginCGDocumentNoDialog(session, settings, format);
	if (status == noErr)
	{
		UInt32 number = 1;
		for (CFIndex line = 0; status == noErr && line < print->nLines && number <= last; number++)
		{
			CFIndex end = endOfPrintPage(print, line, height);
			if (number >= first)
			{
				status = PMSessionBeginPageNoDialog(session, format, NULL);
				if (status == noErr)
				{
					CGContextRef context;
					status = PMSessionGetCGGraphicsContext(session, &context);
					if (status == noErr)
					{
						CGContextSaveGState(context);
						CGContextTranslateCTM(context, page.left, page.bottom);
						CGContextScaleCTM(context, 1, -1);
						print->scrollY = print->lines[line].top;
						CGFloat bottom = print->lines[end - 1].top + print->lines[end - 1].height - print->scrollY;
						HIRect clip = CGRectMake(0, 0, width, fmin(height, bottom + print->margins.topMargin));
						drawText(print, context, &clip, kTXNDrawItemTextMask);
						CGContextRestoreGState(context);
					}
					OSStatus endPage = PMSessionEndPageNoDialog(session);
					if (status == noErr)
						status = endPage;
				}
			}
			line = end;
		}
		OSStatus endDocument = PMSessionEndDocumentNoDialog(session);
		if (status == noErr)
			status = endDocument;
	}
	if (print)
		TXNDeleteObject(print);
	PMRelease(settings);
	PMRelease(format);
	PMRelease(session);
	return status;
}

static OSStatus textCommand(Object* o, EventRef event, const HICommand* command)
{
	bool execute = GetEventKind(event) == kEventCommandProcess;
	bool hasSelection = o->selStart != o->selEnd;
	bool editable = !o->readOnly && !o->noUserIO;
	bool enabled = false;
	TXNCommandEventSupportOptions group = kTXNSupportEditCommandProcessing;
	switch (command->commandID)
	{
		case kHICommandUndo: enabled = editable && TXNCanUndo(o, NULL); break;
		case kHICommandRedo: enabled = editable && TXNCanRedo(o, NULL); break;
		case kHICommandCut:
		case kHICommandClear: enabled = editable && hasSelection; break;
		case kHICommandCopy: enabled = hasSelection && !o->echo; break;
		case kHICommandPaste: enabled = editable && TXNIsScrapPastable(); break;
		case kHICommandSelectAll: enabled = !o->selectionOff && lengthOf(o); break;
		case 'cksp':
		case 'aspc':
		case 'igsp':
			group = kTXNSupportSpellCheckCommandProcessing;
			enabled = !o->echo && _HIMLTESpellCheckingAvailable();
			break;
		case 'alnl':
		case 'alnc':
		case 'alnr':
			group = kTXNSupportFontCommandProcessing;
			enabled = editable;
			break;
		default:
			return eventNotHandledErr;
	}
	if (!(o->commandSupport & (execute ? group : group << 1)))
		return eventNotHandledErr;
	if (!execute)
	{
		if ((command->attributes & kHICommandFromMenu) && command->menu.menuRef)
		{
			if (enabled)
				EnableMenuItem(command->menu.menuRef, command->menu.menuItemIndex);
			else
				DisableMenuItem(command->menu.menuRef, command->menu.menuItemIndex);
			if (command->commandID == 'aspc')
				CheckMenuItem(command->menu.menuRef, command->menu.menuItemIndex, o->liveSpelling);
		}
		return noErr;
	}
	if (!enabled)
		return eventNotHandledErr;
	switch (command->commandID)
	{
		case kHICommandUndo: TXNUndo(o); return noErr;
		case kHICommandRedo: TXNRedo(o); return noErr;
		case kHICommandCut: return TXNCut(o);
		case kHICommandCopy: return TXNCopy(o);
		case kHICommandPaste: return TXNPaste(o);
		case kHICommandClear: return TXNClear(o);
		case kHICommandSelectAll: TXNSelectAll(o); return noErr;
		case 'aspc': return TXNSetSpellCheckAsYouType(o, !o->liveSpelling);
		case 'cksp':
			updateSpelling(o);
			if (o->spelling && CFArrayGetCount(o->spelling))
			{
				CFIndex count = CFArrayGetCount(o->spelling);
				for (CFIndex i = 1; i <= count; i++)
				{
					CFRange range;
					AXValueGetValue(CFArrayGetValueAtIndex(o->spelling, i % count), kAXValueCFRangeType, &range);
					if (range.location >= o->selEnd || i == count)
						return TXNSetSelection(o, range.location, range.location + range.length);
				}
			}
			return noErr;
		case 'igsp':
		{
			if (!o->ignoredSpelling)
				o->ignoredSpelling = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
			if (!o->ignoredSpelling)
				return memFullErr;
			CFStringRef word = CFStringCreateWithSubstring(NULL, CFAttributedStringGetString(o->text),
				CFRangeMake(o->selStart, o->selEnd - o->selStart));
			if (!word)
				return memFullErr;
			CFSetAddValue(o->ignoredSpelling, word);
			CFRelease(word);
			updateSpelling(o);
			redraw(o);
			return noErr;
		}
		case 'alnl':
		case 'alnc':
		case 'alnr':
		{
			TXNActionKey action = command->commandID == 'alnl' ? kTXNAlignLeftAction :
				command->commandID == 'alnc' ? kTXNAlignCenterAction : kTXNAlignRightAction;
			TXNControlTag tag = kTXNJustificationTag;
			TXNControlData data = { .uValue = action == kTXNAlignLeftAction ? kTXNFlushLeft :
				action == kTXNAlignCenterAction ? kTXNCenter : kTXNFlushRight };
			OSStatus status = TXNSetTXNObjectControls(o, false, 1, &tag, &data);
			if (status == noErr)
				recordAction(o, action, NULL);
			return status;
		}
	}
	return eventNotHandledErr;
}

static OSStatus textContextMenu(Object* o, EventRef event)
{
	MenuRef menu;
	OSStatus status = CreateNewMenu(0, 0, &menu);
	if (status != noErr)
		return status;
	const CFStringRef labels[] = { CFSTR("Cut"), CFSTR("Copy"), CFSTR("Paste"), CFSTR("Select All") };
	const UInt32 commands[] = { kHICommandCut, kHICommandCopy, kHICommandPaste, kHICommandSelectAll };
	for (unsigned i = 0; i < sizeof(labels) / sizeof(*labels) && status == noErr; i++)
		status = AppendMenuItemTextWithCFString(menu, labels[i], 0, commands[i], NULL);
	if (status == noErr)
	{
		if (o->readOnly || o->selStart == o->selEnd)
			DisableMenuItem(menu, 1);
		if (o->echo || o->selStart == o->selEnd)
			DisableMenuItem(menu, 2);
		if (o->readOnly || !TXNIsScrapPastable())
			DisableMenuItem(menu, 3);
		if (o->menuSetup)
			InvokeTXNContextualMenuSetupUPP(menu, o, o->menuSetupData, o->menuSetup);
		if (objectOf(o))
		{
			HIPoint location;
			if (hiGetPoint(event, &location) != noErr)
			{
				Point mouse;
				GetGlobalMouse(&mouse);
				location = CGPointMake(mouse.h, mouse.v);
			}
			else if (o->view)
				HIPointConvert(&location, kHICoordSpaceView, o->view, kHICoordSpace72DPIGlobal, NULL);
			long choice = PopUpMenuSelect(menu, location.y, location.x, 0);
			if (choice && objectOf(o))
			{
				HICommand command = { .attributes = kHICommandFromMenu, .menu = { menu, (UInt16) choice } };
				GetMenuItemCommandID(menu, command.menu.menuItemIndex, &command.commandID);
				EventRef commandEvent;
				if (CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, GetCurrentEventTime(), 0, &commandEvent) == noErr)
				{
					SetEventParameter(commandEvent, kEventParamDirectObject, typeHICommand, sizeof(command), &command);
					EventTargetRef target = o->eventTarget ? HIObjectGetEventTarget(o->eventTarget) : GetEventDispatcherTarget();
					SendEventToEventTarget(commandEvent, target);
					ReleaseEvent(commandEvent);
				}
			}
		}
	}
	ReleaseMenu(menu);
	return status;
}

static OSStatus textKeyEvent(Object* o, EventRef event)
{
	EventRecord legacy;
	if (!ConvertEventRefToEventRecord(event, &legacy) || legacy.modifiers & cmdKey || o->noUserIO)
		return eventNotHandledErr;
	UInt8 byte = legacy.message & charCodeMask;
	if (byte < 0x20 || byte == 0x7f)
	{
		TXNKeyDown(o, &legacy);
		return noErr;
	}
	if (o->readOnly)
		return noErr;
	ByteCount size = 0;
	GetEventParameter(event, kEventParamKeyUnicodes, typeUnicodeText, NULL, 0, &size, NULL);
	if (!size || size % sizeof(UniChar))
	{
		TXNKeyDown(o, &legacy);
		return noErr;
	}
	UniChar* chars = malloc(size);
	if (!chars)
		return memFullErr;
	OSStatus status = GetEventParameter(event, kEventParamKeyUnicodes, typeUnicodeText, NULL, size, NULL, chars);
	if (status == noErr)
	{
		CFStringRef string = CFStringCreateWithCharacters(NULL, chars, size / sizeof(*chars));
		if (string)
		{
			editSelection(o, string, kTXNTypingAction);
			CFRelease(string);
		}
		else
			status = memFullErr;
	}
	free(chars);
	return status;
}

static OSStatus textTargetHandler(EventHandlerCallRef call, EventRef event, void* data)
{
	Object* o = objectOf(data);
	if (!o)
		return eventNotHandledErr;
	switch (GetEventClass(event))
	{
		case kEventClassCommand:
		{
			HICommand command;
			if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) == noErr)
				return textCommand(o, event, &command);
			break;
		}
		case kEventClassKeyboard:
			return textKeyEvent(o, event);
		case kEventClassControl:
			return textContextMenu(o, event);
	}
	return eventNotHandledErr;
}

OSStatus TXNSetEventTarget(TXNObject iTXNObject, HIObjectRef iEventTarget)
{
	Object* o = objectOf(iTXNObject);
	if (!o || (iEventTarget && !_HIObjectIsManaged(iEventTarget)))
		return paramErr;
	if (iEventTarget == o->eventTarget)
		return noErr;
	EventHandlerRef handler = NULL;
	if (iEventTarget)
	{
		const EventTypeSpec events[] = {
			{ kEventClassCommand, kEventCommandProcess }, { kEventClassCommand, kEventCommandUpdateStatus },
			{ kEventClassControl, kEventControlContextualMenuClick },
			{ kEventClassKeyboard, kEventRawKeyDown }, { kEventClassKeyboard, kEventRawKeyRepeat },
		};
		OSStatus status = InstallEventHandler(HIObjectGetEventTarget(iEventTarget), textTargetHandler,
			GetEventTypeCount(events), events, o, &handler);
		if (status != noErr)
			return status;
		if (iEventTarget != (HIObjectRef) o->view && iEventTarget != o->accessible)
			CFRetain(iEventTarget);
	}
	if (o->targetHandler)
		RemoveEventHandler(o->targetHandler);
	if (o->eventTarget && o->eventTarget != (HIObjectRef) o->view && o->eventTarget != o->accessible)
		CFRelease(o->eventTarget);
	o->eventTarget = iEventTarget;
	o->targetHandler = handler;
	return noErr;
}

OSStatus TXNGetEventTarget(TXNObject iTXNObject, HIObjectRef* oEventTarget)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !oEventTarget)
		return paramErr;
	*oEventTarget = o->eventTarget;
	return noErr;
}

OSStatus TXNSetCommandEventSupport(TXNObject iTXNObject, TXNCommandEventSupportOptions iOptions)
{
	Object* o = objectOf(iTXNObject);
	if (!o || iOptions & ~((kTXNSupportFontCommandUpdating << 1) - 1))
		return paramErr;
	o->commandSupport = iOptions;
	return noErr;
}

OSStatus TXNGetCommandEventSupport(TXNObject iTXNObject, TXNCommandEventSupportOptions* oOptions)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !oOptions)
		return paramErr;
	*oOptions = o->commandSupport;
	return noErr;
}

OSStatus TXNSetContextualMenuSetup(TXNObject iTXNObject, TXNContextualMenuSetupUPP iMenuSetupProc, const void* iUserData)
{
	Object* o = objectOf(iTXNObject);
	if (!o)
		return paramErr;
	o->menuSetup = iMenuSetupProc;
	o->menuSetupData = (void*) iUserData;
	return noErr;
}

#define txnAccessibilityClass CFSTR("org.darlingproject.mlte.accessibility")

struct TextView {
	HIViewRef view;
	Object* object;
};

static OSStatus textAccessibilityEvent(Object* o, EventRef event)
{
	if (!o)
		return eventNotHandledErr;
	CFStringRef name;
	UInt32 kind = GetEventKind(event);
	if (kind == kEventAccessibleGetAllAttributeNames)
	{
		CFMutableArrayRef names;
		OSStatus status = GetEventParameter(event, kEventParamAccessibleAttributeNames, typeCFMutableArrayRef, NULL,
			sizeof(names), NULL, &names);
		if (status != noErr)
			return status;
		const CFStringRef attributes[] = {
			CFSTR("AXRole"), CFSTR("AXRoleDescription"), CFSTR("AXNumberOfCharacters"), CFSTR("AXEnabled"),
			CFSTR("AXValue"), CFSTR("AXSelectedText"), CFSTR("AXSelectedTextRange"),
		};
		size_t count = o->echo ? 4 : sizeof(attributes) / sizeof(*attributes);
		for (size_t i = 0; i < count; i++)
			CFArrayAppendValue(names, attributes[i]);
		return noErr;
	}
	if (GetEventParameter(event, kEventParamAccessibleAttributeName, typeCFStringRef, NULL,
		sizeof(name), NULL, &name) != noErr || !name)
		return eventNotHandledErr;
	bool range = CFEqual(name, CFSTR("AXSelectedTextRange"));
	bool text = CFEqual(name, CFSTR("AXSelectedText"));
	bool value = CFEqual(name, CFSTR("AXValue"));
	Boolean settable = !o->echo && !o->noUserIO && (range || (!o->readOnly && (text || value)));
	if (kind == kEventAccessibleIsNamedAttributeSettable)
		return SetEventParameter(event, kEventParamAccessibleAttributeSettable, typeBoolean, sizeof(settable), &settable);
	if (kind == kEventAccessibleSetNamedAttribute)
	{
		CFTypeRef input;
		if (!settable || GetEventParameter(event, kEventParamAccessibleAttributeValue, typeCFTypeRef, NULL,
			sizeof(input), NULL, &input) != noErr || !input)
			return eventNotHandledErr;
		if (range)
		{
			CFRange selected;
			if (CFGetTypeID(input) != AXValueGetTypeID() || !AXValueGetValue(input, kAXValueCFRangeType, &selected) ||
				selected.location < 0 || selected.length < 0 || selected.location > lengthOf(o) ||
				selected.length > lengthOf(o) - selected.location)
				return paramErr;
			return TXNSetSelection(o, selected.location, selected.location + selected.length);
		}
		if (CFGetTypeID(input) != CFStringGetTypeID())
			return paramErr;
		if (value)
			setSelection(o, 0, lengthOf(o));
		editSelection(o, input, kTXNTypingAction);
		return noErr;
	}
	if (kind != kEventAccessibleGetNamedAttribute)
		return eventNotHandledErr;
	CFTypeRef output = NULL;
	CFIndex length = lengthOf(o);
	if (CFEqual(name, CFSTR("AXRole")))
		output = CFRetain((o->options & kTXNSingleLineOnlyMask) ? CFSTR("AXTextField") : CFSTR("AXTextArea"));
	else if (CFEqual(name, CFSTR("AXRoleDescription")))
		output = HICopyAccessibilityRoleDescription((o->options & kTXNSingleLineOnlyMask) ? CFSTR("AXTextField") : CFSTR("AXTextArea"), NULL);
	else if (CFEqual(name, CFSTR("AXNumberOfCharacters")))
		output = CFNumberCreate(NULL, kCFNumberCFIndexType, &length);
	else if (CFEqual(name, CFSTR("AXEnabled")))
		output = CFRetain(o->noUserIO ? kCFBooleanFalse : kCFBooleanTrue);
	else if (!o->echo && range)
	{
		CFRange selected = CFRangeMake(o->selStart, o->selEnd - o->selStart);
		output = AXValueCreate(kAXValueCFRangeType, &selected);
	}
	else if (!o->echo && (text || value))
	{
		CFStringRef contents = CFAttributedStringGetString(o->text);
		output = text ? CFStringCreateWithSubstring(NULL, contents, CFRangeMake(o->selStart, o->selEnd - o->selStart)) :
			CFStringCreateCopy(NULL, contents);
	}
	if (!output)
		return eventNotHandledErr;
	OSStatus status = _HISetEventCFParameter(event, kEventParamAccessibleAttributeValue, typeCFTypeRef, output);
	CFRelease(output);
	return status;
}

static OSStatus textViewHandler(EventHandlerCallRef call, EventRef event, void* data)
{
	struct TextView* view = data;
	UInt32 kind = GetEventKind(event);
	switch (GetEventClass(event))
	{
		case kEventClassHIObject:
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
				if (view->object)
					TXNDeleteObject(view->object);
				free(view);
				return noErr;
			}
			break;
		case kEventClassAccessibility:
			return textAccessibilityEvent(objectOf(view->object), event);
		case kEventClassControl:
		{
			Object* o = objectOf(view->object);
			if (!o)
				return eventNotHandledErr;
			switch (kind)
			{
				case kEventControlDraw:
				{
					CGContextRef context;
					if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
						sizeof(context), NULL, &context) != noErr)
						return eventNotHandledErr;
					if (o->checkSpelling)
						updateSpelling(o);
					drawText(o, context, NULL, kTXNDrawItemAllMask);
					return noErr;
				}
				case kEventControlBoundsChanged:
				{
					HIRect bounds;
					HIViewGetBounds(view->view, &bounds);
					Rect frame = rectOfHIRect(&bounds);
					setFrame(o, &frame);
					return noErr;
				}
				case kEventControlOwningWindowChanged:
					o->window = HIViewGetWindow(view->view);
					return noErr;
				case kEventControlEnabledStateChanged:
					// no caret and no typing while disabled; 10.14 draws the text of a disabled view as before
					if (!IsControlEnabled(view->view) && o->focused)
					{
						if (o->window)
							ClearKeyboardFocus(o->window);
						TXNFocus(o, false);
					}
					return eventNotHandledErr;
				case kEventControlHitTest:
					return hiSetPart(event, o->noUserIO ? 0 : 1);
				case kEventControlSetFocusPart:
				case kEventControlGetFocusPart:
				{
					ControlPartCode part = o->focused ? 1 : kControlFocusNoPart;
					if (kind == kEventControlSetFocusPart)
					{
						GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL,
							sizeof(part), NULL, &part);
						TXNFocus(o, !o->noUserIO && part != kControlFocusNoPart);
					}
					return hiSetPart(event, o->focused ? 1 : kControlFocusNoPart);
				}
				case kEventControlTrack:
				{
					HIPoint location;
					if (hiGetPoint(event, &location) != noErr || o->noUserIO)
						return eventNotHandledErr;
					if (o->window)
						SetKeyboardFocus(o->window, view->view, 1);
					CFIndex offset = offsetAt(o, location.x, location.y);
					moveCaret(o, offset, (GetCurrentEventKeyModifiers() & shiftKey) != 0);
					if (GetCurrentEventKeyModifiers() & controlKey)
						return textContextMenu(o, event);
					Point mouse;
					MouseTrackingResult tracking;
					do
					{
						if (TrackMouseLocation((GrafPtr) -1, &mouse, &tracking) != noErr || !objectOf(o))
							break;
						location = CGPointMake(mouse.h, mouse.v);
						HIPointConvert(&location, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceView, view->view);
						moveCaret(o, offsetAt(o, location.x, location.y), true);
					} while (tracking != kMouseTrackingMouseUp && tracking != kMouseTrackingUserCancelled);
					return hiSetPart(event, 0);
				}
			}
			break;
		}
	}
	return eventNotHandledErr;
}

static OSStatus standaloneTextAccessibility(EventHandlerCallRef call, EventRef event, void* data)
{
	if (GetEventClass(event) == kEventClassHIObject)
	{
		struct TextView* view = data;
		if (GetEventKind(event) == kEventHIObjectConstruct)
		{
			HIViewRef ref;
			return hiConstructStorage(event, sizeof(*view), (void**) &view, &ref);
		}
		if (GetEventKind(event) == kEventHIObjectDestruct)
		{
			free(view);
			return noErr;
		}
	}
	struct TextView* view = data;
	return view ? textAccessibilityEvent(objectOf(view->object), event) : eventNotHandledErr;
}

static pthread_once_t textViewOnce = PTHREAD_ONCE_INIT;
static OSStatus textViewRegistrationStatus;

static void registerTextView(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct },
		{ kEventClassAccessibility, kEventAccessibleGetAllAttributeNames },
		{ kEventClassAccessibility, kEventAccessibleGetNamedAttribute },
		{ kEventClassAccessibility, kEventAccessibleSetNamedAttribute },
		{ kEventClassAccessibility, kEventAccessibleIsNamedAttributeSettable },
		{ kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlBoundsChanged },
		{ kEventClassControl, kEventControlOwningWindowChanged },
		{ kEventClassControl, kEventControlHitTest },
		{ kEventClassControl, kEventControlSetFocusPart },
		{ kEventClassControl, kEventControlGetFocusPart },
		{ kEventClassControl, kEventControlTrack },
		{ kEventClassControl, kEventControlEnabledStateChanged },
	};
	textViewRegistrationStatus = HIObjectRegisterSubclass(txnAccessibilityClass, NULL, 0, standaloneTextAccessibility,
		5, events, NULL, NULL);
	if (textViewRegistrationStatus == noErr)
		textViewRegistrationStatus = HIObjectRegisterSubclass(kHITextViewClassID, kHIViewClassID, 0, textViewHandler,
			GetEventTypeCount(events), events, NULL, NULL);
}

OSStatus TXNGetAccessibilityHIObject(TXNObject iTXNObject, HIObjectRef* oHIObjectRef)
{
	Object* o = objectOf(iTXNObject);
	if (!o || !oHIObjectRef)
		return paramErr;
	*oHIObjectRef = NULL;
	if (o->view)
	{
		o->publishAccessibility = true;
		*oHIObjectRef = (HIObjectRef) o->view;
		return noErr;
	}
	if (!o->accessible)
	{
		pthread_once(&textViewOnce, registerTextView);
		OSStatus status = textViewRegistrationStatus;
		if (status == noErr)
			status = HIObjectCreate(txnAccessibilityClass, NULL, &o->accessible);
		if (status != noErr)
			return status;
		struct TextView* view = HIObjectDynamicCast(o->accessible, txnAccessibilityClass);
		view->object = o;
	}
	o->publishAccessibility = true;
	*oHIObjectRef = o->accessible;
	return noErr;
}

OSStatus HITextViewCreate(const HIRect* inBoundsRect, OptionBits inOptions, TXNFrameOptions inTXNFrameOptions, HIViewRef* outTextView)
{
	if (!outTextView)
		return paramErr;
	*outTextView = NULL;
	if (inOptions || (inBoundsRect && (inBoundsRect->size.width > SHRT_MAX || inBoundsRect->size.height > SHRT_MAX)))
		return paramErr;
	pthread_once(&textViewOnce, registerTextView);
	if (textViewRegistrationStatus != noErr)
		return textViewRegistrationStatus;
	HIViewRef ref;
	OSStatus status = hiCreateView(kHITextViewClassID, kControlKindHITextView, inBoundsRect, &ref);
	if (status != noErr)
		return status;
	struct TextView* view = HIObjectDynamicCast((HIObjectRef) ref, kHITextViewClassID);
	Object* o = newObject(inTXNFrameOptions);
	if (!o)
		status = memFullErr;
	else
	{
		view->object = o;
		o->view = ref;
		_HIControlAddFeatures(ref, kControlSupportsFocus);
		HIRect bounds;
		HIViewGetBounds(ref, &bounds);
		o->frame = rectOfHIRect(&bounds);
		o->viewBackground = copyColor(&o->background);
		// GUESS: enable standard edit commands on the view's own target by default.
		o->commandSupport = kTXNSupportEditCommandProcessing | kTXNSupportEditCommandUpdating;
		status = o->viewBackground ? TXNSetEventTarget(o, (HIObjectRef) ref) : memFullErr;
	}
	if (status == noErr)
		*outTextView = ref;
	else
		CFRelease(ref);
	return status;
}

TXNObject HITextViewGetTXNObject(HIViewRef inTextView)
{
	struct TextView* view = HIObjectDynamicCast((HIObjectRef) inTextView, kHITextViewClassID);
	return view ? objectOf(view->object) : NULL;
}

OSStatus HITextViewSetBackgroundColor(HIViewRef inTextView, CGColorRef inColor)
{
	Object* o = HITextViewGetTXNObject(inTextView);
	if (!o || !inColor || CFGetTypeID(inColor) != CGColorGetTypeID())
		return paramErr;
	CGColorRef old = o->viewBackground;
	o->viewBackground = CGColorRetain(inColor);
	if (old)
		CGColorRelease(old);
	redraw(o);
	return noErr;
}

OSStatus HITextViewCopyBackgroundColor(HIViewRef inTextView, CGColorRef* outColor)
{
	Object* o = HITextViewGetTXNObject(inTextView);
	if (!o || !outColor)
		return paramErr;
	*outColor = CGColorRetain(o->viewBackground);
	return noErr;
}

static void deleteTextObjectExtras(Object* o)
{
	if (o->targetHandler)
		RemoveEventHandler(o->targetHandler);
	if (o->eventTarget && o->eventTarget != (HIObjectRef) o->view && o->eventTarget != o->accessible)
		CFRelease(o->eventTarget);
	if (o->accessible)
	{
		struct TextView* accessible = HIObjectDynamicCast(o->accessible, txnAccessibilityClass);
		accessible->object = NULL;
		CFRelease(o->accessible);
	}
	if (o->view)
	{
		struct TextView* view = HIObjectDynamicCast((HIObjectRef) o->view, kHITextViewClassID);
		if (view)
			view->object = NULL;
	}
	if (o->viewBackground)
		CGColorRelease(o->viewBackground);
	if (o->spelling)
		CFRelease(o->spelling);
	if (o->ignoredSpelling)
		CFRelease(o->ignoredSpelling);
	if (o->printSettings)
		PMRelease(o->printSettings);
	if (o->pageFormat)
		PMRelease(o->pageFormat);
	if (o->printSession)
		PMRelease(o->printSession);
	CFRelease(o->actions);
}
