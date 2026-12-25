// Copyright (C) 2026 Lubos Dolezel
//
// Control Manager, Appearance Manager and Dialog Manager calls of CarbonLib that a Carbon program imports by name:
// the image well accessors SetImageWellContentInfo, GetImageWellContentInfo and SetImageWellTransform (the image well's
// content and transform data), SetControlSupervisor, ApplyThemeBackground and AppendDialogItemList (Control Manager
// Reference, Appearance Manager Reference, Dialog Manager Reference), with the items appended relative to an item, and an item
// in a hidden embedding control, which FindDialogItem does not find, a control item sized while hidden is shown on the item's rectangle, and
// FindDialogItem returns the deepest control of an embedding hierarchy.
//
// Needs a window system (X11 or Wayland). Build for i386 and run with `darling shell`.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (these calls are 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void testImageWell(WindowRef window)
{
	Rect wellBounds = { 10, 10, 60, 60 }, buttonBounds = { 70, 10, 90, 90 };
	ControlButtonContentInfo content = { kControlContentIconSuiteRes, { 128 } }, back;
	ControlRef well = NULL, button = NULL;
	SInt16 transform = 0;

	CHECK(CreateImageWellControl(window, &wellBounds, &content, &well) == noErr);
	memset(&back, 0, sizeof back);
	CHECK(GetImageWellContentInfo(well, &back) == noErr);
	CHECK(back.contentType == kControlContentIconSuiteRes && back.u.resID == 128);

	// the content set with the accessor is the control's content data
	content.contentType = kControlContentCIconRes;
	content.u.resID = 129;
	CHECK(SetImageWellContentInfo(well, &content) == noErr);
	memset(&back, 0, sizeof back);
	CHECK(GetControlData(well, kControlEntireControl, kControlImageWellContentTag, sizeof back, &back, NULL) == noErr);
	CHECK(back.contentType == kControlContentCIconRes && back.u.resID == 129);
	memset(&back, 0, sizeof back);
	CHECK(GetImageWellContentInfo(well, &back) == noErr && back.u.resID == 129);

	// and the transform is the transform data
	CHECK(SetImageWellTransform(well, kTransformSelected) == noErr);
	CHECK(GetControlData(well, kControlEntireControl, kControlImageWellTransformTag, sizeof transform, &transform, NULL) == noErr);
	CHECK(transform == kTransformSelected);

	// a control that is not an image well has no such data
	CHECK(CreatePushButtonControl(window, &buttonBounds, CFSTR("OK"), &button) == noErr);
	CHECK(SetImageWellContentInfo(button, &content) != noErr);
	CHECK(SetImageWellTransform(button, kTransformSelected) != noErr);
	CHECK(GetImageWellContentInfo(well, NULL) == paramErr);

	// the supervisor of an embedded control
	CHECK(SetControlSupervisor(button, well) == noErr);
	CHECK(SetControlSupervisor(button, NULL) == noErr);
	CHECK(SetControlSupervisor(NULL, well) == paramErr);

	DisposeControl(button);
	DisposeControl(well);
}

static Boolean sameColor(RGBColor a, RGBColor b)
{
	return (a.red >> 8) == (b.red >> 8) && (a.green >> 8) == (b.green >> 8) && (a.blue >> 8) == (b.blue >> 8);
}

static void testThemeBackground(WindowRef window)
{
	Rect r = { 0, 0, 40, 40 };
	RGBColor dialog, applied;

	SetPortWindowPort(window);
	CHECK(SetThemeBackground(kThemeBrushDialogBackgroundActive, 32, true) == noErr);
	GetBackColor(&dialog);
	RGBBackColor(&(RGBColor) { 0, 0, 0 });
	// an embedding element of this theme has the background of the dialog behind it
	CHECK(ApplyThemeBackground(kThemeBackgroundTabPane, &r, kThemeStateActive, 32, true) == noErr);
	GetBackColor(&applied);
	CHECK(sameColor(applied, dialog));
	CHECK(ApplyThemeBackground(kThemeBackgroundPlacard, &r, kThemeStateActive, 32, true) == noErr);
	CHECK(ApplyThemeBackground(kThemeBackgroundSecondaryGroupBox, &r, kThemeStateInactive, 32, true) == noErr);
	// a kind that is not one of the theme's is a parameter error, and leaves the background alone
	RGBBackColor(&(RGBColor) { 0, 0, 0 });
	CHECK(ApplyThemeBackground(0, &r, kThemeStateActive, 32, true) == paramErr);
	CHECK(ApplyThemeBackground(99, &r, kThemeStateActive, 32, true) == paramErr);
	GetBackColor(&applied);
	CHECK(applied.red == 0 && applied.green == 0 && applied.blue == 0);
}

