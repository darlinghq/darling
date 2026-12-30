// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

// NewDialog wants an item list; this one has no items (count minus one)
static Handle emptyItemList(void)
{
	Handle list = NULL;

	PtrToHand("\xff\xff", &list, 2);
	return list;
}

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static OSStatus windowContent(WindowRef window, Point mouse, HMContentRequest request,
	HMContentProvidedType* provided, HMHelpContentPtr content)
{
	*provided = kHMContentNotProvided;
	return noErr;
}

static OSStatus menuTitle(MenuRef menu, HMContentRequest request, HMContentProvidedType* provided, HMHelpContentPtr content)
{
	*provided = kHMContentNotProvided;
	return noErr;
}

static OSStatus menuItem(const MenuTrackingData* data, HMContentRequest request, HMContentProvidedType* provided, HMHelpContentPtr content)
{
	*provided = kHMContentNotProvided;
	return noErr;
}

int main(void)
{
	MenuRef menu = NULL;
	MenuItemIndex start = 0;
	HMMenuTitleContentUPP title = NewHMMenuTitleContentUPP(menuTitle), actualTitle;
	HMMenuItemContentUPP item = NewHMMenuItemContentUPP(menuItem), actualItem;
	HMWindowContentUPP win = NewHMWindowContentUPP(windowContent), actualWin;
	const Rect bounds = { 50, 50, 180, 280 };
	WindowRef window = NULL;

	CHECK(HMGetHelpMenu(&menu, &start) == noErr && menu && start > 0);
	if (menu)
	{
		// Mac OS X 10.14.4 returns noErr for any ID and stores nothing, so it does not pass this check
		CHECK(HMSetMenuHelpFromBalloonRsrc(menu, 32127) == resNotFound);
		CHECK(HMInstallMenuTitleContentCallback(menu, title) == noErr);
		CHECK(HMInstallMenuItemContentCallback(menu, item) == noErr);
		CHECK(HMGetMenuTitleContentCallback(menu, &actualTitle) == noErr && actualTitle == title);
		CHECK(HMGetMenuItemContentCallback(menu, &actualItem) == noErr && actualItem == item);
		HMInstallMenuTitleContentCallback(menu, NULL);
		HMInstallMenuItemContentCallback(menu, NULL);
	}
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr);
	if (window)
	{
		CHECK(HMInstallWindowContentCallback(window, win) == noErr);
		CHECK(HMGetWindowContentCallback(window, &actualWin) == noErr && actualWin == win);
		CHECK(HMGetWindowContentCallback(window, NULL) != noErr);
		HMInstallWindowContentCallback(window, NULL);
		DisposeWindow(window);
	}
	DialogRef dialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 0, (WindowRef) -1, false, 0, emptyItemList());
	CHECK(dialog);
	if (dialog)
	{
		CHECK(HMSetDialogHelpFromBalloonRsrc(dialog, 32127, 1) == resNotFound);
		DisposeDialog(dialog);
	}
	DisposeHMMenuTitleContentUPP(title);
	DisposeHMMenuItemContentUPP(item);
	DisposeHMWindowContentUPP(win);
	if (!failures)
		puts("PASS carbon_cb_machelp");
	return failures != 0;
}
