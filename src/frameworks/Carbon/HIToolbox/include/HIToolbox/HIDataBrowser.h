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

#ifndef _HITOOLBOX_HIDATABROWSER_H_
#define _HITOOLBOX_HIDATABROWSER_H_

// The Data Browser control (Data Browser Reference; 32-bit only). The list view is implemented.

#include <HIToolbox/Controls.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/Drag.h>
#include <HIToolbox/MacHelp.h>
#include <HIServices/Icons.h>

#include <HIToolbox/CarbonEventsCore.h>
#include <HIServices/AXUIElement.h>

#pragma pack(push, 2)

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kControlKindDataBrowser = 'datb'
};

enum {
	errDataBrowserNotConfigured = -4970,
	errDataBrowserItemNotFound = -4971,
	errDataBrowserPropertyNotFound = -4972,
	errDataBrowserInvalidPropertyPart = -4973,
	errDataBrowserInvalidPropertyData = -4974,
	errDataBrowserItemNotAdded = -4975,
	errDataBrowserPropertyNotSupported = -4979
};

typedef OSType DataBrowserViewStyle;
enum {
	kDataBrowserNoView = 0x3F3F3F3F,
	kDataBrowserListView = 'lstv',
	kDataBrowserColumnView = 'clmv'
};

typedef UInt32 DataBrowserSelectionFlags;
enum {
	kDataBrowserDragSelect = 1 << 0,
	kDataBrowserSelectOnlyOne = 1 << 1,
	kDataBrowserResetSelection = 1 << 2,
	kDataBrowserCmdTogglesSelection = 1 << 3,
	kDataBrowserNoDisjointSelection = 1 << 4,
	kDataBrowserAlwaysExtendSelection = 1 << 5,
	kDataBrowserNeverEmptySelectionSet = 1 << 6
};

typedef UInt16 DataBrowserSortOrder;
enum {
	kDataBrowserOrderUndefined = 0,
	kDataBrowserOrderIncreasing = 1,
	kDataBrowserOrderDecreasing = 2
};

typedef unsigned long DataBrowserItemID;
enum {
	kDataBrowserNoItem = 0
};

typedef UInt32 DataBrowserItemState;
enum {
	kDataBrowserItemNoState = 0,
	kDataBrowserItemAnyState = (unsigned int) -1,
	kDataBrowserItemIsSelected = 1 << 0,
	kDataBrowserContainerIsOpen = 1 << 1,
	kDataBrowserItemIsDragTarget = 1 << 2
};

typedef UInt8 DataBrowserRevealOptions;
enum {
	kDataBrowserRevealOnly = 0,
	kDataBrowserRevealAndCenterInView = 1 << 0,
	kDataBrowserRevealWithoutSelecting = 1 << 1
};

typedef UInt32 DataBrowserSetOption;
enum {
	kDataBrowserItemsAdd = 0,
	kDataBrowserItemsAssign = 1,
	kDataBrowserItemsToggle = 2,
	kDataBrowserItemsRemove = 3
};

typedef UInt32 DataBrowserItemNotification;
enum {
	kDataBrowserItemAdded = 1,
	kDataBrowserItemRemoved = 2,
	kDataBrowserEditStarted = 3,
	kDataBrowserEditStopped = 4,
	kDataBrowserItemSelected = 5,
	kDataBrowserItemDeselected = 6,
	kDataBrowserItemDoubleClicked = 7,
	kDataBrowserContainerOpened = 8,
	kDataBrowserContainerClosing = 9,
	kDataBrowserContainerClosed = 10,
	kDataBrowserContainerSorting = 11,
	kDataBrowserContainerSorted = 12,
	kDataBrowserUserStateChanged = 13,
	kDataBrowserSelectionSetChanged = 14,
	kDataBrowserTargetChanged = 15,
	kDataBrowserUserToggledContainer = 16
};