// One static text item at (10, 10, 30, 110): the item count less one, then the item (Macintosh Toolbox Essentials, "Item List Resource")
static const unsigned char kItemList[] = {
	0x00, 0x00,                      // one item
	0, 0, 0, 0,                      // reserved
	0x00, 0x0A, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x6E,  // top, left, bottom, right
	0x88,                            // static text, disabled
	0x02, 'h', 'i',
};

static void testAppendDialogItemList(void)
{
	Rect bounds = { 100, 100, 200, 300 };
	Handle none = NewHandle(2);
	DialogRef dialog;

	memset(*none, 0xFF, 2);  // a list with no items
	dialog = NewDialog(NULL, &bounds, "\p", false, movableDBoxProc, (WindowRef) -1, false, 0, none);
	CHECK(dialog != NULL);
	if (!dialog)
		return;
	CHECK(CountDITL(dialog) == 0);

	// no 'DITL' of that ID
	CHECK(AppendDialogItemList(dialog, 31111, appendDITLBottom) == resNotFound);
	CHECK(CountDITL(dialog) == 0);
	CHECK(AppendDialogItemList(NULL, 31111, appendDITLBottom) == paramErr);

	// the items of a list are appended (AppendDITL takes the list itself, AppendDialogItemList the resource of an ID)
	Handle items = NewHandle(sizeof kItemList);

	memcpy(*items, kItemList, sizeof kItemList);
	AppendDITL(dialog, items, appendDITLBottom);
	CHECK(CountDITL(dialog) == 1);

	// a negative method appends the items relative to the top left corner of that item (Dialog Manager Reference, AppendDITL)
	DialogItemType type;
	Handle handle;
	Rect first, second;

	GetDialogItem(dialog, 1, &type, &handle, &first);
	AppendDITL(dialog, items, -1);
	CHECK(CountDITL(dialog) == 2);
	GetDialogItem(dialog, 2, &type, &handle, &second);
	CHECK(second.top == first.top + 10 && second.left == first.left + 10);
	CHECK(second.bottom - second.top == 20 && second.right - second.left == 100);

	// an item whose control is embedded in a hidden control is not found; it is again once that control is shown
	ControlRef itemControl = NULL, pane = NULL;
	Rect paneBounds = second;
	Point onlySecond = { (short) (second.bottom - 5), (short) (second.right - 5) };

	InsetRect(&paneBounds, -2, -2);
	CHECK(FindDialogItem(dialog, onlySecond) == 1);
	CHECK(GetDialogItemAsControl(dialog, 2, &itemControl) == noErr);
	CHECK(CreateUserPaneControl(GetDialogWindow(dialog), &paneBounds, kControlSupportsEmbedding, &pane) == noErr);
	CHECK(EmbedControl(itemControl, pane) == noErr);
	HideControl(pane);
	CHECK(FindDialogItem(dialog, onlySecond) == -1);
	ShowControl(pane);
	CHECK(FindDialogItem(dialog, onlySecond) == 1);

	// a control item sized while it is hidden is back on the item's rectangle once the item is shown
	Rect controlBounds, itemBounds;

	HideDialogItem(dialog, 2);
	SizeDialogItem(dialog, 2, 120, 20);
	ShowDialogItem(dialog, 2);
	GetDialogItem(dialog, 2, &type, &handle, &itemBounds);
	GetControlBounds(itemControl, &controlBounds);
	CHECK(itemBounds.left == second.left && itemBounds.right == second.left + 120);
	CHECK(EqualRect(&controlBounds, &itemBounds));

	// with an embedding hierarchy FindDialogItem returns the deepest control at the point: where item 2 (embedded in the pane) lies over
	// item 1, item 2 is found, not item 1, which a linear search of the item list finds first
	Point overlap = { (short) (second.top + 2), (short) (second.left + 2) };

	CHECK(overlap.v < first.bottom && overlap.h < first.right);
	CHECK(FindDialogItem(dialog, overlap) == 1);
	DisposeHandle(items);
	DisposeDialog(dialog);
}

int main(void)
{
	WindowRef window = NULL;
	Rect bounds = { 100, 100, 300, 400 };
	ControlRef root = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	CHECK(CreateRootControl(window, &root) == noErr);
	ShowWindow(window);

	testImageWell(window);
	testThemeBackground(window);
	testAppendDialogItemList();

	DisposeWindow(window);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
