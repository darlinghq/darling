// Copyright (C) 2026 Lubos Dolezel
//
// The Help Manager of the 32-bit Carbon API: help content of windows, controls and menu items, the help tag settings and the
// balloon calls (Carbon Help Manager Reference; Inside Macintosh: More Macintosh Toolbox, "Help Manager").
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifndef __LP64__
static void contentRec(HMHelpContentRec* rec, HMContentType type)
{
	memset(rec, 0, sizeof(*rec));
	rec->version = kMacHelpVersion;
	rec->tagSide = kHMDefaultSide;
	rec->content[kHMMinimumContentIndex].contentType = type;
	rec->content[kHMMaximumContentIndex].contentType = kHMNoContent;
}

static void roundTrip(WindowRef window, const HMHelpContentRec* set)
{
	HMHelpContentRec got;

	contentRec(&got, kHMNoContent);
	CHECK(HMSetWindowHelpContent(window, set) == noErr);
	CHECK(HMGetWindowHelpContent(window, &got) == noErr);
	CHECK(got.content[0].contentType == set->content[0].contentType);
	CHECK(memcmp(&got.content[0].u, &set->content[0].u, sizeof(got.content[0].u)) == 0);
}

static void testContent(WindowRef window)
{
	static const Str255 hello = "\005Hello";
	HMHelpContentRec rec, got;

	contentRec(&rec, kHMCFStringContent);
	rec.content[0].u.tagCFString = CFSTR("tag");
	roundTrip(window, &rec);
	contentRec(&rec, kHMCFStringLocalizedContent);
	rec.content[0].u.tagCFString = CFSTR("key");
	roundTrip(window, &rec);
	contentRec(&rec, kHMPascalStrContent);
	memcpy(rec.content[0].u.tagString, hello, hello[0] + 1);
	roundTrip(window, &rec);
	contentRec(&rec, kHMStringResContent);
	rec.content[0].u.tagStringRes.hmmResID = 128;
	rec.content[0].u.tagStringRes.hmmIndex = 2;
	roundTrip(window, &rec);
	contentRec(&rec, kHMTEHandleContent);
	rec.content[0].u.tagTEHandle = (TEHandle) 0x1234;
	roundTrip(window, &rec);
	contentRec(&rec, kHMTextResContent);
	rec.content[0].u.tagTextRes = 129;
	roundTrip(window, &rec);
	contentRec(&rec, kHMStrResContent);
	rec.content[0].u.tagStrRes = 130;
	roundTrip(window, &rec);

	rec.version = 0;
	CHECK(HMSetWindowHelpContent(window, &rec) == hmWrongVersion);
	CHECK(HMSetWindowHelpContent(window, NULL) == noErr);
	contentRec(&got, kHMCFStringContent);
	CHECK(HMGetWindowHelpContent(window, &got) == noErr && got.content[0].contentType == kHMNoContent);
	CHECK(HMGetWindowHelpContent(window, NULL) == paramErr);

	ControlRef control = NULL, root = NULL;
	Rect bounds = { 10, 10, 30, 90 };

	CHECK(CreateRootControl(window, &root) == noErr);
	CHECK(CreatePushButtonControl(window, &bounds, CFSTR("Button"), &control) == noErr && control);
	contentRec(&rec, kHMCFStringContent);
	rec.content[0].u.tagCFString = CFSTR("button");
	CHECK(HMSetControlHelpContent(control, &rec) == noErr);
	contentRec(&got, kHMNoContent);
	CHECK(HMGetControlHelpContent(control, &got) == noErr && got.content[0].contentType == kHMCFStringContent &&
		CFEqual(got.content[0].u.tagCFString, CFSTR("button")));
	HMControlContentUPP upp = (HMControlContentUPP) 1;
	CHECK(HMGetControlContentCallback(control, &upp) == noErr && upp == NULL);
	CHECK(HMSetControlHelpContent(NULL, &rec) == paramErr);

	MenuRef menu = NULL;

	CHECK(CreateNewMenu(200, 0, &menu) == noErr && menu);
	CHECK(AppendMenuItemTextWithCFString(menu, CFSTR("Item"), 0, 0, NULL) == noErr);
	CHECK(HMSetMenuItemHelpContent(menu, 1, &rec) == noErr);
	contentRec(&got, kHMNoContent);
	CHECK(HMGetMenuItemHelpContent(menu, 1, &got) == noErr && got.content[0].contentType == kHMCFStringContent);
	CHECK(HMSetMenuItemHelpContent(menu, 2, &rec) == paramErr);
	ReleaseMenu(menu);
}

