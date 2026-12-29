/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

struct RegisteredWindowDefinition {
	struct RegisteredWindowDefinition* next;
	SInt16 resourceID;
	WindowDefSpec spec;
};

static struct RegisteredWindowDefinition* registeredWindowDefinitions;

static struct RegisteredWindowDefinition* registeredWindowDefinition(SInt16 id)
{
	struct RegisteredWindowDefinition* entry = registeredWindowDefinitions;
	while (entry && entry->resourceID != id)
		entry = entry->next;
	return entry;
}

static const WindowDefSpec* registeredWindowDefinitionSpec(SInt16 id)
{
	struct RegisteredWindowDefinition* entry = registeredWindowDefinition(id);
	return entry ? &entry->spec : NULL;
}

static OSStatus sendWindowDefinitionEvent(WindowRef window, EventRef event)
{
	EventTargetRef target = HIObjectGetEventTarget(window->definitionObject);
	OSStatus status = target ? SendEventToEventTargetWithOptions(event, target, kEventTargetDontPropagate) : eventNotHandledErr;
	return status;
}

static SInt32 eventWindowDefinition(SInt16 variation, WindowRef window, SInt16 message, SInt32 data)
{
	UInt32 kind;
	switch (message)
	{
		case kHIClassicWindowMsgNew: kind = kEventWindowInit; break;
		case kHIClassicWindowMsgDispose: kind = kEventWindowDispose; break;
		case kHIClassicWindowMsgDraw: kind = data ? kEventWindowDrawPart : kEventWindowDrawFrame; break;
		case kHIClassicWindowMsgHit: kind = kEventWindowHitTest; break;
		case kHIClassicWindowMsgCalcRgns: kind = kEventWindowGetRegion; break;
		case 9: kind = kEventWindowDragHilite; break;
		default: return 0;
	}
	EventRef event = createWindowEvent(window, kind);
	if (!event)
		return 0;
	SInt32 result = 0;
	if (kind == kEventWindowGetRegion)
	{
		const WindowRegionCode codes[] = { kWindowStructureRgn, kWindowContentRgn };
		struct ClassicWindowFields* fields = classicFields(window);
		const RgnHandle regions[] = { fields->strucRgn, fields->contRgn };
		for (unsigned i = 0; i < sizeof(codes) / sizeof(*codes); i++)
		{
			SetEventParameter(event, kEventParamWindowRegionCode, typeWindowRegionCode, sizeof(codes[i]), &codes[i]);
			SetEventParameter(event, kEventParamRgnHandle, typeQDRgnHandle, sizeof(regions[i]), &regions[i]);
			sendWindowDefinitionEvent(window, event);
		}
	}
	else
	{
		if (kind == kEventWindowHitTest)
		{
			Point point = { (SInt16) ((UInt32) data >> 16), (SInt16) data };
			SetEventParameter(event, kEventParamMouseLocation, typeQDPoint, sizeof(point), &point);
		}
		if (kind == kEventWindowDrawPart)
		{
			WindowDefPartCode part = data;
			SetEventParameter(event, kEventParamWindowDefPart, typeWindowDefPartCode, sizeof(part), &part);
		}
		if (kind == kEventWindowDragHilite)
		{
			Boolean hilited = data != 0;
			SetEventParameter(event, kEventParamWindowDragHiliteFlag, typeBoolean, sizeof(hilited), &hilited);
		}
		OSStatus status = sendWindowDefinitionEvent(window, event);
		if (kind == kEventWindowHitTest)
		{
			WindowDefPartCode part;
			if (status == noErr && GetEventParameter(event, kEventParamWindowDefPart, typeWindowDefPartCode,
				NULL, sizeof(part), NULL, &part) == noErr)
				result = part;
			else
				result = wInContent;
		}
		if (kind == kEventWindowInit)
		{
			UInt32 features;
			if (GetEventParameter(event, kEventParamWindowFeatures, typeUInt32, NULL, sizeof(features), NULL,
				&features) == noErr)
				window->featuresSet |= features;
		}
	}
	ReleaseEvent(event);
	return result;
}

OSStatus RegisterWindowDefinition(SInt16 id, const WindowDefSpec* spec)
{
	struct RegisteredWindowDefinition** link = &registeredWindowDefinitions;
	while (*link && (*link)->resourceID != id)
		link = &(*link)->next;
	if (!spec)
	{
		if (*link)
		{
			struct RegisteredWindowDefinition* entry = *link;
			*link = entry->next;
			if (entry->spec.defType == kWindowDefHIView)
				CFRelease(entry->spec.u.rootView);
			free(entry);
		}
		return noErr;
	}
	if ((spec->defType == kWindowDefProcPtr && !spec->u.defProc) ||
		(spec->defType == kWindowDefObjectClass && !spec->u.classRef) ||
		(spec->defType == kWindowDefHIView && !_HIViewIsObject(spec->u.rootView)) || spec->defType > kWindowDefHIView)
		return paramErr;
	if (!*link)
	{
		*link = calloc(1, sizeof(**link));
		if (!*link)
			return memFullErr;
		(*link)->resourceID = id;
	}
	if (spec->defType == kWindowDefHIView)
		CFRetain(spec->u.rootView);
	if ((*link)->spec.defType == kWindowDefHIView)
		CFRelease((*link)->spec.u.rootView);
	(*link)->spec = *spec;
	return noErr;
}

