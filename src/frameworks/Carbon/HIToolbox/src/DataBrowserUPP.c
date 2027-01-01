// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/ControlDefinitions.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>

#if !__LP64__
#define UPP(name) \
	name##UPP New##name##UPP(name##ProcPtr userRoutine) \
	{ \
		return userRoutine; \
	} \
	void Dispose##name##UPP(name##UPP userUPP) \
	{ \
	}

UPP(ControlEditTextValidation)
UPP(DataBrowserAddDragItem)
UPP(DataBrowserAcceptDrag)
UPP(DataBrowserReceiveDrag)
UPP(DataBrowserPostProcessDrag)
UPP(DataBrowserGetContextualMenu)
UPP(DataBrowserSelectContextualMenu)
UPP(DataBrowserItemHelpContent)
UPP(DataBrowserDrawItem)
UPP(DataBrowserEditItem)
UPP(DataBrowserHitTest)
UPP(DataBrowserTracking)
UPP(DataBrowserItemDragRgn)
UPP(DataBrowserItemAcceptDrag)
UPP(DataBrowserItemReceiveDrag)
UPP(EditUnicodePostUpdate)

#undef UPP

void InvokeControlEditTextValidationUPP(ControlRef control, ControlEditTextValidationUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(control);
}

void InvokeDataBrowserItemUPP(DataBrowserItemID item, DataBrowserItemState state, void* clientData,
	DataBrowserItemUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(item, state, clientData);
}

OSStatus InvokeDataBrowserItemDataUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemDataRef itemData, Boolean setValue, DataBrowserItemDataUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, item, property, itemData, setValue) : paramErr;
}

Boolean InvokeDataBrowserItemCompareUPP(ControlRef browser, DataBrowserItemID itemOne, DataBrowserItemID itemTwo,
	DataBrowserPropertyID sortProperty, DataBrowserItemCompareUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, itemOne, itemTwo, sortProperty) : 0;
}

void InvokeDataBrowserItemNotificationWithItemUPP(ControlRef browser, DataBrowserItemID item,
	DataBrowserItemNotification message, DataBrowserItemDataRef itemData, DataBrowserItemNotificationWithItemUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, item, message, itemData);
}

void InvokeDataBrowserItemNotificationUPP(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message,
	DataBrowserItemNotificationUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, item, message);
}

Boolean InvokeDataBrowserAddDragItemUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	ItemReference* itemRef, DataBrowserAddDragItemUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, theDrag, item, itemRef) : 0;
}

Boolean InvokeDataBrowserAcceptDragUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	DataBrowserAcceptDragUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, theDrag, item) : 0;
}

Boolean InvokeDataBrowserReceiveDragUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	DataBrowserReceiveDragUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, theDrag, item) : 0;
}

void InvokeDataBrowserPostProcessDragUPP(ControlRef browser, DragReference theDrag, OSStatus trackDragResult,
	DataBrowserPostProcessDragUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, theDrag, trackDragResult);
}

void InvokeDataBrowserGetContextualMenuUPP(ControlRef browser, MenuRef* menu, UInt32* helpType, CFStringRef* helpItemString,
	AEDesc* selection, DataBrowserGetContextualMenuUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, menu, helpType, helpItemString, selection);
}

void InvokeDataBrowserSelectContextualMenuUPP(ControlRef browser, MenuRef menu, UInt32 selectionType, SInt16 menuID,
	MenuItemIndex menuItem, DataBrowserSelectContextualMenuUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, menu, selectionType, menuID, menuItem);
}

void InvokeDataBrowserItemHelpContentUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	HMContentRequest inRequest, HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent,
	DataBrowserItemHelpContentUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, item, property, inRequest, outContentProvided, ioHelpContent);
}

void InvokeDataBrowserDrawItemUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemState itemState, const Rect* theRect, SInt16 gdDepth, Boolean colorDevice, DataBrowserDrawItemUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, item, property, itemState, theRect, gdDepth, colorDevice);
}

Boolean InvokeDataBrowserEditItemUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	CFStringRef theString, Rect* maxEditTextRect, Boolean* shrinkToFit, DataBrowserEditItemUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, item, property, theString, maxEditTextRect, shrinkToFit) : 0;
}

Boolean InvokeDataBrowserHitTestUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, const Rect* mouseRect, DataBrowserHitTestUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, itemID, property, theRect, mouseRect) : 0;
}

DataBrowserTrackingResult InvokeDataBrowserTrackingUPP(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, Point startPt, EventModifiers modifiers, DataBrowserTrackingUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, itemID, property, theRect, startPt, modifiers) : 0;
}

void InvokeDataBrowserItemDragRgnUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, RgnHandle dragRgn, DataBrowserItemDragRgnUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(browser, itemID, property, theRect, dragRgn);
}

DataBrowserDragFlags InvokeDataBrowserItemAcceptDragUPP(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, DragReference theDrag, DataBrowserItemAcceptDragUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, itemID, property, theRect, theDrag) : 0;
}

Boolean InvokeDataBrowserItemReceiveDragUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	DataBrowserDragFlags dragFlags, DragReference theDrag, DataBrowserItemReceiveDragUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(browser, itemID, property, dragFlags, theDrag) : 0;
}

Boolean InvokeEditUnicodePostUpdateUPP(UniCharArrayHandle uniText, UniCharCount uniTextLength,
	UniCharArrayOffset iStartOffset, UniCharArrayOffset iEndOffset, void* refcon, EditUnicodePostUpdateUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(uniText, uniTextLength, iStartOffset, iEndOffset, refcon) : 0;
}

#endif