typedef unsigned long DataBrowserPropertyID;
enum {
	kDataBrowserItemNoProperty = 0,
	kDataBrowserItemIsActiveProperty = 1,
	kDataBrowserItemIsSelectableProperty = 2,
	kDataBrowserItemIsEditableProperty = 3,
	kDataBrowserItemIsContainerProperty = 4,
	kDataBrowserContainerIsOpenableProperty = 5,
	kDataBrowserContainerIsClosableProperty = 6,
	kDataBrowserContainerIsSortableProperty = 7,
	kDataBrowserItemSelfIdentityProperty = 8,
	kDataBrowserContainerAliasIDProperty = 9,
	kDataBrowserColumnViewPreviewProperty = 10,
	kDataBrowserItemParentContainerProperty = 11
};

typedef OSType DataBrowserPropertyType;
enum {
	kDataBrowserCustomType = 0x3F3F3F3F,
	kDataBrowserIconType = 'icnr',
	kDataBrowserTextType = 'text',
	kDataBrowserDateTimeType = 'date',
	kDataBrowserSliderType = 'sldr',
	kDataBrowserCheckboxType = 'chbx',
	kDataBrowserProgressBarType = 'prog',
	kDataBrowserRelevanceRankType = 'rank',
	kDataBrowserPopupMenuType = 'menu',
	kDataBrowserIconAndTextType = 'ticn'
};

typedef OSType DataBrowserPropertyPart;
enum {
	kDataBrowserPropertyEnclosingPart = 0,
	kDataBrowserPropertyContentPart = '----',
	kDataBrowserPropertyDisclosurePart = 'disc',
	kDataBrowserPropertyTextPart = kDataBrowserTextType,
	kDataBrowserPropertyIconPart = kDataBrowserIconType,
	kDataBrowserPropertyCheckboxPart = kDataBrowserCheckboxType
};

typedef UInt32 DataBrowserPropertyFlags;
enum {
	kDataBrowserDefaultPropertyFlags = 0,
	kDataBrowserPropertyIsMutable = 1 << 0,
	kDataBrowserPropertyIsEditable = kDataBrowserPropertyIsMutable,
	kDataBrowserCheckboxTriState = 1 << 8,
	kDataBrowserDateTimeRelative = 1 << 8,
	kDataBrowserDateTimeDateOnly = 1 << 9,
	kDataBrowserDateTimeTimeOnly = 1 << 10,
	kDataBrowserDateTimeSecondsToo = 1 << 11,
	kDataBrowserListViewSelectionColumn = 1 << 16,
	kDataBrowserListViewMovableColumn = 1 << 17,
	kDataBrowserListViewSortableColumn = 1 << 18,
	kDataBrowserListViewTypeSelectColumn = 1 << 19,
	kDataBrowserListViewNoGapForIconInHeaderButton = 1 << 20,
	kDataBrowserListViewDefaultColumnFlags = kDataBrowserListViewMovableColumn + kDataBrowserListViewSortableColumn
};

struct DataBrowserPropertyDesc {
	DataBrowserPropertyID propertyID;
	DataBrowserPropertyType propertyType;
	DataBrowserPropertyFlags propertyFlags;
};
typedef struct DataBrowserPropertyDesc DataBrowserPropertyDesc;

enum {
	kDataBrowserAttributeNone = 0,
	kDataBrowserAttributeColumnViewResizeWindow = 1 << 0,
	kDataBrowserAttributeListViewAlternatingRowColors = 1 << 1,
	kDataBrowserAttributeListViewDrawColumnDividers = 1 << 2,
	kDataBrowserAttributeAutoHideScrollBars = 1 << 3,
	kDataBrowserAttributeReserveGrowBoxSpace = 1 << 4
};

typedef void* DataBrowserItemDataRef;