static UInt32 windowResourceWord(const UInt8* bytes)
{
	return (UInt32) be16(bytes) << 16 | be16(bytes + 2);
}

static Rect windowResourceRect(const UInt8* bytes)
{
	return (Rect) { be16(bytes), be16(bytes + 2), be16(bytes + 4), be16(bytes + 6) };
}

static OSStatus createCollectionResourceWindow(Handle flattened, WindowRef* out)
{
	Collection collection = NewCollection();
	if (!collection)
		return memFullErr;
	OSStatus status = UnflattenCollectionFromHdl(collection, flattened);
	const CollectionTag tag = kStoredWindowSystemTag;
	const SInt32 descriptionID = kStoredBasicWindowDescriptionID;
	SInt32 size = 0;
	UInt8 bytes[sizeof(BasicWindowDescription)];
	if (status == noErr)
		status = GetCollectionItemInfo(collection, tag, descriptionID, NULL, &size, NULL);
	if (status == noErr)
	{
		if (size < offsetof(BasicWindowDescription, windowDefinition) || (size_t) size > sizeof(bytes))
			status = errCorruptWindowDescription;
		else
			status = GetCollectionItem(collection, tag, descriptionID, &size, bytes);
	}
	if (status == noErr)
	{
		BasicWindowDescription description = { 0 };
		description.descriptionSize = windowResourceWord(bytes);
		description.windowContentRect = windowResourceRect(bytes + 4);
		description.windowZoomRect = windowResourceRect(bytes + 12);
		description.windowRefCon = windowResourceWord(bytes + 20);
		description.windowStateFlags = windowResourceWord(bytes + 24);
		description.windowPositionMethod = windowResourceWord(bytes + 28);
		description.windowDefinitionVersion = windowResourceWord(bytes + 32);
		const size_t headerSize = offsetof(BasicWindowDescription, windowDefinition);
		if (description.descriptionSize > (UInt32) size)
			status = errCorruptWindowDescription;
		else if (description.windowDefinitionVersion == kWindowDefinitionVersionOne &&
			description.descriptionSize >= headerSize + sizeof(description.windowDefinition.versionOne))
		{
			description.windowDefinition.versionOne.windowDefProc = be16(bytes + headerSize);
			description.windowDefinition.versionOne.windowHasCloseBox = bytes[headerSize + 2];
		}
		else if (description.windowDefinitionVersion == kWindowDefinitionVersionTwo &&
			description.descriptionSize >= headerSize + sizeof(description.windowDefinition.versionTwo))
		{
			description.windowDefinition.versionTwo.windowClass = windowResourceWord(bytes + headerSize);
			description.windowDefinition.versionTwo.windowAttributes = windowResourceWord(bytes + headerSize + 4);
		}
		else
			status = errCorruptWindowDescription;
		if (status == noErr)
			status = SetCollectionItemInfo(collection, tag, descriptionID, kCollectionLockMask, 0);
		if (status == noErr)
			status = AddCollectionItem(collection, tag, descriptionID, sizeof(description), &description);
	}
	CFStringRef title = NULL;
	if (status == noErr && GetCollectionItemInfo(collection, tag, kStoredWindowTitleCFStringID, NULL, &size, NULL) == noErr)
	{
		// GUESS: the Unicode title item is UTF-16 in resource byte order.
		if (size < 0 || size % 2)
			status = errCorruptWindowDescription;
		else
		{
			UInt8* unicode = malloc(size ? size : 1);
			if (!unicode)
				status = memFullErr;
			else
			{
				if (GetCollectionItem(collection, tag, kStoredWindowTitleCFStringID, &size, unicode) == noErr)
					title = CFStringCreateWithBytes(NULL, unicode, size, kCFStringEncodingUTF16BE, true);
				free(unicode);
				status = title ? RemoveCollectionItem(collection, tag, kStoredWindowTitleCFStringID) : errCorruptWindowDescription;
			}
		}
	}
	if (status == noErr)
		status = CreateWindowFromCollection(collection, out);
	if (title)
	{
		if (status == noErr)
			status = SetWindowTitleWithCFString(*out, title);
		CFRelease(title);
	}
	if (status != noErr && *out)
	{
		DisposeWindow(*out);
		*out = NULL;
	}
	DisposeCollection(collection);
	return status == collectionVersionErr || status == collectionItemNotFoundErr ? errCorruptWindowDescription : status;
}

