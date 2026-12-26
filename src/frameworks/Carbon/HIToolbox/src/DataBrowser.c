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

// The list view of the Data Browser (Data Browser Reference; Data Browser Programming Guide). The browser is a control
// (Controls.c) whose drawing, clicks and keys are handled by the handlers installed here. The program identifies the
// items by number and supplies what they show through the item data callback; the browser keeps only the tree of the
// numbers, the selection and the columns. The column view is not implemented.

#include <HIToolbox/HIDataBrowser.h>

#ifndef __LP64__

#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/HITheme.h>
#include <HIToolbox/HIView.h>
#include <HIServices/Icons.h>
#include <CoreText/CoreText.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <stdlib.h>
#include <string.h>
#include "ControlsInternal.h"
#include "darling-ustring.h"

enum {
	kStateTag = 'stat',
	kCreator = 'DrDb',
	kScrollBarThickness = 15,
	// the Data Browser Programming Guide gives 22 as the default row height
	kDefaultRowHeight = 22,
	kDefaultHeaderHeight = 17,
	kDefaultColumnWidth = 100,
	kIndent = 16,
	kBrowserPart = 1,
};

// Seconds from January 1, 1904 (classic date and time) to January 1, 2001 (CFAbsoluteTime)
#define kSecondsFrom1904To2001 3061152000.0

typedef struct Node {
	DataBrowserItemID id;
	struct Node* parent;
	struct Node** children;
	size_t count, capacity;
	bool selected, open;
} Node;

typedef struct Column {
	DataBrowserPropertyDesc desc;
	CFStringRef title;
	UInt16 minWidth, maxWidth, width;
	DataBrowserSortOrder initialOrder;
} Column;

typedef struct Browser {
	ControlRef control;
	DataBrowserViewStyle style;
	DataBrowserCallbacks callbacks;
	OptionBits attributes;

	Node root;
	CFMutableDictionaryRef nodes;   // item ID -> Node*

	Column* columns;
	UInt32 columnCount;
	UInt16 columnWidth, rowHeight, headerHeight;

	DataBrowserSelectionFlags flags;
	DataBrowserItemID anchor, lead;
	DataBrowserPropertyID sortProperty, disclosureColumn;
	DataBrowserSortOrder sortOrder;

	ControlRef horizontal, vertical;
	bool wantsHorizontal, wantsVertical;
	UInt32 scrollTop, scrollLeft;
	bool layingOut;

	DataBrowserItemID lastClickItem;
	UInt32 lastClickTime;
	EventHandlerRef keyHandler;

	// a callback may dispose the control: the state lives until the last call into it returns
	int busy;
	bool disposed;
} Browser;

// What a DataBrowserItemDataRef points to
typedef struct ItemData {
	DataBrowserPropertyID property;
	CFStringRef text;
	IconRef icon;
	SInt32 value, dateTime;
	Boolean boolean;
	ThemeButtonValue buttonValue;
	DataBrowserItemID itemID;
	bool hasText, hasIcon, hasBoolean, hasButtonValue, hasDateTime;
} ItemData;

typedef struct IDList {
	DataBrowserItemID* ids;
	size_t count, capacity;
} IDList;

static void listAppend(IDList* list, DataBrowserItemID id)
{
	if (list->count == list->capacity)
	{
		size_t capacity = list->capacity ? list->capacity * 2 : 16;
		DataBrowserItemID* ids = realloc(list->ids, capacity * sizeof(*ids));

		if (!ids)
			return;
		list->ids = ids;
		list->capacity = capacity;
	}
	list->ids[list->count++] = id;
}

static Browser* browserOf(ControlRef control)
{
	Browser* b = NULL;

	if (!control || GetControlProperty(control, kCreator, kStateTag, sizeof(b), NULL, &b) != noErr)
		return NULL;
	return b;
}

static void retainBrowser(Browser* b)
{
	b->busy++;
}

static void freeNode(Node* n)
{
	for (size_t i = 0; i < n->count; i++)
	{
		freeNode(n->children[i]);
		free(n->children[i]);
	}
	free(n->children);
}

static void releaseBrowser(Browser* b)
{
	if (--b->busy > 0 || !b->disposed)
		return;
	freeNode(&b->root);
	CFRelease(b->nodes);
	for (UInt32 i = 0; i < b->columnCount; i++)
	{
		if (b->columns[i].title)
			CFRelease(b->columns[i].title);
	}
	free(b->columns);
	free(b);
}

static Node* findNode(Browser* b, DataBrowserItemID id)
{
	if (id == kDataBrowserNoItem)
		return &b->root;
	return (Node*) CFDictionaryGetValue(b->nodes, (const void*) (uintptr_t) id);
}

static Column* findColumn(Browser* b, DataBrowserPropertyID property)
{
	for (UInt32 i = 0; i < b->columnCount; i++)
	{
		if (b->columns[i].desc.propertyID == property)
			return &b->columns[i];
	}
	return NULL;
}

// ------------------------------------------------------------------------------------------------
// Callbacks
// ------------------------------------------------------------------------------------------------

static OSStatus callItemData(Browser* b, DataBrowserItemID item, DataBrowserPropertyID property, ItemData* data, Boolean setValue)
{
	DataBrowserItemDataUPP proc = b->callbacks.u.v1.itemDataCallback;

	if (!proc || b->disposed)
		return errDataBrowserPropertyNotSupported;
	return proc(b->control, item, property, data, setValue);
}

static void releaseData(ItemData* data)
{
	if (data->text)
		CFRelease(data->text);
	data->text = NULL;
}

// The value of one of the Boolean properties of an item, with the default the Programming Guide gives
static Boolean itemBoolean(Browser* b, DataBrowserItemID item, DataBrowserPropertyID property, Boolean def)
{
	ItemData data = { .property = property };
	Boolean result = def;

	if (callItemData(b, item, property, &data, false) == noErr && data.hasBoolean)
		result = data.boolean;
	releaseData(&data);
	return result;
}

static void notify(Browser* b, DataBrowserItemID item, DataBrowserItemNotification message)
{
	DataBrowserItemNotificationUPP proc = b->callbacks.u.v1.itemNotificationCallback;

	if (!proc || b->disposed)
		return;
	// A callback made for NewDataBrowserItemNotificationWithItemUPP() takes the item data as well; one without the
	// parameter leaves it alone
	ItemData data = { .itemID = item };

	((DataBrowserItemNotificationWithItemProcPtr) (void*) proc)(b->control, item, message, &data);
	releaseData(&data);
}

// ------------------------------------------------------------------------------------------------
// Rows and geometry
// ------------------------------------------------------------------------------------------------

static void appendRows(Node* n, IDList* rows)
{
	for (size_t i = 0; i < n->count; i++)
	{
		listAppend(rows, n->children[i]->id);
		if (n->children[i]->open)
			appendRows(n->children[i], rows);
	}
}

// The items that have a row, top to bottom; the caller frees the list
static IDList visibleRows(Browser* b)
{
	IDList rows = { 0 };

	appendRows(&b->root, &rows);
	return rows;
}

static long rowOf(const IDList* rows, DataBrowserItemID id)
{
	for (size_t i = 0; i < rows->count; i++)
	{
		if (rows->ids[i] == id)
			return (long) i;
	}
	return -1;
}

static CGFloat columnsWidth(Browser* b)
{
	CGFloat total = 0;

	for (UInt32 i = 0; i < b->columnCount; i++)
		total += b->columns[i].width;
	return total;
}

// The area of the rows and the header, inside the border and beside the scroll bars
static CGRect listArea(Browser* b)
{
	CGRect bounds = CGRectZero;

	HIViewGetBounds(b->control, &bounds);
	CGRect area = CGRectInset(bounds, 1, 1);

	if (b->wantsVertical)
		area.size.width -= kScrollBarThickness;
	if (b->wantsHorizontal)
		area.size.height -= kScrollBarThickness;
	if (area.size.width < 0)
		area.size.width = 0;
	if (area.size.height < 0)
		area.size.height = 0;
	return area;
}

static CGRect bodyArea(Browser* b)
{
	CGRect area = listArea(b);
	CGFloat header = b->headerHeight < area.size.height ? b->headerHeight : area.size.height;

	area.origin.y += header;
	area.size.height -= header;
	return area;
}

static void redraw(Browser* b)
{
	if (!b->disposed)
		HIViewSetNeedsDisplay(b->control, true);
}

