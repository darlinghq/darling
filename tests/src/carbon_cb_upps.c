// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures, calls;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static void testThemeTabTitleDraw(const Rect* bounds, ThemeTabStyle style, ThemeTabDirection direction, SInt16 depth,
	Boolean isColorDev, UInt32 userData)
{
	CHECK(bounds == NULL);
	CHECK(style == 2);
	CHECK(direction == 3);
	CHECK(depth == 4);
	CHECK(isColorDev == true);
	CHECK(userData == 6);
	calls++;
}

static void testThemeErase(const Rect* bounds, UInt32 eraseData, SInt16 depth, Boolean isColorDev)
{
	CHECK(bounds == NULL);
	CHECK(eraseData == 2);
	CHECK(depth == 3);
	CHECK(isColorDev == true);
	calls++;
}

static void testThemeButtonDraw(const Rect* bounds, ThemeButtonKind kind, const ThemeButtonDrawInfo* info, UInt32 userData,
	SInt16 depth, Boolean isColorDev)
{
	CHECK(bounds == NULL);
	CHECK(kind == 2);
	CHECK(info == NULL);
	CHECK(userData == 4);
	CHECK(depth == 5);
	CHECK(isColorDev == true);
	calls++;
}

static void testWindowTitleDrawing(const Rect* bounds, SInt16 depth, Boolean colorDevice, UInt32 userData)
{
	CHECK(bounds == NULL);
	CHECK(depth == 2);
	CHECK(colorDevice == true);
	CHECK(userData == 4);
	calls++;
}

static Boolean testThemeIterator(ConstStr255Param inFileName, SInt16 resID, Collection inThemeSettings, void* inUserData)
{
	CHECK(inFileName == NULL);
	CHECK(resID == 2);
	CHECK(inThemeSettings == NULL);
	CHECK(inUserData == NULL);
	calls++;
	return true;
}

static void testMenuTitleDrawing(const Rect* inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData)
{
	CHECK(inBounds == NULL);
	CHECK(inDepth == 2);
	CHECK(inIsColorDevice == true);
	CHECK(inUserData == 4);
	calls++;
}

static void testMenuItemDrawing(const Rect* inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData)
{
	CHECK(inBounds == NULL);
	CHECK(inDepth == 2);
	CHECK(inIsColorDevice == true);
	CHECK(inUserData == 4);
	calls++;
}

static void testControlEditTextValidation(ControlRef control)
{
	CHECK(control == NULL);
	calls++;
}

static void testDataBrowserItem(DataBrowserItemID item, DataBrowserItemState state, void* clientData)
{
	CHECK(item == 1);
	CHECK(state == 2);
	CHECK(clientData == NULL);
	calls++;
}

static OSStatus testDataBrowserItemData(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemDataRef itemData, Boolean setValue)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(property == 3);
	CHECK(itemData == NULL);
	CHECK(setValue == true);
	calls++;
	return 13;
}

static Boolean testDataBrowserItemCompare(ControlRef browser, DataBrowserItemID itemOne, DataBrowserItemID itemTwo,
	DataBrowserPropertyID sortProperty)
{
	CHECK(browser == NULL);
	CHECK(itemOne == 2);
	CHECK(itemTwo == 3);
	CHECK(sortProperty == 4);
	calls++;
	return true;
}

static void testDataBrowserItemNotificationWithItem(ControlRef browser, DataBrowserItemID item,
	DataBrowserItemNotification message, DataBrowserItemDataRef itemData)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(message == 3);
	CHECK(itemData == NULL);
	calls++;
}

static void testDataBrowserItemNotification(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(message == 3);
	calls++;
}

static Boolean testDataBrowserAddDragItem(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	ItemReference* itemRef)
{
	CHECK(browser == NULL);
	CHECK(theDrag == NULL);
	CHECK(item == 3);
	CHECK(itemRef == NULL);
	calls++;
	return true;
}

static Boolean testDataBrowserAcceptDrag(ControlRef browser, DragReference theDrag, DataBrowserItemID item)
{
	CHECK(browser == NULL);
	CHECK(theDrag == NULL);
	CHECK(item == 3);
	calls++;
	return true;
}