OSStatus CreateWindowFromResource(SInt16 id, WindowRef* outWindow)
{
	if (!outWindow)
		return paramErr;
	*outWindow = NULL;
	Handle resource = GetResource('wind', id);
	if (resource)
	{
		if (!*resource)
		{
			LoadResource(resource);
			if (!*resource)
				return ResError() ? ResError() : resNotFound;
		}
		return createCollectionResourceWindow(resource, outWindow);
	}
	resource = GetResource('WIND', id);
	if (!resource)
		return ResError() ? ResError() : resNotFound;
	if (!*resource)
	{
		LoadResource(resource);
		if (!*resource)
			return ResError() ? ResError() : resNotFound;
	}
	Size size = GetHandleSize(resource);
	if (size < 19)
		return errCorruptWindowDescription;
	unsigned char data[276];
	// Read the packed fields before calling the Window Manager or Resource Manager again.
	size_t copied = (size_t) size < sizeof(data) ? (size_t) size : sizeof(data);
	memcpy(data, *resource, copied);
	if (data[18] > copied - 19)
		return errCorruptWindowDescription;
	Rect bounds = { be16(data), be16(data + 2), be16(data + 4), be16(data + 6) };
	SInt16 proc = be16(data + 8);
	WindowClass cls;
	WindowAttributes attrs;
	struct RegisteredWindowDefinition* entry = registeredWindowDefinition(proc >> 4);
	if (entry)
	{
		cls = kDocumentWindowClass;
		attrs = kWindowStandardHandlerAttribute | (data[12] ? kWindowCloseBoxAttribute : 0);
	}
	else if (!classicWindowOfProc(proc, &cls, &attrs))
		return errCorruptWindowDescription;
	else if (data[12] && (cls == kDocumentWindowClass || cls == kFloatingWindowClass))
		attrs |= kWindowCloseBoxAttribute;
	OSStatus status = entry ? CreateCustomWindow(&entry->spec, cls, attrs, &bounds, outWindow) :
		CreateNewWindow(cls, attrs, &bounds, outWindow);
	if (status != noErr)
		return status;
	WindowRef window = *outWindow;
	SetWTitle(window, data + 18);
	SetWRefCon(window, (SInt32) ((UInt32) be16(data + 14) << 16 | be16(data + 16)));
	_HIWindowApplyColorTable(window, 'wctb', id);
	size_t tail = (20 + data[18]) & ~(size_t) 1;
	if (tail + 2 <= copied)
		_HIWindowPositionByWord(window, FrontNonFloatingWindow(), be16(data + tail));
	if (data[10])
		ShowWindow(window);
	return noErr;
}

OSStatus GetWindowWidgetHilite(WindowRef window, WindowDefPartCode* part)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!part)
		return paramErr;
	*part = window->widgetHilite;
	return noErr;
}

OSStatus ChangeWindowGroupAttributes(WindowGroupRef group, WindowGroupAttributes set, WindowGroupAttributes clear)
{
	if (!group)
		return windowGroupInvalidErr;
	const WindowGroupAttributes known = kWindowGroupAttrSelectAsLayer | kWindowGroupAttrMoveTogether |
		kWindowGroupAttrLayerTogether | kWindowGroupAttrSharedActivation | kWindowGroupAttrHideOnCollapse |
		kWindowGroupAttrFixedLevel;
	if ((set | clear) & ~known)
		return paramErr;
	WindowGroupAttributes previous = group->attributes;
	group->attributes = (previous | set) & ~clear;
	if ((previous ^ group->attributes) & kWindowGroupAttrHideOnCollapse)
		updateGroupVisibility(group);
	if ((previous ^ group->attributes) & kWindowGroupAttrSharedActivation)
		updateGroupActivation(g_activeWindow, g_activeWindow);
	return noErr;
}

static void applyWindowGroupLevel(WindowRef window)
{
	WindowGroupRef group = window->group;
	if (!group && window->windowClass < kClassGroupCount)
		group = g_classGroups[window->windowClass];
	if (!group || !window->cgsWindow)
		return;
	// The inactive and promoted levels are only recorded: nothing here tells when they apply
	CGSSetWindowLevel(connection(), window->cgsWindow, group->level);
}