static void scrollAction(ControlRef bar, ControlPartCode part);

static void setBar(ControlRef bar, CGRect frame, bool shown, SInt32 max, SInt32 view, SInt32 value)
{
	if (!bar)
		return;
	HIViewSetFrame(bar, &frame);
	HIViewSetVisible(bar, shown);
	if (HIViewGetMaximum(bar) != max)
		HIViewSetMaximum(bar, max);
	if (GetControlViewSize(bar) != view)
		SetControlViewSize(bar, view);
	if (HIViewGetValue(bar) != value)
		HIViewSetValue(bar, value);
}

// Places the scroll bars and keeps the scroll position within the rows and columns
static void layout(Browser* b)
{
	if (b->layingOut || b->disposed)
		return;
	b->layingOut = true;

	CGRect bounds = CGRectZero;

	HIViewGetBounds(b->control, &bounds);

	CGRect body = bodyArea(b), area = listArea(b);
	IDList rows = visibleRows(b);
	CGFloat contentHeight = (CGFloat) rows.count * b->rowHeight;
	CGFloat maxTop = contentHeight - body.size.height;
	CGFloat maxLeft = columnsWidth(b) - body.size.width;

	free(rows.ids);
	if (maxTop < 0)
		maxTop = 0;
	if (maxLeft < 0)
		maxLeft = 0;
	if (b->scrollTop > maxTop)
		b->scrollTop = (UInt32) maxTop;
	if (b->scrollLeft > maxLeft)
		b->scrollLeft = (UInt32) maxLeft;

	bool autoHide = (b->attributes & kDataBrowserAttributeAutoHideScrollBars) != 0;

	setBar(b->vertical, CGRectMake(CGRectGetMaxX(area), area.origin.y, kScrollBarThickness, area.size.height),
		b->wantsVertical && !(autoHide && maxTop == 0), (SInt32) maxTop, (SInt32) body.size.height, b->scrollTop);
	setBar(b->horizontal, CGRectMake(area.origin.x, CGRectGetMaxY(area), area.size.width, kScrollBarThickness),
		b->wantsHorizontal && !(autoHide && maxLeft == 0), (SInt32) maxLeft, (SInt32) body.size.width, b->scrollLeft);
	b->layingOut = false;
}

static void update(Browser* b)
{
	layout(b);
	redraw(b);
}

static void scrollAction(ControlRef bar, ControlPartCode part)
{
	Browser* b = browserOf(HIViewGetSuperview(bar));

	if (!b)
		return;

	bool vertical = bar == b->vertical;
	CGRect body = bodyArea(b);
	SInt32 step = vertical ? b->rowHeight : kIndent;
	SInt32 page = (SInt32) (vertical ? body.size.height : body.size.width);
	SInt32 value = HIViewGetValue(bar);

	switch (part)
	{
		case kControlUpButtonPart: value -= step; break;
		case kControlDownButtonPart: value += step; break;
		case kControlPageUpPart: value -= page; break;
		case kControlPageDownPart: value += page; break;
		default: break;
	}
	HIViewSetValue(bar, value);
	if (vertical)
		b->scrollTop = HIViewGetValue(bar);
	else
		b->scrollLeft = HIViewGetValue(bar);
	redraw(b);
}

static CGFloat columnLeft(Browser* b, UInt32 index)
{
	CGFloat x = listArea(b).origin.x - b->scrollLeft;

	for (UInt32 i = 0; i < index; i++)
		x += b->columns[i].width;
	return x;
}

static int depthOf(const Node* n)
{
	int depth = 0;

	for (n = n->parent; n && n->parent; n = n->parent)
		depth++;
	return depth;
}

// Where the content of a cell starts after the indentation and the disclosure triangle of the disclosure column
static CGFloat cellIndent(Browser* b, const Node* n, const Column* column)
{
	if (column->desc.propertyID != b->disclosureColumn)
		return 0;
	return (depthOf(n) + 1) * kIndent;
}

// ------------------------------------------------------------------------------------------------
// Sorting
// ------------------------------------------------------------------------------------------------

static bool comesBefore(Browser* b, const Node* a, const Node* c)
{
	DataBrowserItemCompareUPP proc = b->callbacks.u.v1.itemCompareCallback;

	if (b->disposed)
		return false;
	if (b->sortOrder == kDataBrowserOrderDecreasing)
		return proc(b->control, c->id, a->id, b->sortProperty);
	return proc(b->control, a->id, c->id, b->sortProperty);
}

static void mergeSort(Browser* b, Node** items, Node** scratch, size_t count)
{
	if (count < 2)
		return;

	size_t half = count / 2, i = 0, j = half, out = 0;

	mergeSort(b, items, scratch, half);
	mergeSort(b, items + half, scratch, count - half);
	while (i < half && j < count)
		scratch[out++] = comesBefore(b, items[j], items[i]) ? items[j++] : items[i++];
	while (i < half)
		scratch[out++] = items[i++];
	// what is left of the second half is in place already
	memcpy(items, scratch, out * sizeof(*items));
}

static void sortChildren(Browser* b, Node* n, bool recurse)
{
	if (b->sortProperty != kDataBrowserItemNoProperty && b->callbacks.u.v1.itemCompareCallback && n->count > 1 &&
		(n == &b->root || itemBoolean(b, n->id, kDataBrowserContainerIsSortableProperty, true)))
	{
		Node** scratch = malloc(n->count * sizeof(*scratch));

		if (scratch)
		{
			mergeSort(b, n->children, scratch, n->count);
			free(scratch);
		}
	}
	if (recurse)
	{
		for (size_t i = 0; i < n->count; i++)
			sortChildren(b, n->children[i], true);
	}
}

// ------------------------------------------------------------------------------------------------
// Selection
// ------------------------------------------------------------------------------------------------

static void collectAll(Node* n, IDList* list)
{
	for (size_t i = 0; i < n->count; i++)
	{
		listAppend(list, n->children[i]->id);
		collectAll(n->children[i], list);
	}
}

// Makes the selection what the marked nodes say: wanted holds the items that are to be selected. All states are changed
// before the program hears of any of them.
static void changeSelection(Browser* b, CFSetRef wanted)
{
	IDList all = { 0 }, off = { 0 }, on = { 0 };

	collectAll(&b->root, &all);
	for (size_t i = 0; i < all.count; i++)
	{
		Node* n = findNode(b, all.ids[i]);
		bool select = CFSetContainsValue(wanted, (const void*) (uintptr_t) n->id);

		if (select == n->selected)
			continue;
		n->selected = select;
		listAppend(select ? &on : &off, n->id);
	}
	free(all.ids);
	if (on.count || off.count)
	{
		redraw(b);
		for (size_t i = 0; i < off.count; i++)
			notify(b, off.ids[i], kDataBrowserItemDeselected);
		for (size_t i = 0; i < on.count; i++)
			notify(b, on.ids[i], kDataBrowserItemSelected);
		notify(b, kDataBrowserNoItem, kDataBrowserSelectionSetChanged);
	}
	free(off.ids);
	free(on.ids);
}

static CFMutableSetRef copySelection(Browser* b)
{
	CFMutableSetRef set = CFSetCreateMutable(NULL, 0, NULL);
	IDList all = { 0 };

	collectAll(&b->root, &all);
	for (size_t i = 0; i < all.count; i++)
	{
		if (findNode(b, all.ids[i])->selected)
			CFSetAddValue(set, (const void*) (uintptr_t) all.ids[i]);
	}
	free(all.ids);
	return set;
}

static void setSelected(Browser* b, CFMutableSetRef set, DataBrowserItemID id, bool select)
{
	const void* key = (const void*) (uintptr_t) id;

	if (!select)
		CFSetRemoveValue(set, key);
	else if (itemBoolean(b, id, kDataBrowserItemIsSelectableProperty, true))
	{
		if (b->flags & kDataBrowserSelectOnlyOne)
			CFSetRemoveAllValues(set);
		CFSetAddValue(set, key);
	}
}