typedef void (*DataBrowserItemProcPtr)(DataBrowserItemID item, DataBrowserItemState state, void* clientData);
typedef DataBrowserItemProcPtr DataBrowserItemUPP;
typedef OSStatus (*DataBrowserItemDataProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property, DataBrowserItemDataRef itemData, Boolean setValue);
typedef DataBrowserItemDataProcPtr DataBrowserItemDataUPP;
typedef Boolean (*DataBrowserItemCompareProcPtr)(ControlRef browser, DataBrowserItemID itemOne, DataBrowserItemID itemTwo, DataBrowserPropertyID sortProperty);
typedef DataBrowserItemCompareProcPtr DataBrowserItemCompareUPP;
typedef void (*DataBrowserItemNotificationProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message);
typedef DataBrowserItemNotificationProcPtr DataBrowserItemNotificationUPP;
typedef void (*DataBrowserItemNotificationWithItemProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message, DataBrowserItemDataRef itemData);
typedef DataBrowserItemNotificationWithItemProcPtr DataBrowserItemNotificationWithItemUPP;
typedef Boolean (*DataBrowserAddDragItemProcPtr)(ControlRef browser, DragRef theDrag, DataBrowserItemID item, DragItemRef* itemRef);
typedef DataBrowserAddDragItemProcPtr DataBrowserAddDragItemUPP;
typedef Boolean (*DataBrowserAcceptDragProcPtr)(ControlRef browser, DragRef theDrag, DataBrowserItemID item);
typedef DataBrowserAcceptDragProcPtr DataBrowserAcceptDragUPP;
typedef void (*DataBrowserPostProcessDragProcPtr)(ControlRef browser, DragRef theDrag, OSStatus trackDragResult);
typedef DataBrowserPostProcessDragProcPtr DataBrowserPostProcessDragUPP;

#if !__LP64__
typedef void (*DataBrowserItemHelpContentProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	HMContentRequest inRequest, HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent);
typedef DataBrowserItemHelpContentProcPtr DataBrowserItemHelpContentUPP;
#endif
typedef void (*DataBrowserGetContextualMenuProcPtr)(ControlRef browser, MenuRef* menu, UInt32* helpType,
	CFStringRef* helpItemString, AEDesc* selection);
typedef DataBrowserGetContextualMenuProcPtr DataBrowserGetContextualMenuUPP;
typedef void (*DataBrowserSelectContextualMenuProcPtr)(ControlRef browser, MenuRef menu, UInt32 selectionType, SInt16 menuID,
	MenuItemIndex menuItem);
typedef DataBrowserSelectContextualMenuProcPtr DataBrowserSelectContextualMenuUPP;
typedef Boolean (*DataBrowserReceiveDragProcPtr)(ControlRef browser, DragReference theDrag, DataBrowserItemID item);
typedef DataBrowserReceiveDragProcPtr DataBrowserReceiveDragUPP;

enum {
	kDataBrowserLatestCallbacks = 0
};

struct DataBrowserCallbacks {
	UInt32 version;
	union {
		struct {
			DataBrowserItemDataUPP itemDataCallback;
			DataBrowserItemCompareUPP itemCompareCallback;
			DataBrowserItemNotificationUPP itemNotificationCallback;
			DataBrowserAddDragItemUPP addDragItemCallback;
			DataBrowserAcceptDragUPP acceptDragCallback;
			DataBrowserReceiveDragUPP receiveDragCallback;
			DataBrowserPostProcessDragUPP postProcessDragCallback;
#if !__LP64__
			DataBrowserItemHelpContentUPP itemHelpContentCallback;
#else
			void* itemHelpContentCallback;
#endif
			DataBrowserGetContextualMenuUPP getContextualMenuCallback;
			DataBrowserSelectContextualMenuUPP selectContextualMenuCallback;
		} v1;
	} u;
};
typedef struct DataBrowserCallbacks DataBrowserCallbacks;

#define InitializeDataBrowserCallbacks(callbacks, vers) \
	do { (callbacks)->version = (vers); InitDataBrowserCallbacks(callbacks); } while (0)

