// Copyright (C) 2026 Lubos Dolezel
//
// The items of a dialog are controls (Dialog Manager and Control Manager references): GetDialogItemAsControl()
// returns a control for every kind of item (button, check box, radio button, 'CNTL' control, static text, edit
// text, picture, icon and user item), the documented control data tags work on them (kControlStaticTextTextTag,
// kControlEditTextTextTag, kControlEditTextSelectionTag, ...), and the text of GetDialogItemText() and
// SetDialogItemText() is the control's text. Needs a window system. The classic Dialog Manager is 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic Dialog Manager is 32-bit only)\n");
	return 0;
}
#else
static void put16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void put32(unsigned char* p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

struct Res { const char* type; short id; const unsigned char* data; size_t len; };

// A resource file (resources in the data fork); the resources of a type are next to each other in the array
static size_t resourceFile(unsigned char* out, const struct Res* res, int count)
{
	size_t data = 256, p = data;
	unsigned offsets[64];
	int types = 0, firstOfType[64], countOfType[64];

	for (int i = 0; i < count; i++)
	{
		offsets[i] = (unsigned) (p - data);
		put32(out + p, (unsigned) res[i].len);
		memcpy(out + p + 4, res[i].data, res[i].len);
		p += 4 + res[i].len;
		if (i == 0 || memcmp(res[i].type, res[i - 1].type, 4))
		{
			firstOfType[types] = i;
			countOfType[types++] = 0;
		}
		countOfType[types - 1]++;
	}

	size_t map = p, typeList = 28, refList = typeList + 2 + 8 * types, mapLen = refList + 12 * count;

	memset(out + map, 0, mapLen);
	put32(out, 256); put32(out + 4, (unsigned) map); put32(out + 8, (unsigned) (map - data)); put32(out + 12, (unsigned) mapLen);
	memset(out + 16, 0, 240);
	memcpy(out + map, out, 16);
	put16(out + map + 24, (unsigned) typeList); put16(out + map + 26, (unsigned) mapLen);
	put16(out + map + typeList, (unsigned) (types - 1));
	for (int t = 0; t < types; t++)
	{
		unsigned char* e = out + map + typeList + 2 + 8 * t;

		memcpy(e, res[firstOfType[t]].type, 4);
		put16(e + 4, (unsigned) (countOfType[t] - 1));
		put16(e + 6, (unsigned) (refList - typeList + 12 * firstOfType[t]));
	}
	for (int i = 0; i < count; i++)
	{
		unsigned char* r = out + map + refList + 12 * i;

		put16(r, (unsigned) res[i].id); put16(r + 2, 0xFFFF); put32(r + 4, offsets[i]);
	}
	return map + mapLen;
}

// A 'DITL' item: rectangle (top, left, bottom, right), type and data
static size_t ditlItem(unsigned char* p, int top, int left, int bottom, int right, int type, const void* data, int len)
{
	memset(p, 0, 4);
	put16(p + 4, top); put16(p + 6, left); put16(p + 8, bottom); put16(p + 10, right);
	p[12] = type;
	p[13] = len;
	memcpy(p + 14, data, len);
	return (14 + len + 1) & ~1;
}

static size_t ditlText(unsigned char* p, int top, int left, int bottom, int right, int type, const char* text)
{
	return ditlItem(p, top, left, bottom, right, type, text, (int) strlen(text));
}

static size_t ditlID(unsigned char* p, int top, int left, int bottom, int right, int type, int id)
{
	unsigned char data[2];

	put16(data, id);
	return ditlItem(p, top, left, bottom, right, type, data, 2);
}

static size_t dlog(unsigned char* p, int procID, int visible, int itemsID, const char* title)
{
	size_t n;

	put16(p, 100); put16(p + 2, 100); put16(p + 4, 320); put16(p + 6, 380);
	put16(p + 8, procID); p[10] = visible; p[11] = 0; p[12] = 0; p[13] = 0;
	put32(p + 14, 0); put16(p + 18, itemsID);
	p[20] = (unsigned char) strlen(title);
	memcpy(p + 21, title, p[20]);
	n = 21 + p[20];
	if (n & 1)
		p[n++] = 0;
	put16(p + n, 0);
	return n + 2;
}

static void postKey(char ch, UInt32 modifiers)
{
	EventRef event;
	UInt32 code = 0;

	CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, GetCurrentEventTime(), kEventAttributeNone, &event);
	SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(ch), &ch);
	SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(code), &code);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
}

static DialogItemIndex modalWithKey(char ch, UInt32 modifiers)
{
	DialogItemIndex hit = 0;

	postKey(ch, modifiers);
	ModalDialog(NULL, &hit);
	return hit;
}