// Selects as a click (or an arrow key) on the item does with these modifiers
static void selectByUser(Browser* b, DataBrowserItemID id, UInt32 modifiers)
{
	CFMutableSetRef set = copySelection(b);
	bool command = (modifiers & cmdKey) != 0;
	bool extend = (modifiers & shiftKey) != 0 || (b->flags & kDataBrowserAlwaysExtendSelection) != 0;

	if (b->flags & kDataBrowserSelectOnlyOne)
		command = extend = false;
	if (command && (b->flags & kDataBrowserNoDisjointSelection))
	{
		command = false;
		extend = true;
	}

	IDList rows = visibleRows(b);
	long from = rowOf(&rows, b->anchor), to = rowOf(&rows, id);

	if (command)
	{
		bool selected = CFSetContainsValue(set, (const void*) (uintptr_t) id);

		if (!selected || CFSetGetCount(set) > 1 || !(b->flags & kDataBrowserNeverEmptySelectionSet))
			setSelected(b, set, id, !selected);
		b->anchor = id;
	}
	else if (extend && from >= 0 && to >= 0)
	{
		CFSetRemoveAllValues(set);
		for (long i = from < to ? from : to; i <= (from < to ? to : from); i++)
			setSelected(b, set, rows.ids[i], true);
	}
	else
	{
		CFSetRemoveAllValues(set);
		setSelected(b, set, id, true);
		b->anchor = id;
	}
	b->lead = id;
	free(rows.ids);
	changeSelection(b, set);
	CFRelease(set);
}

// ------------------------------------------------------------------------------------------------
// Items
// ------------------------------------------------------------------------------------------------

static bool insertChild(Node* parent, Node* child)
{
	if (parent->count == parent->capacity)
	{
		size_t capacity = parent->capacity ? parent->capacity * 2 : 8;
		Node** children = realloc(parent->children, capacity * sizeof(*children));

		if (!children)
			return false;
		parent->children = children;
		parent->capacity = capacity;
	}
	parent->children[parent->count++] = child;
	child->parent = parent;
	return true;
}

// Takes the node and what is below it out of the tree and frees it; removed gets the items, selected the selected ones
static void destroyNode(Browser* b, Node* n, IDList* removed, IDList* selected)
{
	while (n->count)
		destroyNode(b, n->children[n->count - 1], removed, selected);
	for (size_t i = 0; i < n->parent->count; i++)
	{
		if (n->parent->children[i] == n)
		{
			memmove(n->parent->children + i, n->parent->children + i + 1, (n->parent->count - i - 1) * sizeof(Node*));
			n->parent->count--;
			break;
		}
	}
	listAppend(removed, n->id);
	if (n->selected)
		listAppend(selected, n->id);
	CFDictionaryRemoveValue(b->nodes, (const void*) (uintptr_t) n->id);
	free(n->children);
	free(n);
}

static void notifyRemoved(Browser* b, IDList* removed, IDList* selected)
{
	for (size_t i = 0; i < selected->count; i++)
		notify(b, selected->ids[i], kDataBrowserItemDeselected);
	for (size_t i = 0; i < removed->count; i++)
		notify(b, removed->ids[i], kDataBrowserItemRemoved);
	if (selected->count)
		notify(b, kDataBrowserNoItem, kDataBrowserSelectionSetChanged);
	free(removed->ids);
	free(selected->ids);
}

static void removeChildren(Browser* b, Node* n)
{
	IDList removed = { 0 }, selected = { 0 };

	while (n->count)
		destroyNode(b, n->children[n->count - 1], &removed, &selected);
	notifyRemoved(b, &removed, &selected);
}

OSStatus AddDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;

	Node* parent = findNode(b, container);

	if (!parent)
		return errDataBrowserItemNotFound;

	OSStatus status = noErr;
	IDList added = { 0 };

	retainBrowser(b);
	// Without a list of items the browser numbers them from 1, in place of what the container held
	if (!items)
	{
		removeChildren(b, parent);
		parent = findNode(b, container);
	}
	for (ItemCount i = 0; parent && i < numItems; i++)
	{
		DataBrowserItemID id = items ? items[i] : i + 1;
		Node* n = id == kDataBrowserNoItem || findNode(b, id) ? NULL : calloc(1, sizeof(*n));

		if (!n || !insertChild(parent, n))
		{
			free(n);
			status = errDataBrowserItemNotAdded;
			continue;
		}
		n->id = id;
		CFDictionarySetValue(b->nodes, (const void*) (uintptr_t) id, n);
		listAppend(&added, id);
	}
	if (parent && added.count)
		sortChildren(b, parent, false);
	update(b);
	for (size_t i = 0; i < added.count; i++)
		notify(b, added.ids[i], kDataBrowserItemAdded);
	free(added.ids);
	releaseBrowser(b);
	return status;
}

// The items a call names: all children of the container without a list
static OSStatus namedItems(Browser* b, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, IDList* out)
{
	Node* parent = findNode(b, container);

	if (!parent)
		return errDataBrowserItemNotFound;
	if (!items)
	{
		for (size_t i = 0; i < parent->count; i++)
			listAppend(out, parent->children[i]->id);
		return noErr;
	}
	for (ItemCount i = 0; i < numItems; i++)
	{
		Node* n = items[i] == kDataBrowserNoItem ? NULL : findNode(b, items[i]);

		if (!n || n->parent != parent)
			return errDataBrowserItemNotFound;
		listAppend(out, items[i]);
	}
	return noErr;
}

OSStatus RemoveDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;

	IDList named = { 0 }, removed = { 0 }, selected = { 0 };
	OSStatus status = namedItems(b, container, numItems, items, &named);

	if (status == noErr)
	{
		retainBrowser(b);
		for (size_t i = 0; i < named.count; i++)
		{
			Node* n = findNode(b, named.ids[i]);

			if (n)
				destroyNode(b, n, &removed, &selected);
		}
		update(b);
		notifyRemoved(b, &removed, &selected);
		releaseBrowser(b);
	}
	free(named.ids);
	return status;
}

OSStatus UpdateDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty, DataBrowserPropertyID propertyID)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;

	IDList named = { 0 };
	OSStatus status = namedItems(b, container, numItems, items, &named);

	free(named.ids);
	if (status != noErr)
		return status;
	retainBrowser(b);
	if (propertyID == kDataBrowserItemNoProperty || propertyID == b->sortProperty)
		sortChildren(b, findNode(b, container), false);
	update(b);
	releaseBrowser(b);
	return noErr;
}

static bool matchesState(const Node* n, DataBrowserItemState state)
{
	DataBrowserItemState own = (n->selected ? kDataBrowserItemIsSelected : 0) | (n->open ? kDataBrowserContainerIsOpen : 0);

	if (state == kDataBrowserItemAnyState)
		return true;
	return state == kDataBrowserItemNoState ? own == 0 : (own & state) == state;
}

static void collectMatching(Node* n, Boolean recurse, DataBrowserItemState state, IDList* out)
{
	for (size_t i = 0; i < n->count; i++)
	{
		if (matchesState(n->children[i], state))
			listAppend(out, n->children[i]->id);
		if (recurse)
			collectMatching(n->children[i], recurse, state, out);
	}
}

OSStatus GetDataBrowserItems(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, Handle items)
{
	Browser* b = browserOf(browser);

	if (!b || !items)
		return paramErr;

	Node* n = findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;

	IDList list = { 0 };

	collectMatching(n, recurse, state, &list);
	SetHandleSize(items, list.count * sizeof(DataBrowserItemID));

	OSStatus status = GetHandleSize(items) == (long) (list.count * sizeof(DataBrowserItemID)) ? noErr : memFullErr;

	if (status == noErr && list.count)
		memcpy(*items, list.ids, list.count * sizeof(DataBrowserItemID));
	free(list.ids);
	return status;
}

OSStatus GetDataBrowserItemCount(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, ItemCount* numItems)
{
	Browser* b = browserOf(browser);

	if (!b || !numItems)
		return paramErr;

	Node* n = findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;

	IDList list = { 0 };

	collectMatching(n, recurse, state, &list);
	*numItems = list.count;
	free(list.ids);
	return noErr;
}

OSStatus ForEachDataBrowserItem(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, DataBrowserItemUPP callback, void* clientData)
{
	Browser* b = browserOf(browser);

	if (!b || !callback)
		return paramErr;

	Node* n = findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;

	IDList list = { 0 };

	retainBrowser(b);
	collectMatching(n, recurse, state, &list);
	for (size_t i = 0; i < list.count && !b->disposed; i++)
	{
		n = findNode(b, list.ids[i]);
		if (n)
			callback(list.ids[i], (n->selected ? kDataBrowserItemIsSelected : 0) | (n->open ? kDataBrowserContainerIsOpen : 0), clientData);
	}
	releaseBrowser(b);
	free(list.ids);
	return noErr;
}