struct DataBrowserListViewHeaderDesc {
	UInt32 version;
	UInt16 minimumWidth;
	UInt16 maximumWidth;
	SInt16 titleOffset;
	CFStringRef titleString;
	DataBrowserSortOrder initialOrder;
	ControlFontStyleRec btnFontStyle;
	ControlButtonContentInfo btnContentInfo;
};
typedef struct DataBrowserListViewHeaderDesc DataBrowserListViewHeaderDesc;

typedef DataBrowserPropertyDesc DataBrowserTableViewColumnDesc;
typedef DataBrowserPropertyID DataBrowserTableViewColumnID;
typedef UInt32 DataBrowserTableViewRowIndex;
typedef UInt32 DataBrowserTableViewColumnIndex;

struct DataBrowserListViewColumnDesc {
	DataBrowserTableViewColumnDesc propertyDesc;
	DataBrowserListViewHeaderDesc headerBtnDesc;
};
typedef struct DataBrowserListViewColumnDesc DataBrowserListViewColumnDesc;

enum {
	kDataBrowserListViewLatestHeaderDesc = 0,
	kDataBrowserTableViewLastColumn = -1,
	kDataBrowserListViewAppendColumn = kDataBrowserTableViewLastColumn
};

#ifndef __LP64__

DataBrowserItemDataUPP NewDataBrowserItemDataUPP(DataBrowserItemDataProcPtr userRoutine);
void DisposeDataBrowserItemDataUPP(DataBrowserItemDataUPP userUPP);
DataBrowserItemCompareUPP NewDataBrowserItemCompareUPP(DataBrowserItemCompareProcPtr userRoutine);
void DisposeDataBrowserItemCompareUPP(DataBrowserItemCompareUPP userUPP);
DataBrowserItemNotificationUPP NewDataBrowserItemNotificationUPP(DataBrowserItemNotificationProcPtr userRoutine);
void DisposeDataBrowserItemNotificationUPP(DataBrowserItemNotificationUPP userUPP);
DataBrowserItemNotificationWithItemUPP NewDataBrowserItemNotificationWithItemUPP(DataBrowserItemNotificationWithItemProcPtr userRoutine);
void DisposeDataBrowserItemNotificationWithItemUPP(DataBrowserItemNotificationWithItemUPP userUPP);
DataBrowserItemUPP NewDataBrowserItemUPP(DataBrowserItemProcPtr userRoutine);
void DisposeDataBrowserItemUPP(DataBrowserItemUPP userUPP);

typedef UInt32 DataBrowserMetric;
typedef UInt32 DataBrowserSelectionAnchorDirection;
typedef UInt32 DataBrowserEditCommand;
typedef UInt32 DataBrowserTableViewHiliteStyle;

enum {
	kDataBrowserMetricCellContentInset = 1,
	kDataBrowserMetricIconAndTextGap = 2,
	kDataBrowserMetricDisclosureColumnEdgeInset = 3,
	kDataBrowserMetricDisclosureTriangleAndContentGap = 4,
	kDataBrowserMetricDisclosureColumnPerDepthGap = 5,
	kDataBrowserMetricLast = kDataBrowserMetricDisclosureColumnPerDepthGap
};

enum {
	kDataBrowserSelectionAnchorUp = 0,
	kDataBrowserSelectionAnchorDown = 1,
	kDataBrowserSelectionAnchorLeft = 2,
	kDataBrowserSelectionAnchorRight = 3
};

enum {
	kDataBrowserEditMsgUndo = kHICommandUndo,
	kDataBrowserEditMsgRedo = kHICommandRedo,
	kDataBrowserEditMsgCut = kHICommandCut,
	kDataBrowserEditMsgCopy = kHICommandCopy,
	kDataBrowserEditMsgPaste = kHICommandPaste,
	kDataBrowserEditMsgClear = kHICommandClear,
	kDataBrowserEditMsgSelectAll = kHICommandSelectAll
};