static Boolean testDataBrowserReceiveDrag(ControlRef browser, DragReference theDrag, DataBrowserItemID item)
{
	CHECK(browser == NULL);
	CHECK(theDrag == NULL);
	CHECK(item == 3);
	calls++;
	return true;
}

static void testDataBrowserPostProcessDrag(ControlRef browser, DragReference theDrag, OSStatus trackDragResult)
{
	CHECK(browser == NULL);
	CHECK(theDrag == NULL);
	CHECK(trackDragResult == 3);
	calls++;
}

static void testDataBrowserGetContextualMenu(ControlRef browser, MenuRef* menu, UInt32* helpType,
	CFStringRef* helpItemString, AEDesc* selection)
{
	CHECK(browser == NULL);
	CHECK(menu == NULL);
	CHECK(helpType == NULL);
	CHECK(helpItemString == NULL);
	CHECK(selection == NULL);
	calls++;
}

static void testDataBrowserSelectContextualMenu(ControlRef browser, MenuRef menu, UInt32 selectionType, SInt16 menuID,
	MenuItemIndex menuItem)
{
	CHECK(browser == NULL);
	CHECK(menu == NULL);
	CHECK(selectionType == 3);
	CHECK(menuID == 4);
	CHECK(menuItem == 5);
	calls++;
}

static void testDataBrowserItemHelpContent(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	HMContentRequest inRequest, HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(property == 3);
	CHECK(inRequest == 4);
	CHECK(outContentProvided == NULL);
	CHECK(ioHelpContent == NULL);
	calls++;
}

static void testDataBrowserDrawItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemState itemState, const Rect* theRect, SInt16 gdDepth, Boolean colorDevice)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(property == 3);
	CHECK(itemState == 4);
	CHECK(theRect == NULL);
	CHECK(gdDepth == 6);
	CHECK(colorDevice == true);
	calls++;
}

static Boolean testDataBrowserEditItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	CFStringRef theString, Rect* maxEditTextRect, Boolean* shrinkToFit)
{
	CHECK(browser == NULL);
	CHECK(item == 2);
	CHECK(property == 3);
	CHECK(theString == NULL);
	CHECK(maxEditTextRect == NULL);
	CHECK(shrinkToFit == NULL);
	calls++;
	return true;
}

static Boolean testDataBrowserHitTest(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, const Rect* mouseRect)
{
	CHECK(browser == NULL);
	CHECK(itemID == 2);
	CHECK(property == 3);
	CHECK(theRect == NULL);
	CHECK(mouseRect == NULL);
	calls++;
	return true;
}

static DataBrowserTrackingResult testDataBrowserTracking(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, Point startPt, EventModifiers modifiers)
{
	CHECK(browser == NULL);
	CHECK(itemID == 2);
	CHECK(property == 3);
	CHECK(theRect == NULL);
	CHECK(startPt.v == 2 && startPt.h == 3);
	CHECK(modifiers == 6);
	calls++;
	return 13;
}

static void testDataBrowserItemDragRgn(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, RgnHandle dragRgn)
{
	CHECK(browser == NULL);
	CHECK(itemID == 2);
	CHECK(property == 3);
	CHECK(theRect == NULL);
	CHECK(dragRgn == NULL);
	calls++;
}

static DataBrowserDragFlags testDataBrowserItemAcceptDrag(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, DragReference theDrag)
{
	CHECK(browser == NULL);
	CHECK(itemID == 2);
	CHECK(property == 3);
	CHECK(theRect == NULL);
	CHECK(theDrag == NULL);
	calls++;
	return 13;
}

static Boolean testDataBrowserItemReceiveDrag(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	DataBrowserDragFlags dragFlags, DragReference theDrag)
{
	CHECK(browser == NULL);
	CHECK(itemID == 2);
	CHECK(property == 3);
	CHECK(dragFlags == 4);
	CHECK(theDrag == NULL);
	calls++;
	return true;
}

static Boolean testEditUnicodePostUpdate(UniCharArrayHandle uniText, UniCharCount uniTextLength,
	UniCharArrayOffset iStartOffset, UniCharArrayOffset iEndOffset, void* refcon)
{
	CHECK(uniText == NULL);
	CHECK(uniTextLength == 2);
	CHECK(iStartOffset == 3);
	CHECK(iEndOffset == 4);
	CHECK(refcon == NULL);
	calls++;
	return true;
}