OSStatus GetDataBrowserItemState(ControlRef browser, DataBrowserItemID item, DataBrowserItemState* state)
{
	Browser* b = browserOf(browser);

	if (!b || !state)
		return paramErr;

	Node* n = item == kDataBrowserNoItem ? NULL : findNode(b, item);

	if (!n)
		return errDataBrowserItemNotFound;
	*state = (n->selected ? kDataBrowserItemIsSelected : 0) | (n->open ? kDataBrowserContainerIsOpen : 0);
	return noErr;
}

Boolean IsDataBrowserItemSelected(ControlRef browser, DataBrowserItemID item)
{
	DataBrowserItemState state;

	return GetDataBrowserItemState(browser, item, &state) == noErr && (state & kDataBrowserItemIsSelected);
}

OSStatus SetDataBrowserSelectedItems(ControlRef browser, ItemCount numItems, const DataBrowserItemID* items, DataBrowserSetOption operation)
{
	Browser* b = browserOf(browser);

	if (!b || (numItems && !items) || operation > kDataBrowserItemsRemove)
		return paramErr;
	for (ItemCount i = 0; i < numItems; i++)
	{
		if (items[i] == kDataBrowserNoItem || !findNode(b, items[i]))
			return errDataBrowserItemNotFound;
	}
	retainBrowser(b);

	CFMutableSetRef set = copySelection(b);

	if (operation == kDataBrowserItemsAssign)
		CFSetRemoveAllValues(set);
	for (ItemCount i = 0; i < numItems; i++)
	{
		bool select = operation != kDataBrowserItemsRemove;

		if (operation == kDataBrowserItemsToggle)
			select = !CFSetContainsValue(set, (const void*) (uintptr_t) items[i]);
		setSelected(b, set, items[i], select);
	}
	if (numItems)
		b->anchor = b->lead = items[0];
	changeSelection(b, set);
	CFRelease(set);
	releaseBrowser(b);
	return noErr;
}

OSStatus GetDataBrowserSelectionAnchor(ControlRef browser, DataBrowserItemID* first, DataBrowserItemID* last)
{
	Browser* b = browserOf(browser);

	if (!b || !first || !last)
		return paramErr;

	IDList rows = visibleRows(b);

	*first = *last = kDataBrowserNoItem;
	for (size_t i = 0; i < rows.count; i++)
	{
		if (!findNode(b, rows.ids[i])->selected)
			continue;
		if (*first == kDataBrowserNoItem)
			*first = rows.ids[i];
		*last = rows.ids[i];
	}
	free(rows.ids);
	return noErr;
}

// Scrolls the item into view
static void reveal(Browser* b, DataBrowserItemID item, bool center)
{
	IDList rows = visibleRows(b);
	long row = rowOf(&rows, item);

	free(rows.ids);
	if (row < 0)
		return;

	CGFloat height = bodyArea(b).size.height;
	CGFloat top = (CGFloat) row * b->rowHeight;
	CGFloat scroll = b->scrollTop;

	if (center)
		scroll = top - (height - b->rowHeight) / 2;
	else if (top < scroll)
		scroll = top;
	else if (top + b->rowHeight > scroll + height)
		scroll = top + b->rowHeight - height;
	b->scrollTop = scroll > 0 ? (UInt32) scroll : 0;
	update(b);
}

OSStatus RevealDataBrowserItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID propertyID, DataBrowserRevealOptions options)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	if (item == kDataBrowserNoItem || !findNode(b, item))
		return errDataBrowserItemNotFound;
	if (propertyID != kDataBrowserItemNoProperty && !findColumn(b, propertyID))
		return errDataBrowserPropertyNotFound;
	retainBrowser(b);
	reveal(b, item, (options & kDataBrowserRevealAndCenterInView) != 0);
	// The option that keeps the selection as it is implies that revealing selects otherwise
	if (!(options & kDataBrowserRevealWithoutSelecting))
		SetDataBrowserSelectedItems(browser, 1, &item, kDataBrowserItemsAssign);
	releaseBrowser(b);
	return noErr;
}

static OSStatus openContainer(Browser* b, DataBrowserItemID container)
{
	Node* n = container == kDataBrowserNoItem ? NULL : findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;
	if (n->open)
		return noErr;
	if (!itemBoolean(b, container, kDataBrowserItemIsContainerProperty, false) ||
		!itemBoolean(b, container, kDataBrowserContainerIsOpenableProperty, true))
		return paramErr;
	n = findNode(b, container);
	if (!n)
		return errDataBrowserItemNotFound;
	n->open = true;
	update(b);
	// the program adds the contents of the container when it hears that it was opened
	notify(b, container, kDataBrowserContainerOpened);
	return noErr;
}

static OSStatus closeContainer(Browser* b, DataBrowserItemID container)
{
	Node* n = container == kDataBrowserNoItem ? NULL : findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;
	if (!n->open)
		return noErr;
	if (!itemBoolean(b, container, kDataBrowserContainerIsClosableProperty, true))
		return paramErr;
	notify(b, container, kDataBrowserContainerClosing);
	n = findNode(b, container);
	if (!n)
		return noErr;
	n->open = false;
	// The browser takes care of closing: the program adds the contents again when the container is next opened
	// (Data Browser Programming Guide, "Displaying Hierarchical Data in a List View")
	removeChildren(b, n);
	update(b);
	notify(b, container, kDataBrowserContainerClosed);
	return noErr;
}

OSStatus OpenDataBrowserContainer(ControlRef browser, DataBrowserItemID container)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	retainBrowser(b);
	OSStatus status = openContainer(b, container);
	releaseBrowser(b);
	return status;
}

OSStatus CloseDataBrowserContainer(ControlRef browser, DataBrowserItemID container)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	retainBrowser(b);
	OSStatus status = closeContainer(b, container);
	releaseBrowser(b);
	return status;
}

static OSStatus sortContainer(Browser* b, DataBrowserItemID container, bool recurse)
{
	Node* n = findNode(b, container);

	if (!n)
		return errDataBrowserItemNotFound;
	notify(b, container, kDataBrowserContainerSorting);
	n = findNode(b, container);
	if (n)
		sortChildren(b, n, recurse);
	update(b);
	notify(b, container, kDataBrowserContainerSorted);
	return noErr;
}

OSStatus SortDataBrowserContainer(ControlRef browser, DataBrowserItemID container, Boolean children)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	retainBrowser(b);
	OSStatus status = sortContainer(b, container, children);
	releaseBrowser(b);
	return status;
}

OSStatus SetDataBrowserSortProperty(ControlRef browser, DataBrowserPropertyID property)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	if (property != kDataBrowserItemNoProperty && !findColumn(b, property))
		return errDataBrowserPropertyNotFound;
	retainBrowser(b);
	b->sortProperty = property;
	sortContainer(b, kDataBrowserNoItem, true);
	releaseBrowser(b);
	return noErr;
}

OSStatus GetDataBrowserSortProperty(ControlRef browser, DataBrowserPropertyID* property)
{
	Browser* b = browserOf(browser);

	if (!b || !property)
		return paramErr;
	*property = b->sortProperty;
	return noErr;
}

OSStatus SetDataBrowserSortOrder(ControlRef browser, DataBrowserSortOrder order)
{
	Browser* b = browserOf(browser);

	if (!b || order > kDataBrowserOrderDecreasing)
		return paramErr;
	retainBrowser(b);
	b->sortOrder = order;
	sortContainer(b, kDataBrowserNoItem, true);
	releaseBrowser(b);
	return noErr;
}