enum {
	kDataBrowserTableViewMinimalHilite = 0,
	kDataBrowserTableViewFillHilite = 1
};

OSStatus CreateDataBrowserControl(WindowRef window, const Rect* boundsRect, DataBrowserViewStyle style, ControlRef* outControl);
OSStatus GetDataBrowserViewStyle(ControlRef browser, DataBrowserViewStyle* style);
OSStatus SetDataBrowserViewStyle(ControlRef browser, DataBrowserViewStyle style);
OSStatus DataBrowserChangeAttributes(ControlRef inDataBrowser, OptionBits inAttributesToSet, OptionBits inAttributesToClear);
OSStatus DataBrowserGetAttributes(ControlRef inDataBrowser, OptionBits* outAttributes);

OSStatus InitDataBrowserCallbacks(DataBrowserCallbacks* callbacks);
OSStatus GetDataBrowserCallbacks(ControlRef browser, DataBrowserCallbacks* callbacks);
OSStatus SetDataBrowserCallbacks(ControlRef browser, const DataBrowserCallbacks* callbacks);

OSStatus AddDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty);
OSStatus RemoveDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty);
OSStatus UpdateDataBrowserItems(ControlRef browser, DataBrowserItemID container, ItemCount numItems, const DataBrowserItemID* items, DataBrowserPropertyID preSortProperty, DataBrowserPropertyID propertyID);
OSStatus GetDataBrowserItems(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, Handle items);
OSStatus GetDataBrowserItemCount(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, ItemCount* numItems);
OSStatus ForEachDataBrowserItem(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state, DataBrowserItemUPP callback, void* clientData);
Boolean IsDataBrowserItemSelected(ControlRef browser, DataBrowserItemID item);
OSStatus GetDataBrowserItemState(ControlRef browser, DataBrowserItemID item, DataBrowserItemState* state);
OSStatus RevealDataBrowserItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID propertyID, DataBrowserRevealOptions options);
OSStatus SetDataBrowserSelectedItems(ControlRef browser, ItemCount numItems, const DataBrowserItemID* items, DataBrowserSetOption operation);
OSStatus SetDataBrowserSelectionFlags(ControlRef browser, DataBrowserSelectionFlags selectionFlags);
OSStatus GetDataBrowserSelectionFlags(ControlRef browser, DataBrowserSelectionFlags* selectionFlags);
OSStatus GetDataBrowserSelectionAnchor(ControlRef browser, DataBrowserItemID* first, DataBrowserItemID* last);
OSStatus OpenDataBrowserContainer(ControlRef browser, DataBrowserItemID container);
OSStatus CloseDataBrowserContainer(ControlRef browser, DataBrowserItemID container);

OSStatus SetDataBrowserSortProperty(ControlRef browser, DataBrowserPropertyID property);
OSStatus GetDataBrowserSortProperty(ControlRef browser, DataBrowserPropertyID* property);
OSStatus SetDataBrowserSortOrder(ControlRef browser, DataBrowserSortOrder order);
OSStatus GetDataBrowserSortOrder(ControlRef browser, DataBrowserSortOrder* order);
OSStatus SortDataBrowserContainer(ControlRef browser, DataBrowserItemID container, Boolean sortChildren);

OSStatus SetDataBrowserScrollPosition(ControlRef browser, UInt32 top, UInt32 left);
OSStatus GetDataBrowserScrollPosition(ControlRef browser, UInt32* top, UInt32* left);
OSStatus SetDataBrowserHasScrollBars(ControlRef browser, Boolean horiz, Boolean vert);
OSStatus GetDataBrowserHasScrollBars(ControlRef browser, Boolean* horiz, Boolean* vert);
OSStatus GetDataBrowserItemPartBounds(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property, DataBrowserPropertyPart part, Rect* bounds);