static void testControlAction(ControlRef theControl, ControlPartCode partCode)
{
	CHECK(theControl == NULL);
	CHECK(partCode == 2);
	calls++;
}

static SInt32 testControlDef(SInt16 varCode, ControlRef theControl, ControlDefProcMessage message, SInt32 param)
{
	CHECK(varCode == 1);
	CHECK(theControl == NULL);
	CHECK(message == 3);
	CHECK(param == 4);
	calls++;
	return 13;
}

static ControlKeyFilterResult testControlKeyFilter(ControlRef theControl, SInt16* keyCode, SInt16* charCode,
	EventModifiers* modifiers)
{
	CHECK(theControl == NULL);
	CHECK(keyCode == NULL);
	CHECK(charCode == NULL);
	CHECK(modifiers == NULL);
	calls++;
	return 13;
}

static OSStatus testControlCNTLToCollection(const Rect* bounds, SInt16 value, Boolean visible, SInt16 max, SInt16 min,
	SInt16 procID, SInt32 refCon, ConstStr255Param title, Collection collection)
{
	CHECK(bounds == NULL);
	CHECK(value == 2);
	CHECK(visible == true);
	CHECK(max == 4);
	CHECK(min == 5);
	CHECK(procID == 6);
	CHECK(refCon == 7);
	CHECK(title == NULL);
	CHECK(collection == NULL);
	calls++;
	return 13;
}

static OSStatus testControlColor(ControlRef inControl, SInt16 inMessage, SInt16 inDrawDepth, Boolean inDrawInColor)
{
	CHECK(inControl == NULL);
	CHECK(inMessage == 2);
	CHECK(inDrawDepth == 3);
	CHECK(inDrawInColor == true);
	calls++;
	return 13;
}

static OSStatus testHMControlContent(ControlRef inControl, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent)
{
	CHECK(inControl == NULL);
	CHECK(inGlobalMouse.v == 2 && inGlobalMouse.h == 3);
	CHECK(inRequest == 3);
	CHECK(outContentProvided == NULL);
	CHECK(ioHelpContent == NULL);
	calls++;
	return 13;
}

static OSStatus testHMWindowContent(WindowRef inWindow, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent)
{
	CHECK(inWindow == NULL);
	CHECK(inGlobalMouse.v == 2 && inGlobalMouse.h == 3);
	CHECK(inRequest == 3);
	CHECK(outContentProvided == NULL);
	CHECK(ioHelpContent == NULL);
	calls++;
	return 13;
}

static OSStatus testHMMenuTitleContent(MenuRef inMenu, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent)
{
	CHECK(inMenu == NULL);
	CHECK(inRequest == 2);
	CHECK(outContentProvided == NULL);
	CHECK(ioHelpContent == NULL);
	calls++;
	return 13;
}

static OSStatus testHMMenuItemContent(const MenuTrackingData* inTrackingData, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent)
{
	CHECK(inTrackingData == NULL);
	CHECK(inRequest == 2);
	CHECK(outContentProvided == NULL);
	CHECK(ioHelpContent == NULL);
	calls++;
	return 13;
}

static void testTSMTEPreUpdate(TEHandle textH, long refCon)
{
	CHECK(textH == NULL);
	CHECK(refCon == 2);
	calls++;
}

static void testTSMTEPostUpdate(TEHandle textH, long fixLen, long inputAreaStart, long inputAreaEnd, long pinStart,
	long pinEnd, long refCon)
{
	CHECK(textH == NULL);
	CHECK(fixLen == 2);
	CHECK(inputAreaStart == 3);
	CHECK(inputAreaEnd == 4);
	CHECK(pinStart == 5);
	CHECK(pinEnd == 6);
	CHECK(refCon == 7);
	calls++;
}

static void testHighHook(const Rect* r, TEPtr pTE)
{
	CHECK(r == NULL);
	CHECK(pTE == NULL);
	calls++;
}

