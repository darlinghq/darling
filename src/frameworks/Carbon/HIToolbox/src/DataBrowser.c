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
#include <HIToolbox/Scrap.h>
#include <HIServices/AXServer.h>
#include <HIServices/AXValue.h>
#include <pthread.h>
#include <HIServices/Icons.h>
#include <CoreText/CoreText.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <math.h>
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
	UInt16 height;
	bool selected, open;
} Node;

typedef struct Column {
	DataBrowserPropertyDesc desc;
	CFStringRef title;
	UInt16 minWidth, maxWidth, width;
	DataBrowserSortOrder initialOrder;
	SInt16 titleOffset;
	ControlFontStyleRec headerFont;
	ControlButtonContentInfo headerContent;
} Column;

typedef struct BrowserAXItem {
	struct BrowserAXItem* next;
	AXServerToken token;
	DataBrowserAccessibilityItemInfoV0 info;
} BrowserAXItem;

typedef struct Browser {
	struct Browser* next;
	BrowserAXItem* accessibleItems;
	ControlRef control;
	DataBrowserViewStyle style;
	DataBrowserCallbacks callbacks;
	DataBrowserCustomCallbacks custom;
	float metrics[kDataBrowserMetricLast];
	UInt32 metricOverrides;
	DataBrowserTableViewHiliteStyle hilite;
	bool hiliteSet;		// until then rows are filled, and the style reported is the minimal one
	ControlRef editor;
	DataBrowserItemID editItem;
	DataBrowserPropertyID editProperty;
	CFStringRef undoText, redoText;
	DataBrowserItemID dragItem;
	DataBrowserPropertyID dragProperty;
	DataBrowserDragFlags dragFlags;
	OptionBits attributes;

	Node root;
	CFMutableDictionaryRef nodes;   // item ID -> Node*

	Column* columns;
	UInt32 columnCount;
	UInt16 columnWidth, rowHeight, headerHeight;
	bool uniformColumns, variableRows;

	DataBrowserSelectionFlags flags;
	DataBrowserItemID anchor, lead;
	DataBrowserItemID target;
	DataBrowserPropertyID sortProperty, disclosureColumn;
	DataBrowserSortOrder sortOrder;

	ControlRef horizontal, vertical;
	bool wantsHorizontal, wantsVertical;
	UInt32 scrollTop, scrollLeft;
	Rect scrollInset;
	bool inactiveItems;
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
	SInt32 minimum, maximum;
	MenuRef menu;
	RGBColor color;
	ThemeDrawState drawState;
	IconTransformType iconTransform;
	LongDateTime longDateTime;
	Boolean boolean;
	ThemeButtonValue buttonValue;
	DataBrowserItemID itemID;
	bool hasText, hasIcon, hasBoolean, hasButtonValue, hasDateTime, hasLongDateTime, hasDrawState;
} ItemData;

static Browser* browsers;
static OSStatus finishEdit(Browser* b, Boolean commit);
static void discardEditor(Browser* b);
static ControlRef editorOf(Browser* b);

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
	while (b->accessibleItems)
	{
		BrowserAXItem* item = b->accessibleItems;
		b->accessibleItems = item->next;
		free(item);
	}
	if (b->undoText)
		CFRelease(b->undoText);
	if (b->redoText)
		CFRelease(b->redoText);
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
	return InvokeDataBrowserItemDataUPP(b->control, item, property, data, setValue, proc);
}