OSStatus RemoveDataBrowserTableViewColumn(ControlRef browser, DataBrowserTableViewColumnID column);
OSStatus GetDataBrowserTableViewColumnCount(ControlRef browser, UInt32* numColumns);
OSStatus GetDataBrowserTableViewColumnProperty(ControlRef browser, DataBrowserTableViewColumnIndex column, DataBrowserTableViewColumnID* property);
OSStatus SetDataBrowserTableViewRowHeight(ControlRef browser, UInt16 height);
OSStatus GetDataBrowserTableViewRowHeight(ControlRef browser, UInt16* height);
OSStatus SetDataBrowserTableViewColumnWidth(ControlRef browser, UInt16 width);
OSStatus GetDataBrowserTableViewColumnWidth(ControlRef browser, UInt16* width);
OSStatus SetDataBrowserTableViewNamedColumnWidth(ControlRef browser, DataBrowserTableViewColumnID column, UInt16 width);
OSStatus GetDataBrowserTableViewNamedColumnWidth(ControlRef browser, DataBrowserTableViewColumnID column, UInt16* width);
OSStatus GetDataBrowserTableViewItemID(ControlRef browser, DataBrowserTableViewRowIndex row, DataBrowserItemID* item);
OSStatus GetDataBrowserTableViewItemRow(ControlRef browser, DataBrowserItemID item, DataBrowserTableViewRowIndex* row);

OSStatus AddDataBrowserListViewColumn(ControlRef browser, DataBrowserListViewColumnDesc* columnDesc, DataBrowserTableViewColumnIndex position);
OSStatus SetDataBrowserListViewHeaderBtnHeight(ControlRef browser, UInt16 height);
OSStatus GetDataBrowserListViewHeaderBtnHeight(ControlRef browser, UInt16* height);
OSStatus SetDataBrowserListViewDisclosureColumn(ControlRef browser, DataBrowserTableViewColumnID column, Boolean expandableRows);
OSStatus GetDataBrowserListViewDisclosureColumn(ControlRef browser, DataBrowserTableViewColumnID* column, Boolean* expandableRows);

OSStatus SetDataBrowserItemDataIcon(DataBrowserItemDataRef itemData, IconRef theData);
OSStatus GetDataBrowserItemDataIcon(DataBrowserItemDataRef itemData, IconRef* theData);
OSStatus SetDataBrowserItemDataText(DataBrowserItemDataRef itemData, CFStringRef theData);
OSStatus GetDataBrowserItemDataText(DataBrowserItemDataRef itemData, CFStringRef* theData);
OSStatus SetDataBrowserItemDataValue(DataBrowserItemDataRef itemData, SInt32 theData);
OSStatus GetDataBrowserItemDataValue(DataBrowserItemDataRef itemData, SInt32* theData);
OSStatus SetDataBrowserItemDataBooleanValue(DataBrowserItemDataRef itemData, Boolean theData);
OSStatus GetDataBrowserItemDataBooleanValue(DataBrowserItemDataRef itemData, Boolean* theData);
OSStatus SetDataBrowserItemDataButtonValue(DataBrowserItemDataRef itemData, ThemeButtonValue theData);
OSStatus GetDataBrowserItemDataButtonValue(DataBrowserItemDataRef itemData, ThemeButtonValue* theData);
OSStatus SetDataBrowserItemDataDateTime(DataBrowserItemDataRef itemData, SInt32 theData);
OSStatus GetDataBrowserItemDataDateTime(DataBrowserItemDataRef itemData, SInt32* theData);
OSStatus SetDataBrowserItemDataItemID(DataBrowserItemDataRef itemData, DataBrowserItemID theData);
OSStatus GetDataBrowserItemDataItemID(DataBrowserItemDataRef itemData, DataBrowserItemID* theData);
OSStatus GetDataBrowserItemDataProperty(DataBrowserItemDataRef itemData, DataBrowserPropertyID* theData);

#endif

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