static int textIs(Handle h, const char* expected)
{
	Str255 text;

	GetDialogItemText(h, text);
	return text[0] == strlen(expected) && memcmp(text + 1, expected, text[0]) == 0;
}

// The text of a control with a data tag of text
static int dataIs(ControlRef c, ResType tag, const char* expected)
{
	char buffer[256];
	Size actual = -1;

	memset(buffer, 0, sizeof(buffer));
	if (GetControlData(c, kControlEntireControl, tag, sizeof(buffer), buffer, &actual) != noErr)
		return 0;
	return actual == (Size) strlen(expected) && memcmp(buffer, expected, actual) == 0;
}

static int cfStringDataIs(ControlRef c, CFStringRef expected)
{
	CFStringRef s = NULL;
	Size actual = 0;
	int same;

	if (GetControlData(c, kControlEntireControl, kControlEditTextCFStringTag, sizeof(s), &s, &actual) != noErr || !s || actual != sizeof(s))
		return 0;
	same = CFStringCompare(s, expected, 0) == kCFCompareEqualTo;
	CFRelease(s);
	return same;
}

static int kindIs(ControlRef c, OSType kind)
{
	ControlKind k;

	return GetControlKind(c, &k) == noErr && k.signature == 'appl' && k.kind == kind;
}

static void userProc(DialogRef dialog, DialogItemIndex item) {}