OSStatus GetDataBrowserSortOrder(ControlRef browser, DataBrowserSortOrder* order)
{
	Browser* b = browserOf(browser);

	if (!b || !order)
		return paramErr;
	*order = b->sortOrder;
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Drawing
// ------------------------------------------------------------------------------------------------

static void drawLine(CGContextRef ctx, CFStringRef text, CGRect r, bool white, bool centered)
{
	if (!text || r.size.width <= 0)
		return;

	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 12, NULL);
	CGColorRef color = CGColorCreateGenericRGB(white ? 1 : 0, white ? 1 : 0, white ? 1 : 0, 1);
	const void* keys[] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
	const void* values[] = { font, color };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef string = CFAttributedStringCreate(NULL, text, attributes);
	CTLineRef line = CTLineCreateWithAttributedString(string);
	CTLineRef token = NULL, shown = NULL;
	double width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);

	if (width > r.size.width)
	{
		CFAttributedStringRef dots = CFAttributedStringCreate(NULL, DARLING_CFSTR("\u2026"), attributes);

		token = CTLineCreateWithAttributedString(dots);
		shown = CTLineCreateTruncatedLine(line, r.size.width, kCTLineTruncationEnd, token);
		CFRelease(dots);
		width = r.size.width;
	}
	CGContextSaveGState(ctx);
	CGContextClipToRect(ctx, r);
	CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
	CGContextSetTextPosition(ctx, r.origin.x + (centered ? (r.size.width - width) / 2 : 0), r.origin.y + r.size.height / 2 + 4);
	CTLineDraw(shown ? shown : line, ctx);
	CGContextRestoreGState(ctx);
	if (shown)
		CFRelease(shown);
	if (token)
		CFRelease(token);
	CFRelease(line);
	CFRelease(string);
	CFRelease(attributes);
	CGColorRelease(color);
	CFRelease(font);
}

static void drawIcon(CGContextRef ctx, IconRef icon, CGRect r)
{
	CGContextSaveGState(ctx);
	CGContextTranslateCTM(ctx, 0, CGRectGetMaxY(r));
	CGContextScaleCTM(ctx, 1, -1);

	CGRect upright = CGRectMake(r.origin.x, 0, r.size.width, r.size.height);

	PlotIconRefInContext(ctx, &upright, kAlignNone, kTransformNone, NULL, kPlotIconRefNormalFlags, icon);
	CGContextRestoreGState(ctx);
}

static CFStringRef copyDateText(const Column* column, SInt32 seconds)
{
	DataBrowserPropertyFlags flags = column->desc.propertyFlags;
	CFDateFormatterStyle date = flags & kDataBrowserDateTimeTimeOnly ? kCFDateFormatterNoStyle : kCFDateFormatterShortStyle;
	CFDateFormatterStyle time = flags & kDataBrowserDateTimeDateOnly ? kCFDateFormatterNoStyle :
		(flags & kDataBrowserDateTimeSecondsToo ? kCFDateFormatterMediumStyle : kCFDateFormatterShortStyle);
	CFLocaleRef locale = CFLocaleCopyCurrent();
	CFDateFormatterRef formatter = CFDateFormatterCreate(NULL, locale, date, time);
	// the classic date and time is in local time: it is shown as it is
	CFTimeZoneRef gmt = CFTimeZoneCreateWithTimeIntervalFromGMT(NULL, 0);

	CFDateFormatterSetProperty(formatter, kCFDateFormatterTimeZone, gmt);

	CFStringRef text = CFDateFormatterCreateStringWithAbsoluteTime(NULL, formatter, (double) (UInt32) seconds - kSecondsFrom1904To2001);

	CFRelease(gmt);
	CFRelease(formatter);
	CFRelease(locale);
	return text;
}

static void drawTriangle(CGContextRef ctx, CGRect r, bool open)
{
	CGFloat x = CGRectGetMidX(r), y = CGRectGetMidY(r);

	CGContextBeginPath(ctx);
	if (open)
	{
		CGContextMoveToPoint(ctx, x - 4, y - 3);
		CGContextAddLineToPoint(ctx, x + 4, y - 3);
		CGContextAddLineToPoint(ctx, x, y + 4);
	}
	else
	{
		CGContextMoveToPoint(ctx, x - 3, y - 4);
		CGContextAddLineToPoint(ctx, x + 4, y);
		CGContextAddLineToPoint(ctx, x - 3, y + 4);
	}
	CGContextClosePath(ctx);
	CGContextSetRGBFillColor(ctx, 0.4, 0.4, 0.4, 1);
	CGContextFillPath(ctx);
}

static void drawCell(Browser* b, CGContextRef ctx, DataBrowserItemID item, const Column* column, CGRect cell, bool selected)
{
	Node* n = findNode(b, item);

	if (!n)
		return;

	CGFloat indent = cellIndent(b, n, column);

	if (column->desc.propertyID == b->disclosureColumn)
	{
		bool open = n->open;

		if (itemBoolean(b, item, kDataBrowserItemIsContainerProperty, false))
			drawTriangle(ctx, CGRectMake(cell.origin.x + indent - kIndent, cell.origin.y, kIndent, cell.size.height), open);
	}
	cell.origin.x += indent + 4;
	cell.size.width -= indent + 8;

	ItemData data = { .property = column->desc.propertyID };

	if (callItemData(b, item, column->desc.propertyID, &data, false) != noErr)
	{
		releaseData(&data);
		return;
	}
	switch (column->desc.propertyType)
	{
		case kDataBrowserTextType:
			drawLine(ctx, data.text, cell, selected, false);
			break;
		case kDataBrowserIconType:
		case kDataBrowserIconAndTextType:
			if (data.hasIcon && data.icon)
				drawIcon(ctx, data.icon, CGRectMake(cell.origin.x, cell.origin.y + (cell.size.height - 16) / 2, 16, 16));
			if (column->desc.propertyType == kDataBrowserIconAndTextType)
			{
				cell.origin.x += 20;
				cell.size.width -= 20;
				drawLine(ctx, data.text, cell, selected, false);
			}
			break;
		case kDataBrowserCheckboxType:
		{
			HIThemeButtonDrawInfo info = { 0, kThemeStateActive, kThemeCheckBox, data.buttonValue, kThemeAdornmentNone };
			CGRect box = CGRectMake(CGRectGetMidX(cell) - 7, CGRectGetMidY(cell) - 7, 14, 14);

			HIThemeDrawButton(&box, &info, ctx, kHIThemeOrientationNormal, NULL);
			break;
		}
		case kDataBrowserDateTimeType:
			if (data.hasDateTime)
			{
				CFStringRef text = copyDateText(column, data.dateTime);

				drawLine(ctx, text, cell, selected, false);
				if (text)
					CFRelease(text);
			}
			break;
		default:
			break;
	}
	releaseData(&data);
}

static void draw(Browser* b, CGContextRef ctx)
{
	CGRect bounds = CGRectZero;

	HIViewGetBounds(b->control, &bounds);

	CGRect area = listArea(b), body = bodyArea(b);

	CGContextSaveGState(ctx);
	CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
	CGContextFillRect(ctx, bounds);
	CGContextClipToRect(ctx, area);

	// the header buttons
	for (UInt32 i = 0; i < b->columnCount && b->headerHeight; i++)
	{
		const Column* column = &b->columns[i];
		bool sorted = column->desc.propertyID == b->sortProperty && b->sortProperty != kDataBrowserItemNoProperty;
		ThemeButtonAdornment adornment = sorted ?
			(b->sortOrder == kDataBrowserOrderDecreasing ? kThemeAdornmentNone : kThemeAdornmentHeaderButtonSortUp) :
			kThemeAdornmentHeaderButtonNoSortArrow;
		HIThemeButtonDrawInfo info = { 0, kThemeStateActive, kThemeListHeaderButton, sorted ? kThemeButtonOn : kThemeButtonOff, adornment };
		CGRect header = CGRectMake(columnLeft(b, i), area.origin.y, column->width, b->headerHeight);

		HIThemeDrawButton(&header, &info, ctx, kHIThemeOrientationNormal, NULL);
		header.origin.x += 4;
		header.size.width -= sorted ? 18 : 8;
		drawLine(ctx, column->title, header, false, false);
	}

	CGContextClipToRect(ctx, body);

	IDList rows = visibleRows(b);
	long first = b->scrollTop / b->rowHeight;

	for (long row = first; row * (long) b->rowHeight < (long) (b->scrollTop + body.size.height) && !b->disposed; row++)
	{
		CGRect line = CGRectMake(body.origin.x, body.origin.y + row * (long) b->rowHeight - (long) b->scrollTop, body.size.width, b->rowHeight);
		Node* n = row < (long) rows.count ? findNode(b, rows.ids[row]) : NULL;
		bool selected = n && n->selected;

		if (selected)
			CGContextSetRGBFillColor(ctx, 0.22, 0.46, 0.84, 1);
		else if ((b->attributes & kDataBrowserAttributeListViewAlternatingRowColors) && (row & 1))
			CGContextSetRGBFillColor(ctx, 0.93, 0.95, 0.98, 1);
		else
			CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
		CGContextFillRect(ctx, line);
		for (UInt32 i = 0; n && i < b->columnCount; i++)
			drawCell(b, ctx, rows.ids[row], &b->columns[i], CGRectMake(columnLeft(b, i), line.origin.y, b->columns[i].width, line.size.height), selected);
	}
	free(rows.ids);
	if (b->attributes & kDataBrowserAttributeListViewDrawColumnDividers)
	{
		CGContextSetRGBFillColor(ctx, 0.8, 0.8, 0.8, 1);
		for (UInt32 i = 1; i <= b->columnCount; i++)
			CGContextFillRect(ctx, CGRectMake(columnLeft(b, i) - 1, body.origin.y, 1, body.size.height));
	}
	CGContextRestoreGState(ctx);
	CGContextSaveGState(ctx);
	CGContextSetRGBStrokeColor(ctx, 0.55, 0.55, 0.55, 1);
	CGContextSetLineWidth(ctx, 1);
	CGContextStrokeRect(ctx, CGRectInset(bounds, 0.5, 0.5));
	CGContextRestoreGState(ctx);
}