OSStatus SetWindowGroupLevelOfType(WindowGroupRef group, UInt32 type, CGWindowLevel level)
{
	if (!group)
		return windowGroupInvalidErr;
	if (type == kWindowGroupLevelActive)
		return SetWindowGroupLevel(group, level);
	if (type == kWindowGroupLevelInactive)
	{
		group->inactiveLevel = level;
		group->hasInactiveLevel = true;
	}
	else if (type == kWindowGroupLevelPromoted)
	{
		group->promotedLevel = level;
		group->hasPromotedLevel = true;
	}
	else
		return paramErr;
	pthread_mutex_lock(&g_lock);
	for (WindowRef window = g_windows; window; window = window->next)
	{
		if (window->group == group || (!window->group && window->windowClass < kClassGroupCount &&
			g_classGroups[window->windowClass] == group))
			applyWindowGroupLevel(window);
	}
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

OSStatus GetWindowGroupLevelOfType(WindowGroupRef group, UInt32 type, CGWindowLevel* level)
{
	if (!group)
		return windowGroupInvalidErr;
	if (!level || type < kWindowGroupLevelActive || type > kWindowGroupLevelPromoted)
		return paramErr;
	*level = type == kWindowGroupLevelInactive && group->hasInactiveLevel ? group->inactiveLevel :
		type == kWindowGroupLevelPromoted && group->hasPromotedLevel ? group->promotedLevel : group->level;
	return noErr;
}

static WindowGroupRef windowGroupWithAttribute(WindowRef window, WindowGroupAttributes attribute)
{
	if (!window)
		return NULL;
	WindowGroupRef group = window->group;
	if (!group && window->windowClass < kClassGroupCount)
		group = g_classGroups[window->windowClass];
	for (unsigned depth = 0; group && depth < 128; depth++, group = group->parent)
	{
		if (group->attributes & attribute)
			return group;
	}
	return NULL;
}

static WindowRef* copyWindowGroupMembers(WindowGroupRef group, size_t* count)
{
	*count = 0;
	pthread_mutex_lock(&g_lock);
	size_t capacity = 0;
	for (WindowRef window = g_windows; window; window = window->next)
		capacity++;
	WindowRef* result = capacity ? calloc(capacity, sizeof(*result)) : NULL;
	if (result)
	{
		for (WindowRef window = g_windows; window; window = window->next)
		{
			WindowGroupRef member = window->group;
			if (!member && window->windowClass < kClassGroupCount)
				member = g_classGroups[window->windowClass];
			if (!group || (member && groupContainsGroup(group, member)))
			{
				// (not one that is being disposed of)
				if (atomic_load(&window->retainCount) <= 0)
					continue;
				atomic_fetch_add(&window->retainCount, 1);
				result[(*count)++] = window;
			}
		}
	}
	pthread_mutex_unlock(&g_lock);
	return result;
}

static void releaseWindowGroupMembers(WindowRef* members, size_t count)
{
	for (size_t i = 0; i < count; i++)
		ReleaseWindow(members[i]);
	free(members);
}

static void updateGroupActivation(WindowRef previous, WindowRef active)
{
	WindowGroupRef before = windowGroupWithAttribute(previous, kWindowGroupAttrSharedActivation);
	WindowGroupRef after = windowGroupWithAttribute(active, kWindowGroupAttrSharedActivation);
	if (!before && !after)
		return;
	size_t count;
	WindowRef* members = copyWindowGroupMembers(NULL, &count);
	for (size_t i = 0; i < count && g_activeWindow == active; i++)
	{
		WindowRef window = members[i];
		WindowGroupRef group = windowGroupWithAttribute(window, kWindowGroupAttrSharedActivation);
		if (window != active && (group == before || group == after) && group)
			setActive(window, group == after && window->visible && !window->collapsed && !window->groupHidden &&
				window->activationScope != kWindowActivationScopeNone);
	}
	releaseWindowGroupMembers(members, count);
}

static void updateGroupVisibility(WindowGroupRef group)
{
	if (!group)
		return;
	size_t count;
	WindowRef* members = copyWindowGroupMembers(group, &count);
	for (size_t i = 0; i < count; i++)
	{
		WindowRef window = members[i];
		bool hidden = false;
		WindowGroupRef g = window->group;
		for (unsigned depth = 0; g && depth < 128; depth++, g = g->parent)
		{
			if ((g->attributes & kWindowGroupAttrHideOnCollapse) && g->owner && g->owner != window &&
				g->owner->collapsed)
			{
				hidden = true;
				break;
			}
		}
		if (window->groupHidden != hidden)
		{
			window->groupHidden = hidden;
			if (window->visible && !window->collapsed && !window->appHidden)
				orderWindowSystem(window, hidden ? kCGSOrderOut : kCGSOrderAbove);
		}
	}
	releaseWindowGroupMembers(members, count);
}

static bool arrangingWindowGroup;

static void moveGroupWindows(WindowRef window, const Rect* previous)
{
	WindowGroupRef group = windowGroupWithAttribute(window, kWindowGroupAttrMoveTogether);
	if (!group || arrangingWindowGroup)
		return;
	short dx = window->content.left - previous->left, dy = window->content.top - previous->top;
	size_t count;
	WindowRef* members = copyWindowGroupMembers(group, &count);
	arrangingWindowGroup = true;
	for (size_t i = 0; i < count; i++)
	{
		WindowRef member = members[i];
		if (member != window && !member->sheetParent && !member->drawerParent)
		{
			Rect moved = member->content;
			OffsetRect(&moved, dx, dy);
			applyBounds(member, &moved, 0);
		}
	}
	arrangingWindowGroup = false;
	releaseWindowGroupMembers(members, count);
}

static bool bringGroupWindowsToFront(WindowRef window)
{
	WindowGroupRef group = windowGroupWithAttribute(window, kWindowGroupAttrLayerTogether | kWindowGroupAttrSelectAsLayer);
	if (!group || arrangingWindowGroup)
		return false;
	size_t count;
	WindowRef* members = copyWindowGroupMembers(group, &count);
	if (!members)
		return false;
	arrangingWindowGroup = true;
	for (size_t i = count; i > 0; i--)
		BringToFront(members[i - 1]);
	// The window that was asked for ends in front of its group
	BringToFront(window);
	arrangingWindowGroup = false;
	releaseWindowGroupMembers(members, count);
	return true;
}

OSStatus SendWindowGroupBehind(WindowGroupRef group, WindowGroupRef behind)
{
	if (!group || group == behind || (behind && GetWindowGroupParent(group) != GetWindowGroupParent(behind)))
		return windowGroupInvalidErr;
	const WindowGroupContentOptions flags = kWindowGroupContentsReturnWindows | kWindowGroupContentsRecurse;
	ItemCount count = CountWindowGroupContents(group, flags);
	void** windows = count ? calloc(count, sizeof(*windows)) : NULL;
	if (count && !windows)
		return memFullErr;
	ItemCount actual;
	OSStatus status = GetWindowGroupContents(group, flags, count, &actual, windows);
	WindowRef anchor = NULL;
	if (status == noErr && behind)
	{
		ItemCount behindCount = CountWindowGroupContents(behind, flags);
		if (behindCount)
			status = GetIndexedWindow(behind, behindCount, flags, &anchor);
	}
	if (status == noErr)
	{
		for (ItemCount i = 0; i < count && i < actual; i++)
		{
			WindowRef window = windows[i];
			if (IsValidWindowPtr(window))
			{
				SendBehind(window, anchor);
				anchor = window;
			}
		}
		pthread_mutex_lock(&g_groupLock);
		WindowGroupRef* link = &g_groups;
		while (*link && *link != group)
			link = &(*link)->nextGroup;
		if (*link)
		{
			*link = group->nextGroup;
			link = &g_groups;
			while (*link && *link != behind)
				link = &(*link)->nextGroup;
			if (*link)
				link = &(*link)->nextGroup;
			group->nextGroup = *link;
			*link = group;
		}
		pthread_mutex_unlock(&g_groupLock);
	}
	free(windows);
	return status;
}

OSStatus GetWindowActivationScope(WindowRef window, WindowActivationScope* scope)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!scope)
		return paramErr;
	*scope = window->activationScope;
	return noErr;
}