int main(void)
{
	static unsigned char ditl128[1024], ditl129[256], dlog128[64], icon[128];
	size_t n = 2;

	n += ditlText(ditl128 + n, 20, 200, 40, 260, kButtonDialogItem, "OK");					// 1 push button
	n += ditlText(ditl128 + n, 20, 20, 36, 150, editText, "abc");							// 2 edit text
	n += ditlText(ditl128 + n, 50, 20, 66, 150, statText, "Name ^0");						// 3 static text
	n += ditlText(ditl128 + n, 80, 20, 96, 150, kCheckBoxDialogItem, "Loud");				// 4
	n += ditlText(ditl128 + n, 100, 20, 116, 150, kRadioButtonDialogItem, "Mono");			// 5
	n += ditlID(ditl128 + n, 80, 200, 110, 230, picItem, 300);								// 6 picture
	n += ditlID(ditl128 + n, 120, 200, 152, 232, iconItem, 400);							// 7 icon
	n += ditlItem(ditl128 + n, 130, 20, 150, 60, userItem, "", 0);							// 8 user item
	n += ditlID(ditl128 + n, 160, 20, 180, 200, kResourceControlDialogItem, 128);			// 9 'CNTL' pop-up
	n += ditlText(ditl128 + n, 190, 20, 206, 100, statText | itemDisable, "Off");			// 10 disabled static text
	n += ditlText(ditl128 + n, 210, 20, 226, 150, editText | itemDisable, "");				// 11 empty edit text
	put16(ditl128, 10);
	size_t ditl128Len = n;

	n = 2;
	n += ditlText(ditl129 + n, 5, 5, 21, 100, statText, "Added");							// appended
	n += ditlText(ditl129 + n, 30, 5, 46, 100, editText, "more");							// appended
	put16(ditl129, 1);
	size_t ditl129Len = n;

	size_t dlog128Len = dlog(dlog128, 5, 1, 128, "Items");

	memset(icon, 0, sizeof(icon));
	for (int y = 0; y < 16; y++)
		put16(icon + y * 4, 0xFFFF);

	static const unsigned char menu[] = {
		0x00, 0xC8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 3, 'P', 'o', 'p',
		3, 'O', 'n', 'e', 0, 0, 0, 0, 3, 'T', 'w', 'o', 0, 0, 0, 0, 5, 'T', 'h', 'r', 'e', 'e', 0, 0, 0, 0, 0 };
	static const unsigned char cntl[] = {
		0, 160, 0, 20, 0, 180, 0, 200, 0, 0, 1, 0, 0, 60, 0, 0xC8, 0x03, 0xF0, 0, 0, 0, 0, 5, 'T', 'y', 'p', 'e', ':' };
	static const unsigned char pict[] = {
		0, 0, 0, 0, 0, 0, 0, 30, 0, 30, 0x00, 0x11, 0x02, 0xFF, 0x0C, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0x00, 0x1A, 0xFF, 0xFF, 0, 0, 0, 0, 0x00, 0x31, 0, 0, 0, 0, 0, 30, 0, 30, 0x00, 0xFF };
	struct Res res[] = {
		{ "CNTL", 128, cntl, sizeof(cntl) },
		{ "DITL", 128, ditl128, ditl128Len }, { "DITL", 129, ditl129, ditl129Len }, { "DLOG", 128, dlog128, dlog128Len },
		{ "ICON", 400, icon, sizeof(icon) }, { "MENU", 200, menu, sizeof(menu) }, { "PICT", 300, pict, sizeof(pict) },
	};
	static unsigned char file[8192];
	size_t len = resourceFile(file, res, sizeof(res) / sizeof(res[0]));
	char path[] = "/tmp/hitoolbox_dialog_controls.XXXXXX";
	int fd = mkstemp(path);

	if (fd < 0 || write(fd, file, len) != (ssize_t) len)
		return 1;
	close(fd);

	FSRef ref;
	HFSUniStr255 dataFork;
	ResFileRefNum rf = kResFileNotOpened;

	FSGetDataForkName(&dataFork);
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSOpenResourceFile(&ref, dataFork.length, dataFork.unicode, fsRdPerm, &rf) == noErr);
	UseResFile(rf);
	ParamText("\pBob", NULL, NULL, NULL);

	DialogRef d = GetNewDialog(128, NULL, (WindowRef) -1);

	CHECK(d != NULL);
	if (!d)
	{
		printf("FAILED: %d\n", g_failures);
		return 1;
	}

	// Every item is a control
	ControlRef c[12];
	DialogItemType type;
	Handle h[12];
	Rect box[12];

	memset(c, 0, sizeof(c));
	CHECK(CountDITL(d) == 11);
	for (int i = 1; i <= 11; i++)
	{
		c[i] = NULL;
		CHECK(GetDialogItemAsControl(d, i, &c[i]) == noErr);
		CHECK(c[i] != NULL);
		GetDialogItem(d, i, &type, &h[i], &box[i]);
		for (int k = 1; k < i; k++)
			CHECK(c[i] != c[k]);
	}
	// Bad arguments
	ControlRef none = NULL;
	CHECK(GetDialogItemAsControl(d, 0, &none) == paramErr);
	CHECK(GetDialogItemAsControl(d, 12, &none) == paramErr);
	CHECK(GetDialogItemAsControl(d, 1, NULL) == paramErr);
	CHECK(GetDialogItemAsControl(NULL, 1, &none) == paramErr);

	// Kinds (Controls.h: kControlKindEditText 'etxt', kControlKindStaticText 'stxt', kControlKindPicture 'pict',
	// kControlKindIcon 'icon', kControlKindUserPane 'upan')
	CHECK(kindIs(c[1], 'push') && kindIs(c[4], 'cbox') && kindIs(c[5], 'rdio') && kindIs(c[9], 'popb'));
	CHECK(kindIs(c[2], 'etxt') && kindIs(c[11], 'etxt'));
	CHECK(kindIs(c[3], 'stxt') && kindIs(c[10], 'stxt'));
	CHECK(kindIs(c[6], 'pict') && kindIs(c[7], 'icon') && kindIs(c[8], 'upan'));

	// The control is the item's rectangle (a user item that has no control of the item kind is a user pane)
	for (int i = 1; i <= 11; i++)
	{
		Rect r;

		GetControlBounds(c[i], &r);
		CHECK(r.top == box[i].top && r.left == box[i].left && r.bottom == box[i].bottom && r.right == box[i].right);
		CHECK(IsControlVisible(c[i]));
	}
	CHECK(IsControlEnabled(c[2]) && IsControlEnabled(c[3]));
	CHECK(GetControlOwner(c[2]) == GetDialogWindow(d));

	// The handles GetDialogItem() returns: the text of the text items, the control of the control items
	CHECK((ControlRef) h[1] == c[1] && (ControlRef) h[4] == c[4] && (ControlRef) h[9] == c[9]);
	CHECK(textIs(h[2], "abc") && textIs(h[3], "Name ^0") && textIs(h[1], "OK"));

	// Edit text: the text, as the Dialog Manager's text and as the control's data
	CHECK(dataIs(c[2], kControlEditTextTextTag, "abc"));
	CHECK(cfStringDataIs(c[2], CFSTR("abc")));
	{
		Size size = 0;

		CHECK(GetControlDataSize(c[2], kControlEntireControl, kControlEditTextTextTag, &size) == noErr && size == 3);
	}
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextTextTag, 3, "xyz") == noErr);
	CHECK(textIs(h[2], "xyz") && dataIs(c[2], kControlEditTextTextTag, "xyz"));
	SetDialogItemText(h[2], "\pqrst");
	CHECK(textIs(h[2], "qrst") && dataIs(c[2], kControlEditTextTextTag, "qrst") && cfStringDataIs(c[2], CFSTR("qrst")));
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextCFStringTag, sizeof(CFStringRef), &(CFStringRef) { CFSTR("uvw") }) == noErr);
	CHECK(textIs(h[2], "uvw") && dataIs(c[2], kControlEditTextTextTag, "uvw"));
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextTextTag, 0, "") == noErr);
	CHECK(textIs(h[2], "") && dataIs(c[2], kControlEditTextTextTag, ""));
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextTextTag, 3, "abc") == noErr);
	CHECK(GetControlData(c[2], kControlEntireControl, 'nope', 0, NULL, NULL) == errDataNotSupported);

	// The selection: SelectDialogItemText() and the selection tag
	ControlEditTextSelectionRec selection = { -1, -1 };
	Size actual = 0;

	SelectDialogItemText(d, 2, 1, 2);
	CHECK(GetControlData(c[2], kControlEntireControl, kControlEditTextSelectionTag, sizeof(selection), &selection, &actual) == noErr);
	CHECK(actual == sizeof(selection) && selection.selStart == 1 && selection.selEnd == 2);
	selection = (ControlEditTextSelectionRec) { 0, 3 };
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextSelectionTag, sizeof(selection), &selection) == noErr);
	selection = (ControlEditTextSelectionRec) { -1, -1 };
	CHECK(GetControlData(c[2], kControlEntireControl, kControlEditTextSelectionTag, sizeof(selection), &selection, NULL) == noErr);
	CHECK(selection.selStart == 0 && selection.selEnd == 3);
	CHECK(SetControlData(c[2], kControlEntireControl, kControlEditTextSelectionTag, 1, &selection) == errDataSizeMismatch);
	CHECK(textIs(h[2], "abc"));

	// A key typed in ModalDialog() changes the control's text
	SelectDialogItemText(d, 2, 3, 3);
	CHECK(GetDialogKeyboardFocusItem(d) == 2);
	CHECK(modalWithKey('q', 0) == 2);
	CHECK(textIs(h[2], "abcq") && dataIs(c[2], kControlEditTextTextTag, "abcq"));
	CHECK(modalWithKey(8, 0) == 2);
	CHECK(textIs(h[2], "abc") && dataIs(c[2], kControlEditTextTextTag, "abc"));

	// Static text
	CHECK(dataIs(c[10], kControlStaticTextTextTag, "Off"));
	CHECK(SetControlData(c[10], kControlEntireControl, kControlStaticTextTextTag, 5, "Other") == noErr);
	CHECK(textIs(h[10], "Other") && dataIs(c[10], kControlStaticTextTextTag, "Other"));
	SetDialogItemText(h[10], "\pAgain");
	CHECK(textIs(h[10], "Again") && dataIs(c[10], kControlStaticTextTextTag, "Again"));
	// The control that GetDialogItemAsControl gives for a text item names the item too: its text is set and read through it, and the
	// control stays a control (its record is not the text's storage)
	{
		Str255 text;

		SetDialogItemText((Handle) c[10], "\pByControl");
		CHECK(textIs(h[10], "ByControl") && dataIs(c[10], kControlStaticTextTextTag, "ByControl"));
		GetDialogItemText((Handle) c[10], text);
		CHECK(text[0] == 9 && memcmp(text + 1, "ByControl", 9) == 0);
		SetDialogItemText((Handle) c[2], "\pq");
		CHECK(textIs(h[2], "q") && dataIs(c[2], kControlEditTextTextTag, "q"));
		CHECK(kindIs(c[10], 'stxt') && kindIs(c[2], 'etxt'));
		SetDialogItemText((Handle) c[2], "\pabc");
	}
	// ParamText's ^0 is replaced when the item is drawn: the text of the item and of its control is the one of the resource
	CHECK(dataIs(c[3], kControlStaticTextTextTag, "Name ^0"));
	CHECK(textIs(h[3], "Name ^0"));
	ParamText("\pAnn", NULL, NULL, NULL);
	CHECK(dataIs(c[3], kControlStaticTextTextTag, "Name ^0") && textIs(h[3], "Name ^0"));

	// AutoSizeDialog grows a static text field to fit its wrapped text, moves the items below it, and grows the window.
	Rect textBefore, belowBefore, windowBefore, textAfter, belowAfter, windowAfter;
	GetDialogItem(d, 3, NULL, NULL, &textBefore);
	GetDialogItem(d, 4, NULL, NULL, &belowBefore);
	GetWindowBounds(GetDialogWindow(d), kWindowContentRgn, &windowBefore);
	SetDialogItemText(h[3], "\pThis localized sentence needs several lines in the narrow static text field.");
	CHECK(AutoSizeDialog(d) == noErr);
	GetDialogItem(d, 3, NULL, NULL, &textAfter);
	GetDialogItem(d, 4, NULL, NULL, &belowAfter);
	GetWindowBounds(GetDialogWindow(d), kWindowContentRgn, &windowAfter);
	CHECK(textAfter.bottom > textBefore.bottom);
	CHECK(belowAfter.top - belowBefore.top == textAfter.bottom - textBefore.bottom);
	CHECK((windowAfter.bottom - windowAfter.top) - (windowBefore.bottom - windowBefore.top)
		== textAfter.bottom - textBefore.bottom);
	{
		Rect controlBounds;
		GetControlBounds(c[3], &controlBounds);
		CHECK(controlBounds.top == textAfter.top && controlBounds.bottom == textAfter.bottom);
	}
	CHECK(AutoSizeDialog(d) == noErr);
	{
		Rect again;
		GetDialogItem(d, 3, NULL, NULL, &again);
		CHECK(again.top == textAfter.top && again.bottom == textAfter.bottom);
	}
	CHECK(AutoSizeDialog(NULL) == paramErr);

	// Buttons and the other controls keep their text and values
	CHECK(textIs(h[1], "OK") && GetControlData(c[1], kControlEntireControl, kControlKindTag, 0, NULL, NULL) == noErr);
	SetDialogItemText(h[1], "\pYes");
	{
		Str255 title;

		GetControlTitle(c[1], title);
		CHECK(title[0] == 3 && memcmp(title + 1, "Yes", 3) == 0);
	}
	SetControlValue(c[4], 1);
	CHECK(GetControlValue(c[4]) == 1);
	CHECK(GetControlMaximum(c[9]) == 3 && GetControlValue(c[9]) == 1);

	// A user item's procedure is still the item's
	SetDialogItem(d, 8, userItem, (Handle) userProc, &box[8]);
	GetDialogItem(d, 8, &type, &h[8], &box[8]);
	CHECK(h[8] == (Handle) userProc);
	ControlRef again = NULL;
	CHECK(GetDialogItemAsControl(d, 8, &again) == noErr && again == c[8]);

	// Moving, sizing and hiding an item moves, sizes and hides its control
	CHECK(MoveDialogItem(d, 3, 60, 100) == noErr);
	CHECK(SizeDialogItem(d, 3, 90, 20) == noErr);
	{
		Rect r;

		GetControlBounds(c[3], &r);
		CHECK(r.left == 60 && r.top == 100 && r.right == 150 && r.bottom == 120);
	}
	HideDialogItem(d, 3);
	CHECK(!IsControlVisible(c[3]));
	ShowDialogItem(d, 3);
	CHECK(IsControlVisible(c[3]));
	HideDialogItem(d, 2);
	CHECK(!IsControlVisible(c[2]));
	ShowDialogItem(d, 2);
	CHECK(IsControlVisible(c[2]));

	// Items that are appended are controls too
	Handle appended = GetResource('DITL', 129);
	CHECK(appended != NULL);
	AppendDITL(d, appended, overlayDITL);
	CHECK(CountDITL(d) == 13);
	ControlRef a12 = NULL, a13 = NULL;
	CHECK(GetDialogItemAsControl(d, 12, &a12) == noErr && a12 && kindIs(a12, 'stxt') && dataIs(a12, kControlStaticTextTextTag, "Added"));
	CHECK(GetDialogItemAsControl(d, 13, &a13) == noErr && a13 && kindIs(a13, 'etxt') && dataIs(a13, kControlEditTextTextTag, "more"));
	GetDialogItem(d, 13, &type, &h[0], &box[0]);
	SetDialogItemText(h[0], "\pmore!");
	CHECK(dataIs(a13, kControlEditTextTextTag, "more!"));
	ShortenDITL(d, 2);
	CHECK(CountDITL(d) == 11);

	// A control made with the Control Manager's own call has the same tags
	WindowRef w = GetDialogWindow(d);
	ControlRef loose = NULL;
	Rect lr = { 240, 20, 256, 150 };

	CHECK(CreateEditTextControl(w, &lr, CFSTR("direct"), false, true, NULL, &loose) == noErr && loose);
	CHECK(kindIs(loose, 'etxt') && dataIs(loose, kControlEditTextTextTag, "direct"));
	DisposeControl(loose);

	DisposeDialog(d);
	CHECK(GetDialogItemAsControl(d, 1, &none) == paramErr);

	CloseResFile(rf);
	unlink(path);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