// ------------------------------------------------------------------------------------------------
// Mouse and keys
// ------------------------------------------------------------------------------------------------

static void clickHeader(Browser* b, UInt32 index)
{
	const Column* column = &b->columns[index];
	DataBrowserPropertyID property = column->desc.propertyID;

	if (!(column->desc.propertyFlags & kDataBrowserListViewSortableColumn))
		return;
	// A click on the column that sorts turns the order around
	if (property == b->sortProperty)
		b->sortOrder = b->sortOrder == kDataBrowserOrderDecreasing ? kDataBrowserOrderIncreasing : kDataBrowserOrderDecreasing;
	else
	{
		b->sortProperty = property;
		b->sortOrder = column->initialOrder == kDataBrowserOrderDecreasing ? kDataBrowserOrderDecreasing : kDataBrowserOrderIncreasing;
	}
	sortContainer(b, kDataBrowserNoItem, true);
	notify(b, kDataBrowserNoItem, kDataBrowserUserStateChanged);
}

// A click on the check box of an editable item gives the program the other value
static void clickCheckbox(Browser* b, DataBrowserItemID item, const Column* column)
{
	DataBrowserPropertyID property = column->desc.propertyID;

	if (!(column->desc.propertyFlags & kDataBrowserPropertyIsMutable) || !itemBoolean(b, item, kDataBrowserItemIsEditableProperty, false))
		return;

	ItemData data = { .property = property };

	if (callItemData(b, item, property, &data, false) == noErr)
	{
		data.buttonValue = data.buttonValue == kThemeButtonOn ? kThemeButtonOff : kThemeButtonOn;
		data.hasButtonValue = true;
		callItemData(b, item, property, &data, true);
		redraw(b);
	}
	releaseData(&data);
}

static void click(Browser* b, CGPoint p, UInt32 modifiers)
{
	CGRect area = listArea(b), body = bodyArea(b);
	long column = -1;

	if (!CGRectContainsPoint(area, p))
		return;
	for (UInt32 i = 0; i < b->columnCount; i++)
	{
		if (p.x >= columnLeft(b, i) && p.x < columnLeft(b, i) + b->columns[i].width)
			column = i;
	}
	if (p.y < body.origin.y)
	{
		// the header button acts when the mouse is released over it
		if (StillDown())
		{
			Point where;
			MouseTrackingResult result = 0;

			while (TrackMouseLocation(NULL, &where, &result) == noErr && result != kMouseTrackingMouseUp)
				;
		}
		if (column >= 0)
			clickHeader(b, column);
		return;
	}

	IDList rows = visibleRows(b);
	long row = (long) ((p.y - body.origin.y + b->scrollTop) / b->rowHeight);
	DataBrowserItemID item = row >= 0 && row < (long) rows.count ? rows.ids[row] : kDataBrowserNoItem;

	free(rows.ids);
	if (item == kDataBrowserNoItem)
	{
		if (!(b->flags & kDataBrowserNeverEmptySelectionSet))
			SetDataBrowserSelectedItems(b->control, 0, NULL, kDataBrowserItemsAssign);
		return;
	}

	if (column >= 0)
	{
		const Column* c = &b->columns[column];
		Node* n = findNode(b, item);
		CGFloat indent = cellIndent(b, n, c);
		CGFloat x = p.x - columnLeft(b, column);

		if (c->desc.propertyID == b->disclosureColumn && x >= indent - kIndent && x < indent &&
			itemBoolean(b, item, kDataBrowserItemIsContainerProperty, false))
		{
			n = findNode(b, item);
			if (!n)
				return;
			if ((n->open ? closeContainer(b, item) : openContainer(b, item)) == noErr)
				notify(b, item, kDataBrowserUserToggledContainer);
			return;
		}
	}
	selectByUser(b, item, modifiers);
	if (b->disposed || !findNode(b, item))
		return;
	if (column >= 0 && b->columns[column].desc.propertyType == kDataBrowserCheckboxType)
		clickCheckbox(b, item, &b->columns[column]);

	UInt32 now = TickCount();
	bool twice = item == b->lastClickItem && now - b->lastClickTime <= GetDblTime();

	b->lastClickItem = twice ? kDataBrowserNoItem : item;
	b->lastClickTime = now;
	if (twice && findNode(b, item))
		notify(b, item, kDataBrowserItemDoubleClicked);
}

static OSStatus browserHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	Browser* b = userData;
	OSStatus result = eventNotHandledErr;

	retainBrowser(b);
	switch (GetEventKind(event))
	{
		case kEventControlDraw:
		{
			CGContextRef ctx = NULL;

			if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL, sizeof(ctx), NULL, &ctx) == noErr && ctx)
			{
				draw(b, ctx);
				result = noErr;
			}
			break;
		}
		case kEventControlHitTest:
		{
			CGPoint p;
			CGRect bounds = CGRectZero;

			if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(p), NULL, &p) == noErr)
			{
				HIViewGetBounds(b->control, &bounds);

				ControlPartCode part = CGRectContainsPoint(bounds, p) ? kBrowserPart : kControlNoPart;

				SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
				result = noErr;
			}
			break;
		}
		case kEventControlClick:
		{
			CGPoint p;
			UInt32 modifiers = 0;

			if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(p), NULL, &p) != noErr)
				break;
			GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
			result = noErr;
			if (!IsControlEnabled(b->control))
				break;

			ControlPartCode part = kBrowserPart;

			SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
			if (GetControlOwner(b->control))
				SetKeyboardFocus(GetControlOwner(b->control), b->control, kBrowserPart);
			click(b, p, modifiers);
			break;
		}
		case kEventControlBoundsChanged:
			layout(b);
			break;
		case kEventControlDispose:
			if (b->keyHandler)
				RemoveEventHandler(b->keyHandler);
			b->keyHandler = NULL;
			RemoveControlProperty(b->control, kCreator, kStateTag);
			b->disposed = true;
			break;
	}
	releaseBrowser(b);
	return result;
}

// The up and down arrows move the selection of the browser that has the keyboard focus
static OSStatus keyHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	Browser* b = userData;
	ControlRef focus = NULL;
	char character = 0;
	UInt32 modifiers = 0;

	if (GetKeyboardFocus(GetControlOwner(b->control), &focus) != noErr || focus != b->control || !IsControlEnabled(b->control))
		return eventNotHandledErr;
	GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(character), NULL, &character);
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	if ((character != kUpArrowCharCode && character != kDownArrowCharCode) || (modifiers & cmdKey))
		return eventNotHandledErr;

	retainBrowser(b);

	IDList rows = visibleRows(b);

	if (rows.count)
	{
		long row = rowOf(&rows, b->lead);

		if (row < 0)
			row = character == kUpArrowCharCode ? (long) rows.count - 1 : 0;
		else
			row += character == kUpArrowCharCode ? -1 : 1;
		if (row < 0)
			row = 0;
		if (row >= (long) rows.count)
			row = (long) rows.count - 1;

		DataBrowserItemID item = rows.ids[row];

		selectByUser(b, item, modifiers);
		if (!b->disposed)
			reveal(b, item, false);
	}
	free(rows.ids);
	releaseBrowser(b);
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// The control
// ------------------------------------------------------------------------------------------------