static void releaseData(ItemData* data)
{
	if (data->text)
		CFRelease(data->text);
	data->text = NULL;
	if (data->menu)
		ReleaseMenu(data->menu);
	data->menu = NULL;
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

	InvokeDataBrowserItemNotificationWithItemUPP(b->control, item, message, &data, (DataBrowserItemNotificationWithItemUPP) (void*) proc);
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

static UInt16 rowHeightOf(Browser* b, const Node* node)
{
	return b->variableRows && node && node->height ? node->height : b->rowHeight;
}

static CGFloat rowOffset(Browser* b, const IDList* rows, size_t index)
{
	if (!b->variableRows)
		return (CGFloat) index * b->rowHeight;
	CGFloat offset = 0;

	for (size_t i = 0; i < index; i++)
		offset += rowHeightOf(b, findNode(b, rows->ids[i]));
	return offset;
}

static size_t rowAtOffset(Browser* b, const IDList* rows, CGFloat offset, CGFloat* top)
{
	if (!b->variableRows)
	{
		size_t row = offset / b->rowHeight;

		*top = (CGFloat) row * b->rowHeight;
		return row;
	}

	size_t row = 0;
	*top = 0;
	while (row < rows->count)
	{
		UInt16 height = rowHeightOf(b, findNode(b, rows->ids[row]));

		if (*top + height > offset)
			return row;
		*top += height;
		row++;
	}
	size_t beyond = (offset - *top) / b->rowHeight;

	*top += (CGFloat) beyond * b->rowHeight;
	return row + beyond;
}

static UInt16 columnWidthOf(const Browser* b, const Column* column)
{
	return b->uniformColumns ? b->columnWidth : column->width;
}

static CGFloat columnsWidth(Browser* b)
{
	CGFloat total = 0;

	for (UInt32 i = 0; i < b->columnCount; i++)
		total += columnWidthOf(b, &b->columns[i]);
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
	CGFloat contentHeight = rowOffset(b, &rows, rows.count);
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

	setBar(b->vertical, CGRectMake(CGRectGetMaxX(area) - b->scrollInset.right, area.origin.y + b->scrollInset.top,
		kScrollBarThickness, fmax(0, area.size.height - b->scrollInset.top - b->scrollInset.bottom)),
		b->wantsVertical && !(autoHide && maxTop == 0), (SInt32) maxTop, (SInt32) body.size.height, b->scrollTop);
	setBar(b->horizontal, CGRectMake(area.origin.x + b->scrollInset.left, CGRectGetMaxY(area) - b->scrollInset.bottom,
		fmax(0, area.size.width - b->scrollInset.left - b->scrollInset.right), kScrollBarThickness),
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
		x += columnWidthOf(b, &b->columns[i]);
	return x;
}

static int depthOf(const Node* n)
{
	int depth = 0;

	for (n = n->parent; n && n->parent; n = n->parent)
		depth++;
	return depth;
}

// The spacing the list is drawn with while the program sets no metric of its own
static const float drawnMetrics[] = { 4, 4, 0, 0, kIndent };
// QUIRK: what DataBrowserGetMetric() reports for a metric the program did not set. Not documented. Evidence:
// black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_control_definitions.c
static const float defaultMetrics[] = { 12, 6, 8, 8, 24 };

static float browserMetric(const Browser* b, DataBrowserMetric metric)
{
	unsigned index = metric - 1;
	return (b->metricOverrides & (1U << index)) ? b->metrics[index] : drawnMetrics[index];
}

static CGFloat disclosureWidth(const Browser* b)
{
	return 16 + browserMetric(b, kDataBrowserMetricDisclosureTriangleAndContentGap);
}

// Where the content of a cell starts after the indentation and the disclosure triangle of the disclosure column
static CGFloat cellIndent(Browser* b, const Node* n, const Column* column)
{
	if (column->desc.propertyID != b->disclosureColumn)
		return 0;
	return browserMetric(b, kDataBrowserMetricDisclosureColumnEdgeInset) + disclosureWidth(b) +
		depthOf(n) * browserMetric(b, kDataBrowserMetricDisclosureColumnPerDepthGap);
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
		return InvokeDataBrowserItemCompareUPP(b->control, c->id, a->id, b->sortProperty, proc);
	return InvokeDataBrowserItemCompareUPP(b->control, a->id, c->id, b->sortProperty, proc);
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
	if (b->target == n->id)
		b->target = kDataBrowserNoItem;
	if (b->editItem == n->id)
		discardEditor(b);
	BrowserAXItem** link = &b->accessibleItems;
	while (*link)
	{
		if ((*link)->info.item == n->id)
		{
			BrowserAXItem* item = *link;
			*link = item->next;
			free(item);
		}
		else
			link = &(*link)->next;
	}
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
			InvokeDataBrowserItemUPP(list.ids[i], (n->selected ? kDataBrowserItemIsSelected : 0) |
				(n->open ? kDataBrowserContainerIsOpen : 0), clientData, callback);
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
	CGFloat top = row >= 0 ? rowOffset(b, &rows, row) : 0;
	UInt16 rowHeight = rowHeightOf(b, findNode(b, item));

	free(rows.ids);
	if (row < 0)
		return;

	CGFloat height = bodyArea(b).size.height;
	CGFloat scroll = b->scrollTop;

	if (center)
		scroll = top - (height - rowHeight) / 2;
	else if (top < scroll)
		scroll = top;
	else if (top + rowHeight > scroll + height)
		scroll = top + rowHeight - height;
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

static CFStringRef copyDateText(const Column* column, SInt64 seconds)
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
	CGFloat inset = browserMetric(b, kDataBrowserMetricCellContentInset);

	if (column->desc.propertyType == kDataBrowserCustomType && b->custom.u.v1.drawItemCallback)
	{
		Rect bounds;
		DataBrowserItemState state;
		if (GetDataBrowserItemPartBounds(b->control, item, column->desc.propertyID,
			kDataBrowserPropertyEnclosingPart, &bounds) == noErr &&
		    GetDataBrowserItemState(b->control, item, &state) == noErr)
			InvokeDataBrowserDrawItemUPP(b->control, item, column->desc.propertyID, state,
				&bounds, 32, true, b->custom.u.v1.drawItemCallback);
		return;
	}
	if (column->desc.propertyID == b->disclosureColumn)
	{
		bool open = n->open;

		if (itemBoolean(b, item, kDataBrowserItemIsContainerProperty, false))
			drawTriangle(ctx, CGRectMake(cell.origin.x + indent - disclosureWidth(b), cell.origin.y, 16, cell.size.height), open);
	}
	cell.origin.x += indent + inset;
	cell.size.width -= indent + 2 * inset;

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
				CGFloat gap = 16 + browserMetric(b, kDataBrowserMetricIconAndTextGap);
				cell.origin.x += gap;
				cell.size.width -= gap;
				drawLine(ctx, data.text, cell, selected, false);
			}
			break;
		case kDataBrowserCheckboxType:
		{
			HIThemeButtonDrawInfo info = { 0, data.hasDrawState ? data.drawState : kThemeStateActive, kThemeCheckBox,
				data.buttonValue, kThemeAdornmentNone };
			CGRect box = CGRectMake(CGRectGetMidX(cell) - 7, CGRectGetMidY(cell) - 7, 14, 14);

			HIThemeDrawButton(&box, &info, ctx, kHIThemeOrientationNormal, NULL);
			break;
		}
		case kDataBrowserDateTimeType:
			if (data.hasDateTime || data.hasLongDateTime)
			{
				CFStringRef text = copyDateText(column, data.hasLongDateTime ? data.longDateTime : data.dateTime);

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
		CGRect header = CGRectMake(columnLeft(b, i), area.origin.y, columnWidthOf(b, column), b->headerHeight);

		HIThemeDrawButton(&header, &info, ctx, kHIThemeOrientationNormal, NULL);
		header.origin.x += 4 + column->titleOffset;
		header.size.width -= sorted ? 18 : 8;
		drawLine(ctx, column->title, header, false, false);
	}

	CGContextClipToRect(ctx, body);

	IDList rows = visibleRows(b);
	CGFloat top;
	size_t row = rowAtOffset(b, &rows, b->scrollTop, &top);

	for (; top < b->scrollTop + body.size.height && !b->disposed; row++)
	{
		Node* n = row < rows.count ? findNode(b, rows.ids[row]) : NULL;
		UInt16 height = rowHeightOf(b, n);
		CGRect line = CGRectMake(body.origin.x, body.origin.y + top - b->scrollTop, body.size.width, height);
		bool selected = n && n->selected;
		bool fill = selected && (!b->hiliteSet || b->hilite == kDataBrowserTableViewFillHilite);

		if (fill && b->inactiveItems)
			CGContextSetRGBFillColor(ctx, 0.78, 0.78, 0.78, 1);
		else if (fill)
			CGContextSetRGBFillColor(ctx, 0.22, 0.46, 0.84, 1);
		else if ((b->attributes & kDataBrowserAttributeListViewAlternatingRowColors) && (row & 1))
			CGContextSetRGBFillColor(ctx, 0.93, 0.95, 0.98, 1);
		else
			CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
		CGContextFillRect(ctx, line);
		for (UInt32 i = 0; n && i < b->columnCount && !b->disposed; i++)
		{
			Column* column = &b->columns[i];
			CGRect cell = CGRectMake(columnLeft(b, i), line.origin.y, columnWidthOf(b, column), line.size.height);
			bool hilite = fill || (selected && (column->desc.propertyFlags & kDataBrowserListViewSelectionColumn));
			if (hilite && !fill)
			{
				if (b->inactiveItems)
					CGContextSetRGBFillColor(ctx, 0.78, 0.78, 0.78, 1);
				else
					CGContextSetRGBFillColor(ctx, 0.22, 0.46, 0.84, 1);
				CGContextFillRect(ctx, CGRectInset(cell, 1, 1));
			}
			drawCell(b, ctx, rows.ids[row], column, cell, hilite && !b->inactiveItems);
		}
		top += height;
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

static bool startBrowserDrag(Browser* b, DataBrowserItemID item, DataBrowserPropertyID property, UInt32 modifiers)
{
	if (!b->callbacks.u.v1.addDragItemCallback || !(GetCurrentEventButtonState() & 1))
		return false;
	Rect cell, windowBounds;
	WindowRef window = GetControlOwner(b->control);
	if (!window || GetWindowBounds(window, kWindowContentRgn, &windowBounds) != noErr ||
	    GetDataBrowserItemPartBounds(b->control, item, property, kDataBrowserPropertyEnclosingPart, &cell) != noErr)
		return false;
	Point mouse;
	GetGlobalMouse(&mouse);
	if (!WaitMouseMoved(mouse))
		return false;

	DragRef drag;
	if (NewDrag(&drag) != noErr)
		return false;
	RgnHandle outline = NewRgn();
	if (!outline)
	{
		DisposeDrag(drag);
		return false;
	}
	RectRgn(outline, &cell);
	Column* column = findColumn(b, property);
	if (column && column->desc.propertyType == kDataBrowserCustomType && b->custom.u.v1.dragRegionCallback)
		InvokeDataBrowserItemDragRgnUPP(b->control, item, property, &cell, outline, b->custom.u.v1.dragRegionCallback);
	if (!b->disposed)
	{
		ItemReference itemRef = 0;
		if (InvokeDataBrowserAddDragItemUPP(b->control, drag, item, &itemRef, b->callbacks.u.v1.addDragItemCallback) && !b->disposed)
		{
			EventRecord start = { .what = mouseDown, .when = TickCount(), .where = mouse, .modifiers = modifiers };
			OffsetRgn(outline, windowBounds.left, windowBounds.top);
			OSStatus status = TrackDrag(drag, &start, outline);
			if (!b->disposed)
				InvokeDataBrowserPostProcessDragUPP(b->control, drag, status, b->callbacks.u.v1.postProcessDragCallback);
		}
	}
	DisposeRgn(outline);
	DisposeDrag(drag);
	return true;
}

static void click(Browser* b, CGPoint p, UInt32 modifiers)
{
	CGRect area = listArea(b), body = bodyArea(b);
	long column = -1;

	if (!CGRectContainsPoint(area, p))
		return;
	for (UInt32 i = 0; i < b->columnCount; i++)
	{
		if (p.x >= columnLeft(b, i) && p.x < columnLeft(b, i) + columnWidthOf(b, &b->columns[i]))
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
	CGFloat top;
	size_t row = rowAtOffset(b, &rows, p.y - body.origin.y + b->scrollTop, &top);
	DataBrowserItemID item = row < rows.count ? rows.ids[row] : kDataBrowserNoItem;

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

		if (c->desc.propertyType == kDataBrowserCustomType)
		{
			Rect bounds;
			// the coordinates of the window's content, as those of the part bounds
			CGPoint local = p;
			WindowRef window = GetControlOwner(b->control);
			if (window)
			{
				HIViewRef content = NULL;

				if (HIViewFindByID(HIViewGetRoot(window), kHIViewWindowContentID, &content) != noErr)
					content = HIViewGetRoot(window);
				HIViewConvertPoint(&local, b->control, content);
			}
			Point point = { local.y, local.x };
			Rect mouse = { point.v, point.h, point.v + 1, point.h + 1 };
			DataBrowserPropertyID property = c->desc.propertyID;
			if (GetDataBrowserItemPartBounds(b->control, item, property,
				kDataBrowserPropertyEnclosingPart, &bounds) == noErr)
			{
				if (b->custom.u.v1.hitTestCallback &&
				    !InvokeDataBrowserHitTestUPP(b->control, item, property, &bounds, &mouse, b->custom.u.v1.hitTestCallback))
					return;
				if (b->disposed)
					return;
				if (b->custom.u.v1.trackingCallback &&
				    InvokeDataBrowserTrackingUPP(b->control, item, property, &bounds, point, modifiers,
					b->custom.u.v1.trackingCallback) != kDataBrowserContentHit)
					return;
				if (b->disposed || (UInt32) column >= b->columnCount)
					return;
				c = &b->columns[column];
			}
		}

		if (c->desc.propertyID == b->disclosureColumn && x >= indent - disclosureWidth(b) && x < indent &&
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
	if (column >= 0 && (UInt32) column < b->columnCount)
	{
		DataBrowserPropertyID property = b->columns[column].desc.propertyID;
		if (startBrowserDrag(b, item, property, modifiers))
			return;
		Column* clicked = findColumn(b, property);
		if (clicked && clicked->desc.propertyType == kDataBrowserCheckboxType)
			clickCheckbox(b, item, clicked);
	}
	if (b->disposed)
		return;

	UInt32 now = TickCount();
	bool twice = item == b->lastClickItem && now - b->lastClickTime <= GetDblTime();

	b->lastClickItem = twice ? kDataBrowserNoItem : item;
	b->lastClickTime = now;
	if (twice && findNode(b, item))
		notify(b, item, kDataBrowserItemDoubleClicked);
}

static OSStatus browserDrag(Browser* b, EventRef event)
{
	DragRef drag;
	OSStatus status = GetEventParameter(event, kEventParamDragRef, typeDragRef, NULL, sizeof(drag), NULL, &drag);
	if (status != noErr)
		return status;

	UInt32 kind = GetEventKind(event);
	if (kind == kEventControlDragLeave)
		return noErr;
	if (kind == kEventControlDragReceive)
	{
		if (!b->dragFlags)
			return dragNotAcceptedErr;
		Boolean received = b->dragProperty ?
			InvokeDataBrowserItemReceiveDragUPP(b->control, b->dragItem, b->dragProperty,
				b->dragFlags, drag, b->custom.u.v1.receiveDragCallback) :
			InvokeDataBrowserReceiveDragUPP(b->control, drag, b->dragItem, b->callbacks.u.v1.receiveDragCallback);
		b->dragFlags = 0;
		return received ? noErr : dragNotAcceptedErr;
	}

	Point position;
	Boolean accepts = false;
	b->dragFlags = 0;
	Rect windowBounds;
	WindowRef window = GetControlOwner(b->control);
	if (window && GetWindowBounds(window, kWindowStructureRgn, &windowBounds) == noErr &&
	    GetDragMouse(drag, &position, NULL) == noErr)
	{
		CGPoint point = CGPointMake(position.h - windowBounds.left, position.v - windowBounds.top);
		if (HIViewConvertPoint(&point, NULL, b->control) == noErr && CGRectContainsPoint(bodyArea(b), point))
		{
			IDList rows = visibleRows(b);
			CGFloat top;
			size_t row = rowAtOffset(b, &rows, point.y - bodyArea(b).origin.y + b->scrollTop, &top);
			if (row < rows.count)
			{
				for (UInt32 i = 0; i < b->columnCount; i++)
				{
					Column* column = &b->columns[i];
					CGFloat left = columnLeft(b, i);
					if (point.x < left || point.x >= left + columnWidthOf(b, column))
						continue;
					Rect bounds;
					b->dragItem = rows.ids[row];
					b->dragProperty = column->desc.propertyType == kDataBrowserCustomType &&
						b->custom.u.v1.acceptDragCallback ? column->desc.propertyID : 0;
					if (b->dragProperty && GetDataBrowserItemPartBounds(b->control, b->dragItem, b->dragProperty,
						kDataBrowserPropertyEnclosingPart, &bounds) == noErr)
					{
						b->dragFlags = InvokeDataBrowserItemAcceptDragUPP(b->control, b->dragItem, b->dragProperty,
							&bounds, drag, b->custom.u.v1.acceptDragCallback);
						accepts = b->dragFlags != 0;
					}
					else
					{
						accepts = InvokeDataBrowserAcceptDragUPP(b->control, drag, b->dragItem, b->callbacks.u.v1.acceptDragCallback);
						b->dragFlags = accepts;
					}
					break;
				}
			}
			free(rows.ids);
		}
	}
	return SetEventParameter(event, kEventParamControlWouldAcceptDrop, typeBoolean, sizeof(accepts), &accepts);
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
		case kEventControlDragEnter:
		case kEventControlDragWithin:
		case kEventControlDragLeave:
		case kEventControlDragReceive:
			result = browserDrag(b, event);
			break;
		case kEventControlBoundsChanged:
			layout(b);
			break;
		case kEventControlDispose:
		{
			Browser** link = &browsers;
			while (*link && *link != b)
				link = &(*link)->next;
			if (*link)
				*link = b->next;
			if (b->keyHandler)
				RemoveEventHandler(b->keyHandler);
			b->keyHandler = NULL;
			RemoveControlProperty(b->control, kCreator, kStateTag);
			b->disposed = true;
			break;
		}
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

	if (GetKeyboardFocus(GetControlOwner(b->control), &focus) != noErr ||
	    (focus != b->control && focus != b->editor) || !IsControlEnabled(b->control))
		return eventNotHandledErr;
	GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(character), NULL, &character);
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);

	if (editorOf(b))
	{
		if (character != kReturnCharCode && character != kEscapeCharCode)
			return eventNotHandledErr;
		retainBrowser(b);
		finishEdit(b, character == kReturnCharCode);
		releaseBrowser(b);
		return noErr;
	}
	if ((character != kUpArrowCharCode && character != kDownArrowCharCode) || (modifiers & cmdKey))
		return eventNotHandledErr;
	return MoveDataBrowserSelectionAnchor(b->control,
		character == kUpArrowCharCode ? kDataBrowserSelectionAnchorUp : kDataBrowserSelectionAnchorDown,
		(modifiers & shiftKey) != 0);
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
	b->next = browsers;
	browsers = b;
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
		{ kEventClassControl, kEventControlDragEnter },
		{ kEventClassControl, kEventControlDragWithin },
		{ kEventClassControl, kEventControlDragLeave },
		{ kEventClassControl, kEventControlDragReceive },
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
	// (never turned off here: the program may have turned it on itself)
	if (callbacks->u.v1.acceptDragCallback)
		SetControlDragTrackingEnabled(browser, true);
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
	CGFloat top = row >= 0 ? rowOffset(b, &rows, row) : 0;

	free(rows.ids);
	if (!n || row < 0)
		return errDataBrowserItemNotFound;
	if (!column)
		return errDataBrowserPropertyNotFound;

	CGRect body = bodyArea(b);
	CGRect r = CGRectMake(columnLeft(b, column - b->columns), body.origin.y + top - b->scrollTop,
		columnWidthOf(b, column), rowHeightOf(b, n));
	CGFloat indent = cellIndent(b, n, column);

	switch (part)
	{
		case kDataBrowserPropertyEnclosingPart:
			break;
		case kDataBrowserPropertyDisclosurePart:
			if (property != b->disclosureColumn)
				return errDataBrowserInvalidPropertyPart;
			r = CGRectMake(r.origin.x + indent - disclosureWidth(b), r.origin.y, 16, r.size.height);
			break;
		case kDataBrowserPropertyContentPart:
		case kDataBrowserPropertyTextPart:
			r.origin.x += indent;
			r.size.width -= indent;
			if (part == kDataBrowserPropertyTextPart && column->desc.propertyType == kDataBrowserIconAndTextType)
			{
				CGFloat distance = 16 + browserMetric(b, kDataBrowserMetricIconAndTextGap) +
					browserMetric(b, kDataBrowserMetricCellContentInset);
				r.origin.x += distance;
				r.size.width -= distance;
			}
			break;
		case kDataBrowserPropertyIconPart:
			r = CGRectMake(r.origin.x + indent + browserMetric(b, kDataBrowserMetricCellContentInset), r.origin.y + (r.size.height - 16) / 2, 16, 16);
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
	column->titleOffset = desc->headerBtnDesc.titleOffset;
	column->headerFont = desc->headerBtnDesc.btnFontStyle;
	column->headerContent = desc->headerBtnDesc.btnContentInfo;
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
	if (b->editProperty == id)
		discardEditor(b);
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

OSStatus SetDataBrowserTableViewItemRowHeight(ControlRef browser, DataBrowserItemID item, UInt16 height)
{
	Browser* b = browserOf(browser);

	if (!b || !height)
		return paramErr;
	Node* node = item != kDataBrowserNoItem ? findNode(b, item) : NULL;

	if (!node)
		return errDataBrowserItemNotFound;
	node->height = height;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewItemRowHeight(ControlRef browser, DataBrowserItemID item, UInt16* height)
{
	Browser* b = browserOf(browser);

	if (!b || !height)
		return paramErr;
	const Node* node = item != kDataBrowserNoItem ? findNode(b, item) : NULL;

	if (!node)
		return errDataBrowserItemNotFound;
	*height = rowHeightOf(b, node);
	return noErr;
}

OSStatus SetDataBrowserTableViewGeometry(ControlRef browser, Boolean variableWidthColumns, Boolean variableHeightRows)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->uniformColumns = !variableWidthColumns;
	b->variableRows = variableHeightRows;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewGeometry(ControlRef browser, Boolean* variableWidthColumns, Boolean* variableHeightRows)
{
	Browser* b = browserOf(browser);

	if (!b || !variableWidthColumns || !variableHeightRows)
		return paramErr;
	*variableWidthColumns = !b->uniformColumns;
	*variableHeightRows = b->variableRows;
	return noErr;
}

// QUIRK: a list view answers the column view calls with errDataNotSupported. Only the list view is configured on
// Darling. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test:
// tests/src/carbon_cb_control_definitions.c
OSStatus GetDataBrowserColumnViewPath(ControlRef browser, Handle path)
{
	return browserOf(browser) && path ? errDataNotSupported : paramErr;
}

OSStatus GetDataBrowserColumnViewPathLength(ControlRef browser, UInt32* pathLength)
{
	return browserOf(browser) && pathLength ? errDataNotSupported : paramErr;
}

OSStatus SetDataBrowserColumnViewPath(ControlRef browser, UInt32 length, const DataBrowserItemID* path)
{
	return browserOf(browser) && (!length || path) ? errDataNotSupported : paramErr;
}

OSStatus SetDataBrowserColumnViewDisplayType(ControlRef browser, DataBrowserPropertyType propertyType)
{
	return browserOf(browser) ? errDataNotSupported : paramErr;
}

OSStatus GetDataBrowserColumnViewDisplayType(ControlRef browser, DataBrowserPropertyType* propertyType)
{
	return browserOf(browser) && propertyType ? errDataNotSupported : paramErr;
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
	*width = columnWidthOf(b, column);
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

OSStatus SetDataBrowserPropertyFlags(ControlRef browser, DataBrowserPropertyID property, DataBrowserPropertyFlags flags)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	Column* column = findColumn(b, property);

	if (!column)
		return errDataBrowserPropertyNotFound;
	column->desc.propertyFlags = flags;
	redraw(b);
	return noErr;
}

OSStatus GetDataBrowserPropertyFlags(ControlRef browser, DataBrowserPropertyID property, DataBrowserPropertyFlags* flags)
{
	Browser* b = browserOf(browser);

	if (!b || !flags)
		return paramErr;
	const Column* column = findColumn(b, property);

	if (!column)
		return errDataBrowserPropertyNotFound;
	*flags = column->desc.propertyFlags;
	return noErr;
}

OSStatus SetDataBrowserTableViewColumnPosition(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserTableViewColumnIndex position)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	Column* entry = findColumn(b, column);

	if (!entry)
		return errDataBrowserPropertyNotFound;
	if (position == (DataBrowserTableViewColumnIndex) kDataBrowserTableViewLastColumn)
		position = b->columnCount - 1;
	if (position >= b->columnCount)
		return paramErr;

	Column saved = *entry;
	size_t previous = entry - b->columns;
	Column* destination = b->columns + position;

	if (position < previous)
		memmove(destination + 1, destination, (previous - position) * sizeof(*entry));
	else if (position > previous)
		memmove(entry, entry + 1, (position - previous) * sizeof(*entry));
	*destination = saved;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewColumnPosition(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserTableViewColumnIndex* position)
{
	Browser* b = browserOf(browser);

	if (!b || !position)
		return paramErr;
	const Column* entry = findColumn(b, column);

	if (!entry)
		return errDataBrowserPropertyNotFound;
	*position = entry - b->columns;
	return noErr;
}

OSStatus GetDataBrowserListViewHeaderDesc(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserListViewHeaderDesc* desc)
{
	Browser* b = browserOf(browser);

	if (!b || !desc || desc->version != kDataBrowserListViewLatestHeaderDesc)
		return paramErr;
	const Column* entry = findColumn(b, column);

	if (!entry)
		return errDataBrowserPropertyNotFound;
	desc->minimumWidth = entry->minWidth;
	desc->maximumWidth = entry->maxWidth;
	desc->titleOffset = entry->titleOffset;
	desc->titleString = entry->title;
	desc->initialOrder = entry->initialOrder;
	desc->btnFontStyle = entry->headerFont;
	desc->btnContentInfo = entry->headerContent;
	return noErr;
}

OSStatus SetDataBrowserListViewHeaderDesc(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserListViewHeaderDesc* desc)
{
	Browser* b = browserOf(browser);

	if (!b || !desc || desc->version != kDataBrowserListViewLatestHeaderDesc ||
		(desc->maximumWidth && desc->maximumWidth < desc->minimumWidth))
		return paramErr;
	Column* entry = findColumn(b, column);

	if (!entry)
		return errDataBrowserPropertyNotFound;

	CFStringRef title = desc->titleString ? CFStringCreateCopy(NULL, desc->titleString) : NULL;

	if (desc->titleString && !title)
		return memFullErr;
	if (entry->title)
		CFRelease(entry->title);
	entry->title = title;
	entry->minWidth = desc->minimumWidth;
	entry->maxWidth = desc->maximumWidth;
	entry->width = clampWidth(entry, entry->width);
	entry->titleOffset = desc->titleOffset;
	entry->initialOrder = desc->initialOrder;
	entry->headerFont = desc->btnFontStyle;
	entry->headerContent = desc->btnContentInfo;
	update(b);
	return noErr;
}

OSStatus SetDataBrowserListViewUsePlainBackground(ControlRef browser, Boolean usePlainBackground)
{
	return DataBrowserChangeAttributes(browser, usePlainBackground ? 0 : kDataBrowserAttributeListViewAlternatingRowColors,
		usePlainBackground ? kDataBrowserAttributeListViewAlternatingRowColors : 0);
}

OSStatus GetDataBrowserListViewUsePlainBackground(ControlRef browser, Boolean* usePlainBackground)
{
	if (!usePlainBackground)
		return paramErr;

	OptionBits attributes;
	OSStatus status = DataBrowserGetAttributes(browser, &attributes);

	if (status == noErr)
		*usePlainBackground = !(attributes & kDataBrowserAttributeListViewAlternatingRowColors);
	return status;
}

OSStatus SetDataBrowserTarget(ControlRef browser, DataBrowserItemID target)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	if (!findNode(b, target))
		return errDataBrowserItemNotFound;
	if (b->target == target)
		return noErr;
	b->target = target;
	retainBrowser(b);
	notify(b, target, kDataBrowserTargetChanged);
	releaseBrowser(b);
	return noErr;
}

OSStatus GetDataBrowserTarget(ControlRef browser, DataBrowserItemID* target)
{
	Browser* b = browserOf(browser);

	if (!b || !target)
		return paramErr;
	*target = b->target;
	return noErr;
}

OSStatus SetDataBrowserActiveItems(ControlRef browser, Boolean active)
{
	Browser* b = browserOf(browser);

	if (!b)
		return paramErr;
	b->inactiveItems = !active;
	redraw(b);
	return noErr;
}

OSStatus GetDataBrowserActiveItems(ControlRef browser, Boolean* active)
{
	Browser* b = browserOf(browser);

	if (!b || !active)
		return paramErr;
	*active = !b->inactiveItems;
	return noErr;
}

OSStatus SetDataBrowserScrollBarInset(ControlRef browser, Rect* insetRect)
{
	Browser* b = browserOf(browser);

	if (!b || !insetRect)
		return paramErr;
	b->scrollInset = *insetRect;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserScrollBarInset(ControlRef browser, Rect* insetRect)
{
	Browser* b = browserOf(browser);

	if (!b || !insetRect)
		return paramErr;
	*insetRect = b->scrollInset;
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

	if (data->text)
		CFRelease(data->text);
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
ITEM_DATA(Minimum, SInt32, minimum, (void) 0)
ITEM_DATA(Maximum, SInt32, maximum, (void) 0)
ITEM_DATA(DrawState, ThemeDrawState, drawState, data->hasDrawState = true)
ITEM_DATA(IconTransform, IconTransformType, iconTransform, (void) 0)

OSStatus SetDataBrowserItemDataMenuRef(DataBrowserItemDataRef itemData, MenuRef theData)
{
	ItemData* data = itemData;

	if (!data || (theData && !IsValidMenu(theData)))
		return paramErr;
	if (theData)
		RetainMenu(theData);
	if (data->menu)
		ReleaseMenu(data->menu);
	data->menu = theData;
	return noErr;
}

OSStatus GetDataBrowserItemDataMenuRef(DataBrowserItemDataRef itemData, MenuRef* theData)
{
	ItemData* data = itemData;

	if (!data || !theData)
		return paramErr;
	*theData = data->menu;
	return noErr;
}

OSStatus SetDataBrowserItemDataRGBColor(DataBrowserItemDataRef itemData, const RGBColor* theData)
{
	ItemData* data = itemData;

	if (!data || !theData)
		return paramErr;
	data->color = *theData;
	return noErr;
}

OSStatus GetDataBrowserItemDataRGBColor(DataBrowserItemDataRef itemData, RGBColor* theData)
{
	ItemData* data = itemData;

	if (!data || !theData)
		return paramErr;
	*theData = data->color;
	return noErr;
}

OSStatus SetDataBrowserItemDataLongDateTime(DataBrowserItemDataRef itemData, const LongDateTime* theData)
{
	ItemData* data = itemData;

	if (!data || !theData)
		return paramErr;
	data->longDateTime = *theData;
	data->hasLongDateTime = true;
	return noErr;
}

OSStatus GetDataBrowserItemDataLongDateTime(DataBrowserItemDataRef itemData, LongDateTime* theData)
{
	ItemData* data = itemData;

	if (!data || !theData)
		return paramErr;
	*theData = data->hasLongDateTime ? data->longDateTime : data->dateTime;
	return noErr;
}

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

OSStatus DataBrowserSetMetric(ControlRef inDataBrowser, DataBrowserMetric inMetric, Boolean inUseDefaultValue, float inValue)
{
	Browser* b = browserOf(inDataBrowser);
	if (!b || !inMetric || inMetric > kDataBrowserMetricLast ||
	    (!inUseDefaultValue && (!isfinite(inValue) || inValue < 0)))
		return paramErr;
	UInt32 bit = 1U << (inMetric - 1);
	if (inUseDefaultValue)
		b->metricOverrides &= ~bit;
	else
	{
		b->metricOverrides |= bit;
		b->metrics[inMetric - 1] = inValue;
	}
	update(b);
	return noErr;
}

OSStatus DataBrowserGetMetric(ControlRef inDataBrowser, DataBrowserMetric inMetric, Boolean* outUsingDefaultValue, float* outValue)
{
	Browser* b = browserOf(inDataBrowser);
	if (!b || !inMetric || inMetric > kDataBrowserMetricLast || !outUsingDefaultValue || !outValue)
		return paramErr;
	*outUsingDefaultValue = !(b->metricOverrides & (1U << (inMetric - 1)));
	*outValue = *outUsingDefaultValue ? defaultMetrics[inMetric - 1] : b->metrics[inMetric - 1];
	return noErr;
}

OSStatus MoveDataBrowserSelectionAnchor(ControlRef browser, DataBrowserSelectionAnchorDirection direction, Boolean extendSelection)
{
	Browser* b = browserOf(browser);
	if (!b || direction > kDataBrowserSelectionAnchorRight)
		return paramErr;
	retainBrowser(b);
	IDList rows = visibleRows(b);
	if (rows.count)
	{
		long index = rowOf(&rows, b->lead);
		if (direction == kDataBrowserSelectionAnchorUp)
			index = index < 0 ? (long) rows.count - 1 : MAX(index - 1, 0);
		else if (direction == kDataBrowserSelectionAnchorDown)
			index = MIN(index + 1, (long) rows.count - 1);
		else if (index >= 0)
		{
			Node* node = findNode(b, rows.ids[index]);
			if (node && direction == kDataBrowserSelectionAnchorLeft)
			{
				if (node->open)
					closeContainer(b, node->id);
				else if (node->parent && node->parent != &b->root)
					index = rowOf(&rows, node->parent->id);
			}
			if (node && direction == kDataBrowserSelectionAnchorRight && !node->open)
				openContainer(b, node->id);
		}
		if (index >= 0 && !b->disposed)
		{
			DataBrowserItemID item = rows.ids[index];
			selectByUser(b, item, extendSelection ? shiftKey : 0);
			if (!b->disposed)
				reveal(b, item, false);
		}
	}
	free(rows.ids);
	releaseBrowser(b);
	return noErr;
}

OSStatus InitDataBrowserCustomCallbacks(DataBrowserCustomCallbacks* callbacks)
{
	if (!callbacks || callbacks->version != kDataBrowserLatestCustomCallbacks)
		return paramErr;
	memset(&callbacks->u, 0, sizeof(callbacks->u));
	return noErr;
}

OSStatus GetDataBrowserCustomCallbacks(ControlRef browser, DataBrowserCustomCallbacks* callbacks)
{
	Browser* b = browserOf(browser);
	if (!b || !callbacks || callbacks->version != kDataBrowserLatestCustomCallbacks)
		return paramErr;
	*callbacks = b->custom;
	return noErr;
}

OSStatus SetDataBrowserCustomCallbacks(ControlRef browser, const DataBrowserCustomCallbacks* callbacks)
{
	Browser* b = browserOf(browser);
	if (!b || !callbacks || callbacks->version != kDataBrowserLatestCustomCallbacks)
		return paramErr;
	b->custom = *callbacks;
	// (never turned off here: the program may have turned it on itself)
	if (callbacks->u.v1.acceptDragCallback)
		SetControlDragTrackingEnabled(browser, true);
	update(b);
	return noErr;
}

OSStatus SetDataBrowserTableViewHiliteStyle(ControlRef browser, DataBrowserTableViewHiliteStyle hiliteStyle)
{
	Browser* b = browserOf(browser);
	if (!b || hiliteStyle > kDataBrowserTableViewFillHilite)
		return paramErr;
	b->hilite = hiliteStyle;
	b->hiliteSet = true;
	update(b);
	return noErr;
}

OSStatus GetDataBrowserTableViewHiliteStyle(ControlRef browser, DataBrowserTableViewHiliteStyle* hiliteStyle)
{
	Browser* b = browserOf(browser);
	if (!b || !hiliteStyle)
		return paramErr;
	*hiliteStyle = b->hilite;
	return noErr;
}

OSStatus SetDataBrowserTableViewItemRow(ControlRef browser, DataBrowserItemID item, DataBrowserTableViewRowIndex row)
{
	Browser* b = browserOf(browser);
	if (!b)
		return paramErr;
	Node* from = item ? findNode(b, item) : NULL;
	DataBrowserItemID target;
	if (!from || GetDataBrowserTableViewItemID(browser, row, &target) != noErr)
		return errDataBrowserItemNotFound;
	Node* to = findNode(b, target);
	if (from->parent != to->parent)
		return paramErr;

	Node* parent = from->parent;
	size_t first = 0, last = 0;
	while (parent->children[first] != from)
		first++;
	while (parent->children[last] != to)
		last++;
	if (first < last)
		memmove(parent->children + first, parent->children + first + 1, (last - first) * sizeof(from));
	else if (first > last)
		memmove(parent->children + last + 1, parent->children + last, (first - last) * sizeof(from));
	parent->children[last] = from;
	update(b);
	return noErr;
}

static CGFloat textWidth(CFStringRef text)
{
	if (!text)
		return 0;
	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 12, NULL);
	const void* key = kCTFontAttributeName;
	const void* value = font;
	CFDictionaryRef attributes = font ? CFDictionaryCreate(NULL, &key, &value, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
	CFAttributedStringRef string = CFAttributedStringCreate(NULL, text, attributes);
	CTLineRef line = string ? CTLineCreateWithAttributedString(string) : NULL;
	CGFloat width = line ? CTLineGetTypographicBounds(line, NULL, NULL, NULL) : 0;
	if (line)
		CFRelease(line);
	if (string)
		CFRelease(string);
	if (attributes)
		CFRelease(attributes);
	if (font)
		CFRelease(font);
	return width;
}

OSStatus AutoSizeDataBrowserListViewColumns(ControlRef browser)
{
	Browser* b = browserOf(browser);
	if (!b)
		return paramErr;
	retainBrowser(b);
	IDList rows = visibleRows(b);
	for (UInt32 i = 0; i < b->columnCount && !b->disposed; i++)
	{
		const Column* column = &b->columns[i];
		DataBrowserPropertyID property = column->desc.propertyID;
		DataBrowserPropertyType type = column->desc.propertyType;
		CGFloat width = textWidth(column->title) + 18;
		for (size_t j = 0; j < rows.count && !b->disposed; j++)
		{
			ItemData data = { .property = property };
			if (callItemData(b, rows.ids[j], property, &data, false) == noErr && !b->disposed)
			{
				column = findColumn(b, property);
				Node* node = findNode(b, rows.ids[j]);
				if (column && node)
				{
					CGFloat content = textWidth(data.text);
					if (type == kDataBrowserIconAndTextType || type == kDataBrowserIconType)
						content += 16 + browserMetric(b, kDataBrowserMetricIconAndTextGap);
					if (type == kDataBrowserCheckboxType)
						content = 14;
					content += cellIndent(b, node, column) + 2 * browserMetric(b, kDataBrowserMetricCellContentInset);
					width = MAX(width, content);
				}
			}
			releaseData(&data);
		}
		if (!b->disposed)
			SetDataBrowserTableViewNamedColumnWidth(browser, property, (UInt16) MIN(ceil(width), UINT16_MAX));
	}
	free(rows.ids);
	releaseBrowser(b);
	return noErr;
}

// The edit text control, unless it was disposed of along with the browser or by the program
static ControlRef editorOf(Browser* b)
{
	if (b->editor && !IsValidControlHandle(b->editor))
	{
		b->editor = NULL;
		b->editItem = kDataBrowserNoItem;
		b->editProperty = kDataBrowserItemNoProperty;
	}
	return b->editor;
}

static OSStatus copyEditorText(Browser* b, CFStringRef* text)
{
	if (!editorOf(b))
		return errDataNotSupported;
	return GetControlData(b->editor, kControlEntireControl, kControlEditTextCFStringTag, sizeof(*text), text, NULL);
}

static OSStatus setEditorText(Browser* b, CFStringRef text)
{
	if (!editorOf(b))
		return errDataNotSupported;
	return SetControlData(b->editor, kControlEntireControl, kControlEditTextCFStringTag, sizeof(text), &text);
}

static void clearHistory(Browser* b)
{
	if (b->undoText)
		CFRelease(b->undoText);
	if (b->redoText)
		CFRelease(b->redoText);
	b->undoText = b->redoText = NULL;
}

static void discardEditor(Browser* b)
{
	ControlRef editor = editorOf(b);
	b->editor = NULL;
	b->editItem = kDataBrowserNoItem;
	b->editProperty = kDataBrowserItemNoProperty;
	clearHistory(b);
	if (editor)
		DisposeControl(editor);
}

static OSStatus finishEdit(Browser* b, Boolean commit)
{
	if (!editorOf(b))
		return noErr;
	DataBrowserItemID item = b->editItem;
	DataBrowserPropertyID property = b->editProperty;
	ControlRef editor = b->editor;
	ItemData data = { .property = property };
	OSStatus status = noErr;

	if (commit && findNode(b, item))
	{
		status = copyEditorText(b, &data.text);
		if (status != noErr)
			return status;
		data.hasText = true;
		// Clear the edit target while the application receives its changed value.
		b->editor = NULL;
		status = callItemData(b, item, property, &data, true);
		releaseData(&data);
		if (b->disposed)
			return status;
		if (status != noErr && !b->editor && findNode(b, item) && IsValidControlHandle(editor))
		{
			b->editItem = item;
			b->editor = editor;
			return status;
		}
	}
	if (IsValidControlHandle(editor))
		DisposeControl(editor);
	if (!b->editor || b->editor == editor)
	{
		b->editor = NULL;
		b->editItem = kDataBrowserNoItem;
		b->editProperty = kDataBrowserItemNoProperty;
		clearHistory(b);
		if (GetControlOwner(b->control))
			SetKeyboardFocus(GetControlOwner(b->control), b->control, kBrowserPart);
	}
	notify(b, item, kDataBrowserEditStopped);
	return status;
}

OSStatus SetDataBrowserEditItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property)
{
	Browser* b = browserOf(browser);
	if (!b)
		return paramErr;
	retainBrowser(b);
	OSStatus status = finishEdit(b, true);
	if (status != noErr || b->disposed || item == kDataBrowserNoItem)
	{
		releaseBrowser(b);
		return status;
	}
	Column* column = findColumn(b, property);
	bool custom = column && column->desc.propertyType == kDataBrowserCustomType;
	if (!findNode(b, item))
		status = errDataBrowserItemNotFound;
	else if (!column)
		status = errDataBrowserPropertyNotFound;
	else if (!(column->desc.propertyFlags & kDataBrowserPropertyIsEditable) || (!custom &&
		column->desc.propertyType != kDataBrowserTextType && column->desc.propertyType != kDataBrowserIconAndTextType))
		status = errDataBrowserPropertyNotSupported;

	Rect bounds;
	WindowRef window = GetControlOwner(browser);
	if (status == noErr)
	{
		status = RevealDataBrowserItem(browser, item, property, 0);
		if (status == noErr && !b->disposed)
			status = GetDataBrowserItemPartBounds(browser, item, property, kDataBrowserPropertyContentPart, &bounds);
	}
	ItemData data = { .property = property };
	if (status == noErr && !b->disposed)
		status = callItemData(b, item, property, &data, false);
	if (status == noErr && !b->disposed)
	{
		Boolean shrink = false;
		CFStringRef text = data.text ? data.text : CFSTR("");
		if (custom && !InvokeDataBrowserEditItemUPP(browser, item, property, text, &bounds, &shrink, b->custom.u.v1.editTextCallback))
			status = errDataBrowserPropertyNotSupported;
		if (status == noErr && !b->disposed && findNode(b, item))
		{
			CGRect frame = CGRectMake(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top);
			if (window)
			{
				HIViewRef content = NULL;
				if (HIViewFindByID(HIViewGetRoot(window), kHIViewWindowContentID, &content) != noErr)
					content = HIViewGetRoot(window);
				HIViewConvertRect(&frame, content, browser);
			}
			if (shrink)
				frame.size.width = MIN(frame.size.width, textWidth(text) + 10);
			Rect local = { frame.origin.y, frame.origin.x, CGRectGetMaxY(frame), CGRectGetMaxX(frame) };
			ControlRef editor;
			status = CreateEditUnicodeTextControl(NULL, &local, text, false, NULL, &editor);
			if (status == noErr)
			{
				status = HIViewAddSubview(browser, editor);
				if (status == noErr)
				{
					b->editor = editor;
					b->editItem = item;
					b->editProperty = property;
					if (window)
						SetKeyboardFocus(window, editor, kControlFocusNextPart);
					notify(b, item, kDataBrowserEditStarted);
				}
				else
					DisposeControl(editor);
			}
		}
	}
	releaseData(&data);
	if (b->disposed && status == noErr)
		status = errDataBrowserNotConfigured;
	releaseBrowser(b);
	return status;
}

OSStatus GetDataBrowserEditItem(ControlRef browser, DataBrowserItemID* item, DataBrowserPropertyID* property)
{
	Browser* b = browserOf(browser);
	if (!b || !item || !property)
		return paramErr;
	*item = editorOf(b) ? b->editItem : kDataBrowserNoItem;
	*property = b->editor ? b->editProperty : kDataBrowserItemNoProperty;
	return noErr;
}

OSStatus SetDataBrowserEditText(ControlRef browser, CFStringRef text)
{
	Browser* b = browserOf(browser);
	if (!b || !text || CFGetTypeID(text) != CFStringGetTypeID())
		return paramErr;
	CFStringRef old = NULL;
	OSStatus status = copyEditorText(b, &old);
	if (status != noErr)
		return status;
	status = setEditorText(b, text);
	if (status == noErr)
	{
		clearHistory(b);
		b->undoText = old;
	}
	else if (old)
		CFRelease(old);
	return status;
}

OSStatus CopyDataBrowserEditText(ControlRef browser, CFStringRef* text)
{
	Browser* b = browserOf(browser);
	if (!b || !text)
		return paramErr;
	return copyEditorText(b, text);
}

OSStatus GetDataBrowserEditText(ControlRef browser, CFMutableStringRef text)
{
	if (!text || CFGetTypeID(text) != CFStringGetTypeID())
		return paramErr;
	CFStringRef copy;
	OSStatus status = CopyDataBrowserEditText(browser, &copy);
	if (status == noErr)
	{
		CFStringReplaceAll(text, copy ? copy : CFSTR(""));
		if (copy)
			CFRelease(copy);
	}
	return status;
}

static ControlEditTextSelectionRec editSelection(const Browser* b)
{
	ControlEditTextSelectionRec selection = { 0, 0 };
	GetControlData(b->editor, kControlEntireControl, kControlEditTextSelectionTag,
		sizeof(selection), &selection, NULL);
	return selection;
}

Boolean EnableDataBrowserEditCommand(ControlRef browser, DataBrowserEditCommand command)
{
	Browser* b = browserOf(browser);
	if (!b)
		return false;
	if (command == kDataBrowserEditMsgSelectAll)
		return editorOf(b) || (!(b->flags & kDataBrowserSelectOnlyOne) && b->root.count > 0);
	if (!editorOf(b))
		return false;
	if (command == kDataBrowserEditMsgUndo)
		return b->undoText != NULL;
	if (command == kDataBrowserEditMsgRedo)
		return b->redoText != NULL;
	if (command == kDataBrowserEditMsgPaste)
	{
		ScrapRef scrap;
		Size size;
		return GetCurrentScrap(&scrap) == noErr &&
			(GetScrapFlavorSize(scrap, kScrapFlavorTypeUnicode, &size) == noErr ||
			 GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == noErr);
	}
	if (command == kDataBrowserEditMsgCopy || command == kDataBrowserEditMsgCut || command == kDataBrowserEditMsgClear)
	{
		ControlEditTextSelectionRec selection = editSelection(b);
		return selection.selStart != selection.selEnd;
	}
	return false;
}

static OSStatus copySelectionToScrap(CFStringRef text, CFRange range)
{
	CFStringRef part = CFStringCreateWithSubstring(NULL, text, range);
	if (!part)
		return memFullErr;
	CFDataRef bytes = CFStringCreateExternalRepresentation(NULL, part,
		CFByteOrderGetCurrent() == CFByteOrderBigEndian ? kCFStringEncodingUTF16BE : kCFStringEncodingUTF16LE, 0);
	CFRelease(part);
	if (!bytes)
		return memFullErr;
	ScrapRef scrap;
	OSStatus status = ClearCurrentScrap();
	if (status == noErr)
		status = GetCurrentScrap(&scrap);
	if (status == noErr)
		status = PutScrapFlavor(scrap, kScrapFlavorTypeUnicode, kScrapFlavorMaskNone, CFDataGetLength(bytes),
			CFDataGetBytePtr(bytes));
	CFRelease(bytes);
	return status;
}

static CFStringRef copyScrapText(void)
{
	ScrapRef scrap;
	Size size;
	ScrapFlavorType type = kScrapFlavorTypeUnicode;
	if (GetCurrentScrap(&scrap) != noErr)
		return NULL;
	if (GetScrapFlavorSize(scrap, type, &size) != noErr)
	{
		type = kScrapFlavorTypeText;
		if (GetScrapFlavorSize(scrap, type, &size) != noErr)
			return NULL;
	}
	UInt8* bytes = malloc(size ? size : 1);
	if (!bytes)
		return NULL;
	CFStringRef text = NULL;
	if (GetScrapFlavorData(scrap, type, &size, bytes) == noErr)
		text = type == kScrapFlavorTypeUnicode ?
			CFStringCreateWithCharacters(NULL, (const UniChar*) bytes, size / sizeof(UniChar)) :
			CFStringCreateWithBytes(NULL, bytes, size, kCFStringEncodingMacRoman, false);
	free(bytes);
	return text;
}

OSStatus ExecuteDataBrowserEditCommand(ControlRef browser, DataBrowserEditCommand command)
{
	Browser* b = browserOf(browser);
	if (!b)
		return paramErr;
	if (!EnableDataBrowserEditCommand(browser, command))
		return errDataBrowserPropertyNotSupported;
	if (command == kDataBrowserEditMsgSelectAll && !b->editor)
	{
		IDList rows = visibleRows(b);
		OSStatus status = SetDataBrowserSelectedItems(browser, rows.count, rows.ids, kDataBrowserItemsAssign);
		free(rows.ids);
		return status;
	}

	CFStringRef text = NULL;
	OSStatus status = copyEditorText(b, &text);
	if (status != noErr)
		return status;
	if (!text)
		text = CFRetain(CFSTR(""));
	CFIndex length = CFStringGetLength(text);
	ControlEditTextSelectionRec selection = editSelection(b);

	if (command == kDataBrowserEditMsgUndo || command == kDataBrowserEditMsgRedo)
	{
		CFStringRef* source = command == kDataBrowserEditMsgUndo ? &b->undoText : &b->redoText;
		CFStringRef* target = command == kDataBrowserEditMsgUndo ? &b->redoText : &b->undoText;
		status = setEditorText(b, *source);
		if (status == noErr)
		{
			if (*target)
				CFRelease(*target);
			*target = CFRetain(text);
			CFRelease(*source);
			*source = NULL;
		}
	}
	else if (command == kDataBrowserEditMsgSelectAll)
	{
		selection.selStart = 0;
		selection.selEnd = MIN(length, INT16_MAX);
		status = SetControlData(b->editor, kControlEntireControl, kControlEditTextSelectionTag, sizeof(selection), &selection);
	}
	else
	{
		CFIndex start = MAX(0, MIN(length, MIN(selection.selStart, selection.selEnd)));
		CFIndex end = MAX(start, MIN(length, MAX(selection.selStart, selection.selEnd)));
		CFRange range = CFRangeMake(start, end - start);
		if (command == kDataBrowserEditMsgCopy || command == kDataBrowserEditMsgCut)
			status = copySelectionToScrap(text, range);
		if (status == noErr && command != kDataBrowserEditMsgCopy)
		{
			CFMutableStringRef replacement = CFStringCreateMutableCopy(NULL, 0, text);
			CFStringRef insert = command == kDataBrowserEditMsgPaste ? copyScrapText() : CFRetain(CFSTR(""));
			if (!replacement || !insert)
				status = memFullErr;
			else
			{
				CFStringReplace(replacement, range, insert);
				status = SetDataBrowserEditText(browser, replacement);
				if (status == noErr)
				{
					selection.selStart = selection.selEnd = MIN(start + CFStringGetLength(insert), INT16_MAX);
					SetControlData(b->editor, kControlEntireControl, kControlEditTextSelectionTag,
						sizeof(selection), &selection);
				}
			}
			if (replacement)
				CFRelease(replacement);
			if (insert)
				CFRelease(insert);
		}
	}
	CFRelease(text);
	return status;
}

static Boolean appendNumber(CFMutableArrayRef array, CFNumberType type, SInt32 number)
{
	SInt16 small = (SInt16) number;
	CFNumberRef value = CFNumberCreate(NULL, type, type == kCFNumberSInt16Type ? (const void*) &small : (const void*) &number);

	if (!value)
		return false;
	CFArrayAppendValue(array, value);
	CFRelease(value);
	return true;
}

// The number at an index of an array of the state
static Boolean numberAt(CFArrayRef array, CFIndex index, SInt32* number)
{
	if (!array || index >= CFArrayGetCount(array))
		return false;

	CFTypeRef value = CFArrayGetValueAtIndex(array, index);

	return CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberSInt32Type, number);
}

// QUIRK: the dictionary programs store has "SORTCOL" and, when there are columns, "COLUMNS" (IDs in display order),
// "SORTDIR" and "COLWIDS" (one element per column). Not documented. Evidence: black-box observation on Mac OS X
// 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_control_definitions.c
OSStatus GetDataBrowserUserState(ControlRef browser, CFDictionaryRef* stateInfo)
{
	Browser* b = browserOf(browser);
	if (!b || !stateInfo)
		return paramErr;

	CFMutableDictionaryRef state = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!state)
		return memFullErr;

	SInt32 sortColumn = (SInt32) b->sortProperty;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &sortColumn);
	Boolean complete = number != NULL;

	if (number)
	{
		CFDictionarySetValue(state, CFSTR("SORTCOL"), number);
		CFRelease(number);
	}
	if (b->columnCount && complete)
	{
		CFMutableArrayRef columns = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		CFMutableArrayRef orders = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		CFMutableArrayRef widths = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);

		complete = columns && orders && widths;
		for (UInt32 i = 0; complete && i < b->columnCount; i++)
		{
			const Column* column = &b->columns[i];
			DataBrowserPropertyID property = column->desc.propertyID;

			complete = appendNumber(columns, kCFNumberSInt32Type, (SInt32) property) &&
				appendNumber(orders, kCFNumberSInt32Type, property == b->sortProperty ? b->sortOrder : column->initialOrder) &&
				appendNumber(widths, kCFNumberSInt16Type, columnWidthOf(b, column));
		}
		if (complete)
		{
			CFDictionarySetValue(state, CFSTR("COLUMNS"), columns);
			CFDictionarySetValue(state, CFSTR("SORTDIR"), orders);
			CFDictionarySetValue(state, CFSTR("COLWIDS"), widths);
		}
		if (columns)
			CFRelease(columns);
		if (orders)
			CFRelease(orders);
		if (widths)
			CFRelease(widths);
	}
	if (!complete)
	{
		CFRelease(state);
		return memFullErr;
	}
	*stateInfo = state;
	return noErr;
}

OSStatus SetDataBrowserUserState(ControlRef browser, CFDictionaryRef stateInfo)
{
	Browser* b = browserOf(browser);
	if (!b || !stateInfo || CFGetTypeID(stateInfo) != CFDictionaryGetTypeID())
		return paramErr;

	CFArrayRef columns = CFDictionaryGetValue(stateInfo, CFSTR("COLUMNS"));
	CFArrayRef orders = CFDictionaryGetValue(stateInfo, CFSTR("SORTDIR"));
	CFArrayRef widths = CFDictionaryGetValue(stateInfo, CFSTR("COLWIDS"));
	CFTypeRef sortValue = CFDictionaryGetValue(stateInfo, CFSTR("SORTCOL"));
	SInt32 sortColumn = 0;

	if ((columns && CFGetTypeID(columns) != CFArrayGetTypeID()) || (orders && CFGetTypeID(orders) != CFArrayGetTypeID()) ||
	    (widths && CFGetTypeID(widths) != CFArrayGetTypeID()) || !sortValue || CFGetTypeID(sortValue) != CFNumberGetTypeID() ||
	    !CFNumberGetValue(sortValue, kCFNumberSInt32Type, &sortColumn))
		return paramErr;

	retainBrowser(b);
	UInt32 position = 0;
	DataBrowserSortOrder order = b->sortOrder;

	for (CFIndex i = 0; columns && i < CFArrayGetCount(columns) && !b->disposed; i++)
	{
		SInt32 id, width, direction;

		if (!numberAt(columns, i, &id) || !findColumn(b, id))
			continue;
		if (id == sortColumn && numberAt(orders, i, &direction) &&
		    (direction == kDataBrowserOrderIncreasing || direction == kDataBrowserOrderDecreasing))
			order = direction;
		if (position < b->columnCount)
			SetDataBrowserTableViewColumnPosition(browser, id, position++);
		if (numberAt(widths, i, &width) && width >= 0 && width <= INT16_MAX)
			SetDataBrowserTableViewNamedColumnWidth(browser, id, width);
	}
	OSStatus status = noErr;
	if (!b->disposed && sortColumn && findColumn(b, sortColumn))
	{
		b->sortProperty = sortColumn;
		b->sortOrder = order;
		status = sortContainer(b, kDataBrowserNoItem, true);
		update(b);
	}
	releaseBrowser(b);
	return status;
}

static Boolean validAXItem(Browser* b, const DataBrowserAccessibilityItemInfoV0* info)
{
	Node* node = info->item ? findNode(b, info->item) : NULL;

	return node && node->parent->id == info->container &&
		(!info->columnProperty || findColumn(b, info->columnProperty));
}

static BrowserAXItem* findAXItem(AXServerToken token, Browser** browser)
{
	for (Browser* b = browsers; b; b = b->next)
	{
		for (BrowserAXItem* item = b->accessibleItems; item; item = item->next)
		{
			if (item->token == token && validAXItem(b, &item->info))
			{
				*browser = b;
				return item;
			}
		}
	}
	return NULL;
}

static AXError namesForBrowserItem(AXServerToken token, CFArrayRef* names)
{
	if (!pthread_main_np())
		return kAXErrorCannotComplete;
	Browser* b;
	if (!findAXItem(token, &b))
		return kAXErrorInvalidUIElement;
	const void* fields[] = { CFSTR("AXRole"), CFSTR("AXSelected"), CFSTR("AXValue"), CFSTR("AXPosition"), CFSTR("AXSize") };
	*names = CFArrayCreate(NULL, fields, sizeof(fields) / sizeof(fields[0]), &kCFTypeArrayCallBacks);
	return *names ? kAXErrorSuccess : kAXErrorFailure;
}

static AXError valueForBrowserItem(AXServerToken token, CFStringRef attribute, CFTypeRef* value)
{
	if (!pthread_main_np())
		return kAXErrorCannotComplete;
	Browser* b;
	BrowserAXItem* item = findAXItem(token, &b);
	if (!item)
		return kAXErrorInvalidUIElement;
	DataBrowserAccessibilityItemInfoV0 info = item->info;
	if (CFEqual(attribute, CFSTR("AXRole")))
		*value = CFRetain(info.columnProperty ? CFSTR("AXCell") : CFSTR("AXRow"));
	else if (CFEqual(attribute, CFSTR("AXSelected")))
		*value = CFRetain(IsDataBrowserItemSelected(b->control, info.item) ? kCFBooleanTrue : kCFBooleanFalse);
	else if (CFEqual(attribute, CFSTR("AXValue")))
	{
		ItemData data = { .property = info.columnProperty };
		retainBrowser(b);
		callItemData(b, info.item, info.columnProperty, &data, false);
		*value = data.text ? CFRetain(data.text) : NULL;
		releaseData(&data);
		releaseBrowser(b);
	}
	else if (CFEqual(attribute, CFSTR("AXPosition")) || CFEqual(attribute, CFSTR("AXSize")))
	{
		Rect bounds, windowBounds;
		WindowRef window = GetControlOwner(b->control);
		if (!window || GetWindowBounds(window, kWindowContentRgn, &windowBounds) != noErr ||
		    GetDataBrowserItemPartBounds(b->control, info.item, info.columnProperty, info.propertyPart, &bounds) != noErr)
			return kAXErrorNoValue;
		CGPoint point = CGPointMake(windowBounds.left + bounds.left, windowBounds.top + bounds.top);
		CGSize size = CGSizeMake(bounds.right - bounds.left, bounds.bottom - bounds.top);
		*value = CFEqual(attribute, CFSTR("AXPosition")) ? AXValueCreate(kAXValueCGPointType, &point) :
			AXValueCreate(kAXValueCGSizeType, &size);
	}
	else
		return kAXErrorAttributeUnsupported;
	return *value ? kAXErrorSuccess : kAXErrorNoValue;
}

static AXError browserNoNames(AXServerToken token, CFArrayRef* result)
{
	Browser* browser;
	if (!pthread_main_np())
		return kAXErrorCannotComplete;
	if (!findAXItem(token, &browser))
		return kAXErrorInvalidUIElement;
	*result = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	return *result ? kAXErrorSuccess : kAXErrorFailure;
}

static AXError browserNoCount(AXServerToken token, CFStringRef attribute, CFIndex* result)
{
	return kAXErrorAttributeUnsupported;
}

static AXError browserNoValues(AXServerToken token, CFStringRef attribute, CFIndex index, CFIndex count, CFArrayRef* result)
{
	return kAXErrorAttributeUnsupported;
}

static AXError browserSettable(AXServerToken token, CFStringRef attribute, Boolean* allowed)
{
	if (!pthread_main_np())
		return kAXErrorCannotComplete;
	Browser* browser;
	if (!findAXItem(token, &browser))
		return kAXErrorInvalidUIElement;
	*allowed = false;
	return kAXErrorSuccess;
}

static AXError browserNoSet(AXServerToken token, CFStringRef attribute, CFTypeRef value)
{
	return kAXErrorAttributeUnsupported;
}

static AXError browserNoParameterizedValue(AXServerToken token, CFStringRef attribute, CFTypeRef parameter, CFTypeRef* result)
{
	return kAXErrorParameterizedAttributeUnsupported;
}

static AXError browserNoActionDescription(AXServerToken token, CFStringRef action, CFStringRef* result)
{
	return kAXErrorActionUnsupported;
}

static AXError browserNoAction(AXServerToken token, CFStringRef action)
{
	return kAXErrorActionUnsupported;
}

static AXError browserNoElementAtPosition(AXServerToken token, float x, float y, AXUIElementRef* result)
{
	return kAXErrorNoValue;
}

static Boolean ensureBrowserAXServer(void)
{
	static const AXServerCallbacks callbacks = {
		.copyAttributeNames = namesForBrowserItem,
		.copyAttributeValue = valueForBrowserItem,
		.getAttributeValueCount = browserNoCount,
		.copyAttributeValues = browserNoValues,
		.isAttributeSettable = browserSettable,
		.setAttributeValue = browserNoSet,
		.copyParameterizedAttributeNames = browserNoNames,
		.copyParameterizedAttributeValue = browserNoParameterizedValue,
		.copyActionNames = browserNoNames,
		.copyActionDescription = browserNoActionDescription,
		.performAction = browserNoAction,
		.copyElementAtPosition = browserNoElementAtPosition
	};
	static Boolean running;

	if (!running)
		running = AXServerStartAlternate(&callbacks, kAXServerSecondAlternateTokenBit) == kAXErrorSuccess;
	return running;
}

AXUIElementRef AXUIElementCreateWithDataBrowserAndItemInfo(ControlRef inDataBrowser, const DataBrowserAccessibilityItemInfo* inInfo)
{
	Browser* b = browserOf(inDataBrowser);
	if (!b || !inInfo || inInfo->version > 1 || !pthread_main_np())
		return NULL;

	DataBrowserAccessibilityItemInfoV0 info;
	if (inInfo->version == 0)
		info = inInfo->u.v0;
	else
	{
		const DataBrowserAccessibilityItemInfoV1* record = &inInfo->u.v1;
		info = (DataBrowserAccessibilityItemInfoV0) { record->container, record->item, record->columnProperty, record->propertyPart };
		if (!info.item && GetDataBrowserTableViewItemID(inDataBrowser, record->rowIndex, &info.item) == noErr)
		{
			Node* node = findNode(b, info.item);
			info.container = node->parent->id;
		}
	}
	if (!validAXItem(b, &info) || !ensureBrowserAXServer())
		return NULL;
	for (BrowserAXItem* item = b->accessibleItems; item; item = item->next)
	{
		if (item->info.container == info.container && item->info.item == info.item &&
		    item->info.columnProperty == info.columnProperty && item->info.propertyPart == info.propertyPart)
			return AXServerCreateElement(item->token);
	}

	static AXServerToken nextToken = kAXServerSecondAlternateTokenBit;
	BrowserAXItem* item = malloc(sizeof(*item));
	if (!item)
		return NULL;
	item->token = nextToken++;
	item->info = info;
	AXUIElementRef element = AXServerCreateElement(item->token);
	if (!element)
	{
		free(item);
		return NULL;
	}
	item->next = b->accessibleItems;
	b->accessibleItems = item;
	return element;
}

OSStatus AXUIElementGetDataBrowserItemInfo(AXUIElementRef inElement, ControlRef inDataBrowser,
	UInt32 inDesiredInfoVersion, DataBrowserAccessibilityItemInfo* outInfo)
{
	Browser* b = browserOf(inDataBrowser), *owner = NULL;
	AXServerToken token;
	if (!b || !inElement || !outInfo || inDesiredInfoVersion > 1 || !pthread_main_np())
		return paramErr;
	if (!AXServerGetToken(inElement, &token))
		return kAXErrorInvalidUIElement;
	BrowserAXItem* item = findAXItem(token, &owner);
	if (!item || owner != b)
		return kAXErrorInvalidUIElement;

	if (inDesiredInfoVersion == 0)
		outInfo->u.v0 = item->info;
	else
	{
		DataBrowserTableViewRowIndex row;
		DataBrowserTableViewColumnIndex column = 0;
		OSStatus status = GetDataBrowserTableViewItemRow(inDataBrowser, item->info.item, &row);
		if (status != noErr)
			return status;
		if (item->info.columnProperty)
		{
			status = GetDataBrowserTableViewColumnPosition(inDataBrowser, item->info.columnProperty, &column);
			if (status != noErr)
				return status;
		}
		outInfo->u.v1 = (DataBrowserAccessibilityItemInfoV1) {
			item->info.container, item->info.item, item->info.columnProperty, item->info.propertyPart, row, column
		};
	}
	outInfo->version = inDesiredInfoVersion;
	return noErr;
}
#endif