static Boolean testEOLHook(char theChar, TEPtr pTE, TEHandle hTE)
{
	CHECK(theChar == 1);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	calls++;
	return true;
}

static void testCaretHook(const Rect* r, TEPtr pTE)
{
	CHECK(r == NULL);
	CHECK(pTE == NULL);
	calls++;
}

static unsigned short testWidthHook(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE,
	TEHandle hTE)
{
	CHECK(textLen == 1);
	CHECK(textOffset == 2);
	CHECK(textBufferPtr == NULL);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	calls++;
	return 13;
}

static unsigned short testTextWidthHook(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE,
	TEHandle hTE)
{
	CHECK(textLen == 1);
	CHECK(textOffset == 2);
	CHECK(textBufferPtr == NULL);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	calls++;
	return 13;
}

static unsigned short testNWidthHook(unsigned short styleRunLen, unsigned short styleRunOffset, short slop, short direction,
	void* textBufferPtr, short* lineStart, TEPtr pTE, TEHandle hTE)
{
	CHECK(styleRunLen == 1);
	CHECK(styleRunOffset == 2);
	CHECK(slop == 3);
	CHECK(direction == 4);
	CHECK(textBufferPtr == NULL);
	CHECK(lineStart == NULL);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	calls++;
	return 13;
}

static void testDrawHook(unsigned short textOffset, unsigned short drawLen, void* textBufferPtr, TEPtr pTE, TEHandle hTE)
{
	CHECK(textOffset == 1);
	CHECK(drawLen == 2);
	CHECK(textBufferPtr == NULL);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	calls++;
}

static Boolean testHitTestHook(unsigned short styleRunLen, unsigned short styleRunOffset, unsigned short slop,
	void* textBufferPtr, TEPtr pTE, TEHandle hTE, unsigned short* pixelWidth, unsigned short* charOffset, Boolean* pixelInChar)
{
	CHECK(styleRunLen == 1);
	CHECK(styleRunOffset == 2);
	CHECK(slop == 3);
	CHECK(textBufferPtr == NULL);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	CHECK(pixelWidth == NULL);
	CHECK(charOffset == NULL);
	CHECK(pixelInChar == NULL);
	calls++;
	return true;
}

static void testTEFindWord(unsigned short currentPos, short caller, TEPtr pTE, TEHandle hTE, unsigned short* wordStart,
	unsigned short* wordEnd)
{
	CHECK(currentPos == 1);
	CHECK(caller == 2);
	CHECK(pTE == NULL);
	CHECK(hTE == NULL);
	CHECK(wordStart == NULL);
	CHECK(wordEnd == NULL);
	calls++;
}

static void testTERecalc(TEPtr pTE, unsigned short changeLength, unsigned short* lineStart, unsigned short* firstChar,
	unsigned short* lastChar)
{
	CHECK(pTE == NULL);
	CHECK(changeLength == 2);
	CHECK(lineStart == NULL);
	CHECK(firstChar == NULL);
	CHECK(lastChar == NULL);
	calls++;
}

static void testTEDoText(TEPtr pTE, unsigned short firstChar, unsigned short lastChar, short selector,
	GrafPtr* currentGrafPort, short* charPosition)
{
	CHECK(pTE == NULL);
	CHECK(firstChar == 2);
	CHECK(lastChar == 3);
	CHECK(selector == 4);
	CHECK(currentGrafPort == NULL);
	CHECK(charPosition == NULL);
	calls++;
}

static Boolean testTEClickLoop(TEPtr pTE)
{
	CHECK(pTE == NULL);
	calls++;
	return true;
}