static ControlRef newScrollBar(ControlRef browser)
{
	Rect r = { 0, 0, kScrollBarThickness, kScrollBarThickness };
	ControlRef bar = NULL;

	if (CreateScrollBarControl(GetControlOwner(browser), &r, 0, 0, 0, 0, true, scrollAction, &bar) != noErr)
		return NULL;
	HIViewRemoveFromSuperview(bar);
	HIViewAddSubview(browser, bar);
	return bar;
}

OSStatus CreateDataBrowserControl(WindowRef window, const Rect* boundsRect, DataBrowserViewStyle style, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (style == kDataBrowserColumnView)
		return unimpErr;
	if (style != kDataBrowserListView)
		return paramErr;

	Browser* b = calloc(1, sizeof(*b));

	if (!b)
		return memFullErr;

	ControlRef control;
	OSStatus status = _HIControlsCreateDataBrowser(window, boundsRect, &control);

	if (status != noErr)
	{
		free(b);
		return status;
	}
	b->control = control;
	b->style = style;
	b->nodes = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
	b->rowHeight = kDefaultRowHeight;
	b->headerHeight = kDefaultHeaderHeight;
	b->columnWidth = kDefaultColumnWidth;
	b->sortOrder = kDataBrowserOrderIncreasing;
	b->wantsHorizontal = b->wantsVertical = true;
	SetControlProperty(control, kCreator, kStateTag, sizeof(b), &b);

	static const EventTypeSpec types[] = {
		{ kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlHitTest },
		{ kEventClassControl, kEventControlClick },
		{ kEventClassControl, kEventControlBoundsChanged },
		{ kEventClassControl, kEventControlDispose },
	};
	static const EventTypeSpec keys[] = {
		{ kEventClassKeyboard, kEventRawKeyDown },
		{ kEventClassKeyboard, kEventRawKeyRepeat },
	};

	InstallEventHandler(GetControlEventTarget(control), browserHandler, sizeof(types) / sizeof(types[0]), types, b, NULL);
	if (window)
		InstallEventHandler(GetWindowEventTarget(window), keyHandler, sizeof(keys) / sizeof(keys[0]), keys, b, &b->keyHandler);
	b->vertical = newScrollBar(control);
	b->horizontal = newScrollBar(control);
	update(b);
	*outControl = control;
	return noErr;
}

OSStatus GetDataBrowserViewStyle(ControlRef browser, DataBrowserViewStyle* style)
{
	Browser* b = browserOf(browser);

	if (!b || !style)
		return paramErr;
	*style = b->style;
	return noErr;
}

OSStatus SetDataBrowserViewStyle(ControlRef browser, DataBrowserViewStyle style)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	if (style == kDataBrowserColumnView)
		return unimpErr;
	return style == kDataBrowserListView ? noErr : paramErr;
}

OSStatus DataBrowserChangeAttributes(ControlRef browser, OptionBits set, OptionBits clear)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->attributes = (b->attributes | set) & ~clear;
	update(b);
	return noErr;
}

OSStatus DataBrowserGetAttributes(ControlRef browser, OptionBits* attributes)
{
	Browser* b = browserOf(browser);

	if (!b || !attributes)
		return paramErr;
	*attributes = b->attributes;
	return noErr;
}

OSStatus InitDataBrowserCallbacks(DataBrowserCallbacks* callbacks)
{
	if (!callbacks || callbacks->version != kDataBrowserLatestCallbacks)
		return paramErr;
	memset(&callbacks->u, 0, sizeof(callbacks->u));
	return noErr;
}

OSStatus GetDataBrowserCallbacks(ControlRef browser, DataBrowserCallbacks* callbacks)
{
	Browser* b = browserOf(browser);

	if (!b || !callbacks || callbacks->version != kDataBrowserLatestCallbacks)
		return paramErr;
	callbacks->u = b->callbacks.u;
	return noErr;
}

OSStatus SetDataBrowserCallbacks(ControlRef browser, const DataBrowserCallbacks* callbacks)
{
	Browser* b = browserOf(browser);

	if (!b || !callbacks || callbacks->version != kDataBrowserLatestCallbacks)
		return paramErr;
	b->callbacks = *callbacks;
	redraw(b);
	return noErr;
}

OSStatus SetDataBrowserSelectionFlags(ControlRef browser, DataBrowserSelectionFlags flags)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->flags = flags;
	return noErr;
}

OSStatus GetDataBrowserSelectionFlags(ControlRef browser, DataBrowserSelectionFlags* flags)
{
	Browser* b = browserOf(browser);

	if (!b || !flags)
		return paramErr;
	*flags = b->flags;
	return noErr;
}

OSStatus SetDataBrowserScrollPosition(ControlRef browser, UInt32 top, UInt32 left)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->scrollTop = top;
	b->scrollLeft = left;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserScrollPosition(ControlRef browser, UInt32* top, UInt32* left)
{
	Browser* b = browserOf(browser);

	if (!b || !top || !left)
		return paramErr;
	*top = b->scrollTop;
	*left = b->scrollLeft;
	return noErr;
}

OSStatus SetDataBrowserHasScrollBars(ControlRef browser, Boolean horiz, Boolean vert)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->wantsHorizontal = horiz;
	b->wantsVertical = vert;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserHasScrollBars(ControlRef browser, Boolean* horiz, Boolean* vert)
{
	Browser* b = browserOf(browser);

	if (!b || !horiz || !vert)
		return paramErr;
	*horiz = b->wantsHorizontal;
	*vert = b->wantsVertical;
	return noErr;
}