OSStatus SetWindowActivationScope(WindowRef window, WindowActivationScope scope)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (scope > kWindowActivationScopeAll)
		return paramErr;
	window->activationScope = scope;
	if (scope == kWindowActivationScopeNone && window == g_activeWindow)
	{
		g_activeWindow = NULL;
		setActive(window, false);
		WindowRef next = frontActivatable();
		if (next)
			activateWindow(next);
	}
	return noErr;
}

void DebugPrintWindowGroup(WindowGroupRef group)
{
	if (!group)
		return;
	CFShow(group->name ? group->name : CFSTR("Window group"));
	const WindowGroupContentOptions flags = kWindowGroupContentsReturnWindows;
	ItemCount count = CountWindowGroupContents(group, flags);
	for (ItemCount i = 1; i <= count; i++)
	{
		WindowRef window;
		CFStringRef title;
		if (GetIndexedWindow(group, i, flags, &window) == noErr && CopyWindowTitleAsCFString(window, &title) == noErr)
		{
			CFShow(title);
			CFRelease(title);
		}
	}
}

void DebugPrintAllWindowGroups(void)
{
	pthread_mutex_lock(&g_groupLock);
	CFMutableArrayRef snapshot = CFArrayCreateMutable(NULL, 0, NULL);
	if (snapshot)
	{
		for (WindowGroupRef group = g_groups; group; group = group->nextGroup)
		{
			RetainWindowGroup(group);
			CFArrayAppendValue(snapshot, group);
		}
	}
	pthread_mutex_unlock(&g_groupLock);
	if (snapshot)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(snapshot); i++)
		{
			WindowGroupRef group = (WindowGroupRef) CFArrayGetValueAtIndex(snapshot, i);
			DebugPrintWindowGroup(group);
			ReleaseWindowGroup(group);
		}
		CFRelease(snapshot);
	}
}

OSStatus SetThemeTextColorForWindow(WindowRef window, Boolean active, SInt16 depth, Boolean color)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	ThemeTextColor text = kThemeTextColorModelessDialogActive;
	if (window->windowClass == kAlertWindowClass || window->windowClass == kMovableAlertWindowClass ||
		window->windowClass == kSheetAlertWindowClass)
		text = kThemeTextColorAlertActive;
	else if (window->windowClass == kModalWindowClass || window->windowClass == kMovableModalWindowClass ||
		window->windowClass == kSheetWindowClass)
		text = kThemeTextColorDialogActive;
	return SetThemeTextColor(text + !active, depth, color);
}

OSStatus GetWindowContentPattern(WindowRef window, PixPatHandle pattern)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!pattern || !window->port)
		return paramErr;
	return GetPortBackPixPat(window->port, pattern) ? noErr : memFullErr;
}

OSStatus SetWindowContentPattern(WindowRef window, PixPatHandle pattern)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!pattern || !window->port)
		return paramErr;
	SetPortBackPixPat(window->port, pattern);
	window->hasContentPattern = true;
	_HIWindowInvalidateRect(window, (CGRect) { CGPointZero, contentSize(window) });
	return noErr;
}

OSStatus InstallWindowContentPaintProc(WindowRef window, WindowPaintUPP proc, WindowPaintProcOptions options, void* data)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (options != kWindowPaintProcOptionsNone)
		return paramErr;
	window->contentPaint = proc;
	window->contentPaintData = data;
	return noErr;
}