static void testTags(void)
{
	Duration delay = 0;

	CHECK(HMSetTagDelay(250) == noErr);
	CHECK(HMGetTagDelay(&delay) == noErr && delay == 250);
	CHECK(HMGetTagDelay(NULL) == paramErr);
	CHECK(HMAreHelpTagsDisplayed());
	CHECK(HMSetHelpTagsDisplayed(false) == noErr && !HMAreHelpTagsDisplayed());
	CHECK(HMSetHelpTagsDisplayed(true) == noErr && HMAreHelpTagsDisplayed());

	HMHelpContentRec rec;

	contentRec(&rec, kHMCFStringContent);
	rec.content[0].u.tagCFString = CFSTR("shown");
	SetRect(&rec.absHotRect, 100, 100, 140, 120);
	CHECK(HMDisplayTag(&rec) == noErr);
	CHECK(HMHideTag() == noErr);
	CHECK(HMHideTagWithOptions(kHMHideTagImmediately) == noErr);
	CHECK(HMDisplayTag(NULL) == paramErr);
}

static void testBalloons(void)
{
	HMMessageRecord message;
	Point tip = { 100, 100 };
	WindowRef balloon = NULL;
	Rect rect;

	memset(&message, 0, sizeof(message));
	message.hmmHelpType = khmmString;
	memcpy(message.u.hmmString, "\005Hello", 6);

	CHECK(HMSetBalloons(false) == noErr);
	CHECK(HMShowBalloon(&message, tip, NULL, NULL, 0, 0, kHMRegularWindow) == hmHelpDisabled);
	CHECK(!HMIsBalloon());
	CHECK(HMGetBalloonWindow(&balloon) == hmNoBalloonUp && balloon == NULL);
	CHECK(HMBalloonRect(&message, &rect) == noErr && rect.top == 0 && rect.left == 0 && rect.right > 0 && rect.bottom > 0);

	CHECK(HMSetBalloons(true) == noErr && HMGetBalloons());
	CHECK(HMShowBalloon(&message, tip, NULL, NULL, 0, 0, kHMRegularWindow) == noErr);
	CHECK(HMIsBalloon());
	CHECK(HMGetBalloonWindow(&balloon) == noErr && balloon != NULL);
	CHECK(HMRemoveBalloon() == noErr && !HMIsBalloon());
	message.hmmHelpType = 99;
	CHECK(HMShowBalloon(&message, tip, NULL, NULL, 0, 0, kHMRegularWindow) == hmUnknownHelpType);
	CHECK(HMSetBalloons(false) == noErr);

	MenuRef help = NULL, again = NULL;

	CHECK(HMGetHelpMenuHandle(&help) == noErr && help);
	CHECK(HMGetHelpMenuHandle(&again) == noErr && again == help);
	CHECK(GetMenuID(help) == kHMHelpMenuID);

	SInt16 value = 0;

	CHECK(HMSetFont(4) == noErr && HMGetFont(&value) == noErr && value == 4);
	CHECK(HMSetFontSize(12) == noErr && HMGetFontSize(&value) == noErr && value == 12);
	CHECK(HMSetDialogResID(300) == noErr && HMGetDialogResID(&value) == noErr && value == 300);
	CHECK(HMSetMenuResID(200, 301) == noErr && HMGetMenuResID(200, &value) == noErr && value == 301);
	CHECK(HMSetMenuResID(200, -1) == noErr && HMGetMenuResID(200, &value) == noErr && value == -1);
}
#endif

int main(void)
{
#ifndef __LP64__
	WindowRef window = NULL;
	Rect bounds = { 100, 100, 300, 400 };

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bounds, &window) == noErr && window);
	if (window)
	{
		testContent(window);
		testTags();
		testBalloons();
		DisposeWindow(window);
	}
#endif
	printf(g_failures ? "FAIL carbon_help_manager\n" : "PASS carbon_help_manager\n");
	return g_failures != 0;
}