OSStatus GetDataBrowserItemPartBounds(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property, DataBrowserPropertyPart part, Rect* bounds)
{
	Browser* b = browserOf(browser);

	if (!b || !bounds)
		return paramErr;

	Node* n = item == kDataBrowserNoItem ? NULL : findNode(b, item);
	Column* column = findColumn(b, property);
	IDList rows = visibleRows(b);
	long row = rowOf(&rows, item);

	free(rows.ids);
	if (!n || row < 0)
		return errDataBrowserItemNotFound;
	if (!column)
		return errDataBrowserPropertyNotFound;

	CGRect body = bodyArea(b);
	CGRect r = CGRectMake(columnLeft(b, column - b->columns), body.origin.y + row * (long) b->rowHeight - (long) b->scrollTop,
		column->width, b->rowHeight);
	CGFloat indent = cellIndent(b, n, column);

	switch (part)
	{
		case kDataBrowserPropertyEnclosingPart:
			break;
		case kDataBrowserPropertyDisclosurePart:
			if (property != b->disclosureColumn)
				return errDataBrowserInvalidPropertyPart;
			r = CGRectMake(r.origin.x + indent - kIndent, r.origin.y, kIndent, r.size.height);
			break;
		case kDataBrowserPropertyContentPart:
		case kDataBrowserPropertyTextPart:
			r.origin.x += indent;
			r.size.width -= indent;
			if (part == kDataBrowserPropertyTextPart && column->desc.propertyType == kDataBrowserIconAndTextType)
			{
				r.origin.x += 24;
				r.size.width -= 24;
			}
			break;
		case kDataBrowserPropertyIconPart:
			r = CGRectMake(r.origin.x + indent + 4, r.origin.y + (r.size.height - 16) / 2, 16, 16);
			break;
		case kDataBrowserPropertyCheckboxPart:
			r = CGRectMake(CGRectGetMidX(r) - 7, CGRectGetMidY(r) - 7, 14, 14);
			break;
		default:
			return errDataBrowserInvalidPropertyPart;
	}

	// into the coordinates of the window's content
	WindowRef window = GetControlOwner(browser);

	if (window)
	{
		HIViewRef content = NULL;

		if (HIViewFindByID(HIViewGetRoot(window), kHIViewWindowContentID, &content) != noErr)
			content = HIViewGetRoot(window);
		HIViewConvertRect(&r, browser, content);
	}
	bounds->left = (short) r.origin.x;
	bounds->top = (short) r.origin.y;
	bounds->right = (short) (r.origin.x + r.size.width);
	bounds->bottom = (short) (r.origin.y + r.size.height);
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Columns and rows
// ------------------------------------------------------------------------------------------------

static UInt16 clampWidth(const Column* column, UInt16 width)
{
	if (column->maxWidth && width > column->maxWidth)
		width = column->maxWidth;
	return width < column->minWidth ? column->minWidth : width;
}

OSStatus AddDataBrowserListViewColumn(ControlRef browser, DataBrowserListViewColumnDesc* desc, DataBrowserTableViewColumnIndex position)
{
	Browser* b = browserOf(browser);

	if (!b || !desc || desc->headerBtnDesc.version != kDataBrowserListViewLatestHeaderDesc ||
		findColumn(b, desc->propertyDesc.propertyID))
		return paramErr;

	Column* columns = realloc(b->columns, (b->columnCount + 1) * sizeof(*columns));

	if (!columns)
		return memFullErr;
	b->columns = columns;
	if (position > b->columnCount)
		position = b->columnCount;
	memmove(columns + position + 1, columns + position, (b->columnCount - position) * sizeof(*columns));

	Column* column = &columns[position];

	column->desc = desc->propertyDesc;
	column->title = desc->headerBtnDesc.titleString ? CFStringCreateCopy(NULL, desc->headerBtnDesc.titleString) : NULL;
	column->minWidth = desc->headerBtnDesc.minimumWidth;
	column->maxWidth = desc->headerBtnDesc.maximumWidth;
	column->initialOrder = desc->headerBtnDesc.initialOrder;
	column->width = clampWidth(column, b->columnWidth);
	b->columnCount++;
	update(b);
	return noErr;
}

OSStatus RemoveDataBrowserTableViewColumn(ControlRef browser, DataBrowserTableViewColumnID id)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;

	Column* column = findColumn(b, id);

	if (!column)
		return errDataBrowserPropertyNotFound;
	if (column->title)
		CFRelease(column->title);
	memmove(column, column + 1, (b->columns + b->columnCount - column - 1) * sizeof(*column));
	b->columnCount--;
	if (b->sortProperty == id)
		b->sortProperty = kDataBrowserItemNoProperty;
	if (b->disclosureColumn == id)
		b->disclosureColumn = kDataBrowserItemNoProperty;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewColumnCount(ControlRef browser, UInt32* count)
{
	Browser* b = browserOf(browser);

	if (!b || !count)
		return paramErr;
	*count = b->columnCount;
	return noErr;
}

OSStatus GetDataBrowserTableViewColumnProperty(ControlRef browser, DataBrowserTableViewColumnIndex index, DataBrowserTableViewColumnID* property)
{
	Browser* b = browserOf(browser);

	if (!b || !property)
		return paramErr;
	if (index >= b->columnCount)
		return errDataBrowserPropertyNotFound;
	*property = b->columns[index].desc.propertyID;
	return noErr;
}

OSStatus SetDataBrowserTableViewRowHeight(ControlRef browser, UInt16 height)
{
	Browser* b = browserOf(browser);

	if (!b || !height)
		return paramErr;
	b->rowHeight = height;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewRowHeight(ControlRef browser, UInt16* height)
{
	Browser* b = browserOf(browser);

	if (!b || !height)
		return paramErr;
	*height = b->rowHeight;
	return noErr;
}

OSStatus SetDataBrowserTableViewColumnWidth(ControlRef browser, UInt16 width)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->columnWidth = width;
	for (UInt32 i = 0; i < b->columnCount; i++)
		b->columns[i].width = clampWidth(&b->columns[i], width);
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewColumnWidth(ControlRef browser, UInt16* width)
{
	Browser* b = browserOf(browser);

	if (!b || !width)
		return paramErr;
	*width = b->columnWidth;
	return noErr;
}

OSStatus SetDataBrowserTableViewNamedColumnWidth(ControlRef browser, DataBrowserTableViewColumnID id, UInt16 width)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;

	Column* column = findColumn(b, id);

	if (!column)
		return errDataBrowserPropertyNotFound;
	column->width = clampWidth(column, width);
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewNamedColumnWidth(ControlRef browser, DataBrowserTableViewColumnID id, UInt16* width)
{
	Browser* b = browserOf(browser);

	if (!b || !width)
		return paramErr;

	Column* column = findColumn(b, id);

	if (!column)
		return errDataBrowserPropertyNotFound;
	*width = column->width;
	return noErr;
}

OSStatus GetDataBrowserTableViewItemID(ControlRef browser, DataBrowserTableViewRowIndex row, DataBrowserItemID* item)
{
	Browser* b = browserOf(browser);

	if (!b || !item)
		return paramErr;

	IDList rows = visibleRows(b);
	OSStatus status = row < rows.count ? noErr : errDataBrowserItemNotFound;

	if (status == noErr)
		*item = rows.ids[row];
	free(rows.ids);
	return status;
}

OSStatus GetDataBrowserTableViewItemRow(ControlRef browser, DataBrowserItemID item, DataBrowserTableViewRowIndex* row)
{
	Browser* b = browserOf(browser);

	if (!b || !row)
		return paramErr;

	IDList rows = visibleRows(b);
	long at = rowOf(&rows, item);

	free(rows.ids);
	if (at < 0)
		return errDataBrowserItemNotFound;
	*row = at;
	return noErr;
}

OSStatus SetDataBrowserListViewHeaderBtnHeight(ControlRef browser, UInt16 height)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->headerHeight = height;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserListViewHeaderBtnHeight(ControlRef browser, UInt16* height)
{
	Browser* b = browserOf(browser);

	if (!b || !height)
		return paramErr;
	*height = b->headerHeight;
	return noErr;
}

OSStatus SetDataBrowserListViewDisclosureColumn(ControlRef browser, DataBrowserTableViewColumnID column, Boolean expandableRows)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	if (column != kDataBrowserItemNoProperty && !findColumn(b, column))
		return errDataBrowserPropertyNotFound;
	b->disclosureColumn = column;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserListViewDisclosureColumn(ControlRef browser, DataBrowserTableViewColumnID* column, Boolean* expandableRows)
{
	Browser* b = browserOf(browser);

	if (!b || !column || !expandableRows)
		return paramErr;
	*column = b->disclosureColumn;
	*expandableRows = false;
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Item data
// ------------------------------------------------------------------------------------------------

OSStatus SetDataBrowserItemDataText(DataBrowserItemDataRef itemData, CFStringRef text)
{
	ItemData* data = itemData;

	if (!data)
		return paramErr;

	CFStringRef copy = text ? CFStringCreateCopy(NULL, text) : NULL;

	releaseData(data);
	data->text = copy;
	data->hasText = true;
	return noErr;
}

// The string stays the item data's: the caller does not release it
OSStatus GetDataBrowserItemDataText(DataBrowserItemDataRef itemData, CFStringRef* text)
{
	ItemData* data = itemData;

	if (!data || !text)
		return paramErr;
	if (!data->hasText)
		return errDataBrowserPropertyNotFound;
	*text = data->text;
	return noErr;
}

#define ITEM_DATA(name, type, field, flag) \
	OSStatus SetDataBrowserItemData##name(DataBrowserItemDataRef itemData, type value) \
	{ \
		ItemData* data = itemData; \
		if (!data) \
			return paramErr; \
		data->field = value; \
		flag; \
		return noErr; \
	} \
	OSStatus GetDataBrowserItemData##name(DataBrowserItemDataRef itemData, type* value) \
	{ \
		ItemData* data = itemData; \
		if (!data || !value) \
			return paramErr; \
		*value = data->field; \
		return noErr; \
	}

ITEM_DATA(Icon, IconRef, icon, data->hasIcon = true)
ITEM_DATA(Value, SInt32, value, (void) 0)
ITEM_DATA(BooleanValue, Boolean, boolean, data->hasBoolean = true)
ITEM_DATA(ButtonValue, ThemeButtonValue, buttonValue, data->hasButtonValue = true)
ITEM_DATA(DateTime, SInt32, dateTime, data->hasDateTime = true)
ITEM_DATA(ItemID, DataBrowserItemID, itemID, (void) 0)

OSStatus GetDataBrowserItemDataProperty(DataBrowserItemDataRef itemData, DataBrowserPropertyID* property)
{
	ItemData* data = itemData;

	if (!data || !property)
		return paramErr;
	*property = data->property;
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Universal procedure pointers: they are the procedures
// ------------------------------------------------------------------------------------------------

#define UPP(name) \
	name##UPP New##name##UPP(name##ProcPtr userRoutine) \
	{ \
		return userRoutine; \
	} \
	void Dispose##name##UPP(name##UPP userUPP) \
	{ \
	}

UPP(DataBrowserItem)
UPP(DataBrowserItemData)
UPP(DataBrowserItemCompare)
UPP(DataBrowserItemNotification)
UPP(DataBrowserItemNotificationWithItem)

#endif