static OSStatus paintWindowContent(WindowRef window)
{
	if (!window->port || EmptyRgn(window->updateRegion))
		return window->port ? noErr : windowWrongStateErr;
	RgnHandle client = NewRgn(), system = NewRgn();
	if (!client || !system)
	{
		if (client)
			DisposeRgn(client);
		if (system)
			DisposeRgn(system);
		return memFullErr;
	}
	CopyRgn(window->updateRegion, client);
	SetEmptyRgn(system);
	CGrafPtr saved;
	GDHandle device;
	GetGWorld(&saved, &device);
	RetainWindow(window);
	BeginUpdate(window);
	SetPortWindowPort(window);
	OSStatus status = InvokeWindowPaintUPP(GetGDevice(), window->port, window, client, system,
		window->contentPaintData, window->contentPaint);
	SetPortWindowPort(window);
	if (!EmptyRgn(system))
		EraseRgn(system);
	_HIRestorePortAndDevice(saved, device);
	EndUpdate(window);
	Rect bounds;
	GetRegionBounds(client, &bounds);
	CGRect dirty = CGRectMake(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top);
	CGContextRef context = window->compositing ? _HIWindowBeginDrawing(window) : NULL;
	if (context)
	{
		_HIControlsDrawWindow(window, context, dirty);
		_HIWindowEndDrawing(window, context, dirty);
	}
	else if (!window->compositing)
		DrawControls(window);
	DisposeRgn(client);
	DisposeRgn(system);
	ReleaseWindow(window);
	return status;
}

OSStatus GetWindowFeatures(WindowRef window, UInt32* features)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!features)
		return paramErr;
	UInt32 value = kWindowCanGetWindowRegion | kWindowSupportsDragHilite;
	WindowAttributes attrs = window->attributes;
	if (attrs & kWindowResizableAttribute)
		value |= kWindowCanGrow | kWindowSupportsGetGrowImageRegion;
	if (attrs & kWindowFullZoomAttribute)
		value |= kWindowCanZoom;
	if (attrs & kWindowCollapseBoxAttribute)
		value |= kWindowCanCollapse;
	if (window->appModal || window->sheetParent)
		value |= kWindowIsModal;
	if (window->windowClass == kAlertWindowClass || window->windowClass == kMovableAlertWindowClass ||
		window->windowClass == kSheetAlertWindowClass)
		value |= kWindowIsAlert;
	if (hasTitleBar(window))
		value |= kWindowHasTitleBar | kWindowCanMeasureTitle | kWindowSupportsModifiedBit;
	if (attrs & kWindowOpaqueForEventsAttribute)
		value |= kWindowIsOpaque;
	if (window->defProc && window->defReady)
	{
		UInt32 custom = 0;
		// kWindowMsgGetFeatures: the parameter points to the bits, which the definition fills in
		if (window->defProc(window->defVariation, window, 7, (SInt32) &custom) != 0)
			value |= custom;
	}
	*features = (value | window->featuresSet) & ~window->featuresCleared;
	return noErr;
}

OSStatus HIWindowChangeFeatures(WindowRef window, UInt64 set, UInt64 clear)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	window->featuresSet = (window->featuresSet | set) & ~clear;
	window->featuresCleared = (window->featuresCleared | clear) & ~set;
	return noErr;
}

Boolean IsWindowPathSelectEvent(WindowRef window, EventRef event)
{
	EventRecord record;
	return ConvertEventRefToEventRecord(event, &record) && IsWindowPathSelectClick(window, &record);
}

OSStatus HiliteWindowFrameForDrag(WindowRef window, Boolean hilited)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	window->dragHilite = !!hilited;
	if (window->defProc && window->defReady)
		window->defProc(window->defVariation, window, 9, hilited);
	else if (hilited && window->visible)
	{
		CGContextRef context = _HIWindowBeginDrawing(window);
		if (!context)
			return windowWrongStateErr;
		CGRect bounds = { CGPointZero, contentSize(window) };
		CGContextSetRGBStrokeColor(context, 0.18, 0.43, 0.85, 1);
		CGContextStrokeRectWithWidth(context, CGRectInset(bounds, 1, 1), 2);
		_HIWindowEndDrawing(window, context, bounds);
	}
	else
		_HIWindowInvalidateRect(window, (CGRect) { CGPointZero, contentSize(window) });
	return noErr;
}

OSStatus TransitionWindowAndParent(WindowRef window, WindowRef parent, WindowTransitionEffect effect,
	WindowTransitionAction action, const Rect* rect)
{
	if (!IsValidWindowPtr(window) || !IsValidWindowPtr(parent) || window == parent)
		return errInvalidWindowPtr;
	OSStatus status = TransitionWindow(window, effect, action, rect);
	if (status == noErr && action == kWindowShowTransitionAction)
		ShowWindow(parent);
	else if (status == noErr && action == kWindowHideTransitionAction)
		HideWindow(parent);
	return status;
}

OSStatus CreateQDContextForCollapsedWindowDockTile(WindowRef window, CGrafPtr* port)
{
	if (!port)
		return paramErr;
	*port = NULL;
	// The host has no collapsed-window Dock surface to draw into.
	return IsValidWindowPtr(window) ? unimpErr : errInvalidWindowPtr;
}

OSStatus ReleaseQDContextForCollapsedWindowDockTile(WindowRef window, CGrafPtr port)
{
	return IsValidWindowPtr(window) ? unimpErr : errInvalidWindowPtr;
}

OSStatus UpdateCollapsedWindowDockTile(WindowRef window)
{
	return IsValidWindowPtr(window) ? unimpErr : errInvalidWindowPtr;
}

OSStatus SetWindowDockTileMenu(WindowRef window, MenuRef menu)
{
	return IsValidWindowPtr(window) ? unimpErr : errInvalidWindowPtr;
}

MenuRef GetWindowDockTileMenu(WindowRef window)
{
	return NULL;
}