int main(void)
{
	{
		ThemeTabTitleDrawUPP upp = NewThemeTabTitleDrawUPP(testThemeTabTitleDraw);

		InvokeThemeTabTitleDrawUPP(NULL, 2, 3, 4, true, 6, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeThemeTabTitleDrawUPP(upp);
	}
	{
		ThemeEraseUPP upp = NewThemeEraseUPP(testThemeErase);

		InvokeThemeEraseUPP(NULL, 2, 3, true, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeThemeEraseUPP(upp);
	}
	{
		ThemeButtonDrawUPP upp = NewThemeButtonDrawUPP(testThemeButtonDraw);

		InvokeThemeButtonDrawUPP(NULL, 2, NULL, 4, 5, true, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeThemeButtonDrawUPP(upp);
	}
	{
		WindowTitleDrawingUPP upp = NewWindowTitleDrawingUPP(testWindowTitleDrawing);

		InvokeWindowTitleDrawingUPP(NULL, 2, true, 4, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeWindowTitleDrawingUPP(upp);
	}
	{
		ThemeIteratorUPP upp = NewThemeIteratorUPP(testThemeIterator);

		CHECK(InvokeThemeIteratorUPP(NULL, 2, NULL, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeThemeIteratorUPP(upp);
	}
	{
		MenuTitleDrawingUPP upp = NewMenuTitleDrawingUPP(testMenuTitleDrawing);

		InvokeMenuTitleDrawingUPP(NULL, 2, true, 4, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeMenuTitleDrawingUPP(upp);
	}
	{
		MenuItemDrawingUPP upp = NewMenuItemDrawingUPP(testMenuItemDrawing);

		InvokeMenuItemDrawingUPP(NULL, 2, true, 4, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeMenuItemDrawingUPP(upp);
	}
	{
		ControlEditTextValidationUPP upp = NewControlEditTextValidationUPP(testControlEditTextValidation);

		InvokeControlEditTextValidationUPP(NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlEditTextValidationUPP(upp);
	}
	{
		DataBrowserItemUPP upp = NewDataBrowserItemUPP(testDataBrowserItem);

		InvokeDataBrowserItemUPP(1, 2, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemUPP(upp);
	}
	{
		DataBrowserItemDataUPP upp = NewDataBrowserItemDataUPP(testDataBrowserItemData);

		CHECK(InvokeDataBrowserItemDataUPP(NULL, 2, 3, NULL, true, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemDataUPP(upp);
	}
	{
		DataBrowserItemCompareUPP upp = NewDataBrowserItemCompareUPP(testDataBrowserItemCompare);

		CHECK(InvokeDataBrowserItemCompareUPP(NULL, 2, 3, 4, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemCompareUPP(upp);
	}
	{
		DataBrowserItemNotificationWithItemUPP upp = NewDataBrowserItemNotificationWithItemUPP(testDataBrowserItemNotificationWithItem);

		InvokeDataBrowserItemNotificationWithItemUPP(NULL, 2, 3, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemNotificationWithItemUPP(upp);
	}
	{
		DataBrowserItemNotificationUPP upp = NewDataBrowserItemNotificationUPP(testDataBrowserItemNotification);

		InvokeDataBrowserItemNotificationUPP(NULL, 2, 3, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemNotificationUPP(upp);
	}
	{
		DataBrowserAddDragItemUPP upp = NewDataBrowserAddDragItemUPP(testDataBrowserAddDragItem);

		CHECK(InvokeDataBrowserAddDragItemUPP(NULL, NULL, 3, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserAddDragItemUPP(upp);
	}
	{
		DataBrowserAcceptDragUPP upp = NewDataBrowserAcceptDragUPP(testDataBrowserAcceptDrag);

		CHECK(InvokeDataBrowserAcceptDragUPP(NULL, NULL, 3, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserAcceptDragUPP(upp);
	}
	{
		DataBrowserReceiveDragUPP upp = NewDataBrowserReceiveDragUPP(testDataBrowserReceiveDrag);

		CHECK(InvokeDataBrowserReceiveDragUPP(NULL, NULL, 3, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserReceiveDragUPP(upp);
	}
	{
		DataBrowserPostProcessDragUPP upp = NewDataBrowserPostProcessDragUPP(testDataBrowserPostProcessDrag);

		InvokeDataBrowserPostProcessDragUPP(NULL, NULL, 3, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserPostProcessDragUPP(upp);
	}
	{
		DataBrowserGetContextualMenuUPP upp = NewDataBrowserGetContextualMenuUPP(testDataBrowserGetContextualMenu);

		InvokeDataBrowserGetContextualMenuUPP(NULL, NULL, NULL, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserGetContextualMenuUPP(upp);
	}
	{
		DataBrowserSelectContextualMenuUPP upp = NewDataBrowserSelectContextualMenuUPP(testDataBrowserSelectContextualMenu);

		InvokeDataBrowserSelectContextualMenuUPP(NULL, NULL, 3, 4, 5, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserSelectContextualMenuUPP(upp);
	}
	{
		DataBrowserItemHelpContentUPP upp = NewDataBrowserItemHelpContentUPP(testDataBrowserItemHelpContent);

		InvokeDataBrowserItemHelpContentUPP(NULL, 2, 3, 4, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemHelpContentUPP(upp);
	}
	{
		DataBrowserDrawItemUPP upp = NewDataBrowserDrawItemUPP(testDataBrowserDrawItem);

		InvokeDataBrowserDrawItemUPP(NULL, 2, 3, 4, NULL, 6, true, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserDrawItemUPP(upp);
	}
	{
		DataBrowserEditItemUPP upp = NewDataBrowserEditItemUPP(testDataBrowserEditItem);

		CHECK(InvokeDataBrowserEditItemUPP(NULL, 2, 3, NULL, NULL, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserEditItemUPP(upp);
	}
	{
		DataBrowserHitTestUPP upp = NewDataBrowserHitTestUPP(testDataBrowserHitTest);

		CHECK(InvokeDataBrowserHitTestUPP(NULL, 2, 3, NULL, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserHitTestUPP(upp);
	}
	{
		DataBrowserTrackingUPP upp = NewDataBrowserTrackingUPP(testDataBrowserTracking);

		CHECK(InvokeDataBrowserTrackingUPP(NULL, 2, 3, NULL, (Point) { 2, 3 }, 6, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserTrackingUPP(upp);
	}
	{
		DataBrowserItemDragRgnUPP upp = NewDataBrowserItemDragRgnUPP(testDataBrowserItemDragRgn);

		InvokeDataBrowserItemDragRgnUPP(NULL, 2, 3, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemDragRgnUPP(upp);
	}
	{
		DataBrowserItemAcceptDragUPP upp = NewDataBrowserItemAcceptDragUPP(testDataBrowserItemAcceptDrag);

		CHECK(InvokeDataBrowserItemAcceptDragUPP(NULL, 2, 3, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemAcceptDragUPP(upp);
	}
	{
		DataBrowserItemReceiveDragUPP upp = NewDataBrowserItemReceiveDragUPP(testDataBrowserItemReceiveDrag);

		CHECK(InvokeDataBrowserItemReceiveDragUPP(NULL, 2, 3, 4, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeDataBrowserItemReceiveDragUPP(upp);
	}
	{
		EditUnicodePostUpdateUPP upp = NewEditUnicodePostUpdateUPP(testEditUnicodePostUpdate);

		CHECK(InvokeEditUnicodePostUpdateUPP(NULL, 2, 3, 4, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeEditUnicodePostUpdateUPP(upp);
	}
	{
		ControlActionUPP upp = NewControlActionUPP(testControlAction);

		InvokeControlActionUPP(NULL, 2, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlActionUPP(upp);
	}
	{
		ControlDefUPP upp = NewControlDefUPP(testControlDef);

		CHECK(InvokeControlDefUPP(1, NULL, 3, 4, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlDefUPP(upp);
	}
	{
		ControlKeyFilterUPP upp = NewControlKeyFilterUPP(testControlKeyFilter);

		CHECK(InvokeControlKeyFilterUPP(NULL, NULL, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlKeyFilterUPP(upp);
	}
	{
		ControlCNTLToCollectionUPP upp = NewControlCNTLToCollectionUPP(testControlCNTLToCollection);

		CHECK(InvokeControlCNTLToCollectionUPP(NULL, 2, true, 4, 5, 6, 7, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlCNTLToCollectionUPP(upp);
	}
	{
		ControlColorUPP upp = NewControlColorUPP(testControlColor);

		CHECK(InvokeControlColorUPP(NULL, 2, 3, true, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeControlColorUPP(upp);
	}
	{
		HMControlContentUPP upp = NewHMControlContentUPP(testHMControlContent);

		CHECK(InvokeHMControlContentUPP(NULL, (Point) { 2, 3 }, 3, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeHMControlContentUPP(upp);
	}
	{
		HMWindowContentUPP upp = NewHMWindowContentUPP(testHMWindowContent);

		CHECK(InvokeHMWindowContentUPP(NULL, (Point) { 2, 3 }, 3, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeHMWindowContentUPP(upp);
	}
	{
		HMMenuTitleContentUPP upp = NewHMMenuTitleContentUPP(testHMMenuTitleContent);

		CHECK(InvokeHMMenuTitleContentUPP(NULL, 2, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeHMMenuTitleContentUPP(upp);
	}
	{
		HMMenuItemContentUPP upp = NewHMMenuItemContentUPP(testHMMenuItemContent);

		CHECK(InvokeHMMenuItemContentUPP(NULL, 2, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeHMMenuItemContentUPP(upp);
	}
	{
		TSMTEPreUpdateUPP upp = NewTSMTEPreUpdateUPP(testTSMTEPreUpdate);

		InvokeTSMTEPreUpdateUPP(NULL, 2, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeTSMTEPreUpdateUPP(upp);
	}
	{
		TSMTEPostUpdateUPP upp = NewTSMTEPostUpdateUPP(testTSMTEPostUpdate);

		InvokeTSMTEPostUpdateUPP(NULL, 2, 3, 4, 5, 6, 7, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeTSMTEPostUpdateUPP(upp);
	}
	{
		HighHookUPP upp = NewHighHookUPP(testHighHook);

		InvokeHighHookUPP(NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeHighHookUPP(upp);
	}
	{
		EOLHookUPP upp = NewEOLHookUPP(testEOLHook);

		CHECK(InvokeEOLHookUPP(1, NULL, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeEOLHookUPP(upp);
	}
	{
		CaretHookUPP upp = NewCaretHookUPP(testCaretHook);

		InvokeCaretHookUPP(NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeCaretHookUPP(upp);
	}
	{
		WidthHookUPP upp = NewWidthHookUPP(testWidthHook);

		CHECK(InvokeWidthHookUPP(1, 2, NULL, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeWidthHookUPP(upp);
	}
	{
		TextWidthHookUPP upp = NewTextWidthHookUPP(testTextWidthHook);

		CHECK(InvokeTextWidthHookUPP(1, 2, NULL, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeTextWidthHookUPP(upp);
	}
	{
		NWidthHookUPP upp = NewNWidthHookUPP(testNWidthHook);

		CHECK(InvokeNWidthHookUPP(1, 2, 3, 4, NULL, NULL, NULL, NULL, upp) == 13);
		CHECK(calls == 1);
		calls = 0;
		DisposeNWidthHookUPP(upp);
	}
	{
		DrawHookUPP upp = NewDrawHookUPP(testDrawHook);

		InvokeDrawHookUPP(1, 2, NULL, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeDrawHookUPP(upp);
	}
	{
		HitTestHookUPP upp = NewHitTestHookUPP(testHitTestHook);

		CHECK(InvokeHitTestHookUPP(1, 2, 3, NULL, NULL, NULL, NULL, NULL, NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeHitTestHookUPP(upp);
	}
	{
		TEFindWordUPP upp = NewTEFindWordUPP(testTEFindWord);

		InvokeTEFindWordUPP(1, 2, NULL, NULL, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeTEFindWordUPP(upp);
	}
	{
		TERecalcUPP upp = NewTERecalcUPP(testTERecalc);

		InvokeTERecalcUPP(NULL, 2, NULL, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeTERecalcUPP(upp);
	}
	{
		TEDoTextUPP upp = NewTEDoTextUPP(testTEDoText);

		InvokeTEDoTextUPP(NULL, 2, 3, 4, NULL, NULL, upp);
		CHECK(calls == 1);
		calls = 0;
		DisposeTEDoTextUPP(upp);
	}
	{
		TEClickLoopUPP upp = NewTEClickLoopUPP(testTEClickLoop);

		CHECK(InvokeTEClickLoopUPP(NULL, upp) == true);
		CHECK(calls == 1);
		calls = 0;
		DisposeTEClickLoopUPP(upp);
	}
	if (!failures)
		puts("PASS carbon_cb_upps");
	return failures != 0;
}