OSStatus SetWindowResizeLimits(WindowRef window, const HISize* min, const HISize* max)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	HISize low = min ? *min : CGSizeMake(1, 1);
	HISize high = max ? *max : CGSizeMake(INT16_MAX, INT16_MAX);
	if (!isfinite(low.width) || !isfinite(low.height) || !isfinite(high.width) || !isfinite(high.height) ||
		low.width < 0 || low.height < 0 || high.width < low.width || high.height < low.height)
		return paramErr;
	window->hasResizeLimits = true;
	window->minResize = low;
	window->maxResize = high;
	return noErr;
}

OSStatus GetWindowResizeLimits(WindowRef window, HISize* min, HISize* max)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (min)
		*min = window->hasResizeLimits ? window->minResize : CGSizeMake(1, 1);
	if (max)
		*max = window->hasResizeLimits ? window->maxResize : CGSizeMake(INT16_MAX, INT16_MAX);
	return noErr;
}

Boolean ResizeWindow(WindowRef window, Point start, const Rect* constraints, Rect* out)
{
	if (!IsValidWindowPtr(window) || !(window->attributes & kWindowResizableAttribute))
		return false;
	HISize low, high;
	GetWindowResizeLimits(window, &low, &high);
	Rect limits = { fmin(INT16_MAX, ceil(low.height)), fmin(INT16_MAX, ceil(low.width)),
		fmin(INT16_MAX, floor(high.height)), fmin(INT16_MAX, floor(high.width)) };
	if (constraints)
	{
		limits.top = fmax(limits.top, constraints->top);
		limits.left = fmax(limits.left, constraints->left);
		limits.bottom = fmin(limits.bottom, constraints->bottom);
		limits.right = fmin(limits.right, constraints->right);
	}
	if (limits.left > limits.right || limits.top > limits.bottom)
		return false;
	UInt32 size = GrowWindow(window, start, &limits);
	if (!size || !IsValidWindowPtr(window))
		return false;
	SizeWindow(window, size & 0xffff, size >> 16, true);
	if (out)
		*out = window->content;
	return true;
}

OSStatus HIWindowGetAvailability(HIWindowRef window, HIWindowAvailability* availability)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!availability)
		return paramErr;
	*availability = window->availability;
	return noErr;
}

OSStatus HIWindowChangeAvailability(HIWindowRef window, HIWindowAvailability set, HIWindowAvailability clear)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if ((set | clear) & ~kHIWindowExposeHidden)
		return paramErr;
	// The host has no separate overview service that can display hidden windows.
	window->availability = (window->availability | set) & ~clear;
	return noErr;
}

OSStatus HIWindowInvalidateShadow(HIWindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (window->attributes & kWindowNoShadowAttribute)
		return noErr;
	// Shadows belong to the host window system. Apply the current frame to refresh its shape.
	return window->cgsWindow ? applyBounds(window, &window->content, 0) : unimpErr;
}

CGrafPtr GetWindowStructurePort(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return NULL;
	if (window->screen)
	{
		GrafPtr port;
		_HIWindowGetWMgrPort(&port);
		return port;
	}
	if (!usesDefinition(window))
		return NULL; // The window system owns the standard frame.
	Rect structure = structureOf(window);
	if (window->structurePort)
	{
		Rect previous;
		GetPortBounds(window->structurePort, &previous);
		if (!EqualRect(&previous, &structure))
		{
			DisposeGWorld(window->structurePort);
			window->structurePort = NULL;
		}
	}
	if (!window->structurePort)
		window->structurePort = newFrameWorld(&structure);
	return window->structurePort;
}

OSStatus BeginWindowProxyDrag(WindowRef window, DragReference* outNewDrag, RgnHandle outDragOutlineRgn)
{
	if (!outNewDrag || !outDragOutlineRgn)
		return paramErr;
	*outNewDrag = NULL;
	HFSFlavor flavor = { 0 };
	OSStatus status = GetWindowProxyFSSpec(window, &flavor.fileSpec);
	if (status != noErr)
		return status;
	if (window->proxyDrag)
		return paramErr;
	if (window->modified)
		return errUserWantsToDragWindow;

	FSRef file;
	FSCatalogInfo catalog;
	status = FSpMakeFSRef(&flavor.fileSpec, &file);
	if (status == noErr)
		status = FSGetCatalogInfo(&file, kFSCatInfoParentDirID, &catalog, NULL, NULL, NULL);
	if (status != noErr)
		return status;
	FInfo info;
	if (FSpGetFInfo(&flavor.fileSpec, &info) == noErr)
	{
		flavor.fileType = info.fdType;
		flavor.fileCreator = info.fdCreator;
		flavor.fdFlags = info.fdFlags;
	}
	else
	{
		flavor.fileType = catalog.parentDirID == fsRtParID ? kDragPseudoFileTypeVolume : kDragPseudoFileTypeDirectory;
		flavor.fileCreator = kDragPseudoCreatorVolumeOrDirectory;
	}
	DragRef drag;
	status = NewDrag(&drag);
	if (status != noErr)
		return status;
	status = AddDragItemFlavor(drag, 1, kDragFlavorTypeHFS, &flavor, sizeof(flavor), 0);
	if (status == noErr)
		status = GetWindowRegion(window, kWindowTitleProxyIconRgn, outDragOutlineRgn);
	if (status != noErr)
		DisposeDrag(drag);
	else
		*outNewDrag = window->proxyDrag = drag;
	return status;
}

OSStatus EndWindowProxyDrag(WindowRef window, DragReference theDrag)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!theDrag || window->proxyDrag != theDrag)
		return paramErr;
	window->proxyDrag = NULL;
	return DisposeDrag(theDrag);
}

OSStatus TrackWindowProxyFromExistingDrag(WindowRef window, Point startPt, DragReference drag, RgnHandle inDragOutlineRgn)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!drag || !inDragOutlineRgn)
		return paramErr;
	if (!WaitMouseMoved(startPt))
		return userCanceledErr;
	EventRecord event = { .what = mouseDown, .when = TickCount(), .where = startPt,
		.modifiers = (EventModifiers) GetCurrentKeyModifiers() };
	return TrackDrag(drag, &event, inDragOutlineRgn);
}

static void layoutWindowToolbar(WindowRef window)
{
	if (!window->toolbarView)
		return;
	HIViewRef root = HIViewGetRoot(window), content;
	if (!root || HIViewFindByID(root, kHIViewWindowContentID, &content) != noErr)
		return;
	HIRect frame;
	HIViewGetFrame(window->toolbarView, &frame);
	CGFloat width = window->content.right - window->content.left;
	CGFloat height = window->content.bottom - window->content.top;
	CGFloat inset = window->toolbarVisible ? fmin(frame.size.height, height) : 0;
	frame.origin = CGPointZero;
	frame.size.width = width;
	HIViewSetFrame(window->toolbarView, &frame);
	HIViewSetVisible(window->toolbarView, window->toolbarVisible);
	HIRect contentFrame = CGRectMake(0, inset, width, height - inset);
	HIViewSetFrame(content, &contentFrame);
}

void _HILayoutWindowToolbar(WindowRef window)
{
	if (IsValidWindowPtr(window))
		layoutWindowToolbar(window);
}

static void removeWindowToolbarView(WindowRef window)
{
	HIViewRef view = window->toolbarView;
	if (!view)
		return;
	window->toolbarVisible = false;
	layoutWindowToolbar(window);
	window->toolbarView = NULL;
	const bool owned = window->ownsToolbarView;
	if (owned)
		_HIToolbarDetachView(view);
	window->ownsToolbarView = false;
	// removing hands the reference back: to the window for its own view, else to the application
	HIViewRemoveFromSuperview(view);
	if (owned)
		CFRelease(view);
}

OSStatus HIWindowSetToolbarView(WindowRef window, void* viewPointer)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	HIViewRef view = viewPointer;
	if (view == window->toolbarView)
		return noErr;
	HIViewRef root = HIViewGetRoot(window);
	if (!root || !(window->attributes & kWindowCompositingAttribute))
		return paramErr;
	if (view)
	{
		OSStatus status = HIViewAddSubview(root, view);
		if (status != noErr)
			return status;
	}
	removeWindowToolbarView(window);
	window->toolbarView = view;
	window->toolbarVisible = view != NULL;
	if (view)
		HIViewSetZOrder(view, kHIViewZOrderAbove, NULL);
	layoutWindowToolbar(window);
	return noErr;
}

OSStatus SetWindowToolbar(WindowRef window, HIToolbarRef toolbar)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (toolbar == window->toolbar && (window->ownsToolbarView || !toolbar))
		return noErr;
	RetainWindow(window);
	HIViewRef view = NULL;
	OSStatus status = toolbar ? _HIToolbarCreateView(toolbar, window, &view) : noErr;
	if (status == noErr)
		status = HIWindowSetToolbarView(window, view);
	if (view && status != noErr)
		CFRelease(view);
	if (status == noErr)
	{
		if (toolbar)
			CFRetain(toolbar);
		if (window->toolbar)
			CFRelease(window->toolbar);
		window->toolbar = toolbar;
		window->ownsToolbarView = toolbar != NULL;
	}
	ReleaseWindow(window);
	return status;
}

OSStatus GetWindowToolbar(WindowRef window, HIToolbarRef* toolbar)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!toolbar)
		return paramErr;
	*toolbar = window->toolbar;
	return noErr;
}

OSStatus ShowHideWindowToolbar(WindowRef window, Boolean show, Boolean animate)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!window->toolbarView)
		return paramErr;
	window->toolbarVisible = show;
	// GUESS: use an immediate layout when the window host has no toolbar animation.
	layoutWindowToolbar(window);
	return noErr;
}

Boolean IsWindowToolbarVisible(WindowRef window)
{
	return IsValidWindowPtr(window) && window->toolbarView && window->toolbarVisible;
}

static void disposeWindowExtras(WindowRef window)
{
	if (window->definitionObject)
		CFRelease(window->definitionObject);
	// an application's own toolbar view goes with the other views of the window
	if (window->ownsToolbarView)
		removeWindowToolbarView(window);
	else
		window->toolbarView = NULL;
	if (window->toolbar)
		CFRelease(window->toolbar);
	if (window->proxyDrag)
		DisposeDrag(window->proxyDrag);
	if (window->structurePort)
		DisposeGWorld(window->structurePort);
}
