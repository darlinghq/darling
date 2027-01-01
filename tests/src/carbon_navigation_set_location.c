// Copyright (C) 2026 Lubos Dolezel
//
// The custom control message kNavCtlSetLocation (Navigation Services Reference): the event procedure of a dialog made with
// NavCreatePutFileDialog names the folder that the dialog begins with, by an FSRef when the dialog starts, and the reply has that
// folder. A location that is none fails with kNavCustomControlMessageFailedErr and changes nothing. A timer presses the panel's
// button. Needs a window system (X11 or Wayland); 32-bit only, as the dialogs of Navigation Services are.
#include <Carbon/Carbon.h>
#include <limits.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_navigation_set_location (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures, g_started;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void navEvent(NavEventCallbackMessage message, NavCBRecPtr parameters, void* userData)
{
	AEDesc nothing = {typeNull, NULL};

	if (message != kNavCBStart)
		return;
	g_started++;
	CHECK(NavCustomControl(parameters->context, kNavCtlSetLocation, userData) == noErr);
	CHECK(NavCustomControl(parameters->context, kNavCtlSetLocation, &nothing) == kNavCustomControlMessageFailedErr);
	CHECK(NavCustomControl(parameters->context, kNavCtlSetLocation, NULL) == kNavCustomControlMessageFailedErr);
}

static void press(CFRunLoopTimerRef timer, void* info)
{
	id app = ((id (*)(id, SEL)) objc_msgSend)((id) objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
	id panel = ((id (*)(id, SEL)) objc_msgSend)(app, sel_registerName("modalWindow"));

	if (panel)
		((void (*)(id, SEL, id)) objc_msgSend)(panel, sel_registerName("ok:"), nil);
}

static void run(const char* folder)
{
	NavDialogCreationOptions options;
	NavDialogRef dialog = NULL;
	NavReplyRecord reply;
	AEDesc location = {typeNull, NULL}, found = {typeNull, NULL};
	AEKeyword keyword;
	FSRef ref;
	char path[PATH_MAX] = "";

	CHECK(FSPathMakeRef((const UInt8*) folder, &ref, NULL) == noErr);
	CHECK(AECreateDesc(typeFSRef, &ref, sizeof(ref), &location) == noErr);
	CHECK(NavGetDefaultDialogCreationOptions(&options) == noErr);
	options.saveFileName = CFSTR("Document");
	options.modality = kWindowModalityAppModal;
	CHECK(NavCreatePutFileDialog(&options, 'TEXT', 'ttxt', NewNavEventUPP(navEvent), &location, &dialog) == noErr);
	CHECK(NavDialogRun(dialog) == noErr);
	CHECK(NavDialogGetReply(dialog, &reply) == noErr && reply.validRecord);
	if (reply.validRecord)
	{
		CHECK(AEGetNthDesc(&reply.selection, 1, typeFSRef, &keyword, &found) == noErr);
		CHECK(AEGetDescData(&found, &ref, sizeof(ref)) == noErr);
		CHECK(FSRefMakePath(&ref, (UInt8*) path, sizeof(path)) == noErr && strcmp(path, folder) == 0);
		AEDisposeDesc(&found);
	}
	NavDisposeReply(&reply);
	NavDialogDispose(dialog);
	AEDisposeDesc(&location);
}

int main(void)
{
	char first[] = "/tmp/carbon_navigation_firstXXXXXX", second[] = "/tmp/carbon_navigation_secondXXXXXX";
	char one[PATH_MAX], two[PATH_MAX];
	CFRunLoopTimerRef timer;

	alarm(90);
	if (!mkdtemp(first) || !mkdtemp(second) || !realpath(first, one) || !realpath(second, two))
		return 1;
	timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 1, 0.5, 0, 0, press, NULL);
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	run(one);
	run(two);
	CHECK(g_started == 2);
	rmdir(first);
	rmdir(second);
	printf(g_failures ? "FAIL carbon_navigation_set_location\n" : "PASS carbon_navigation_set_location\n");
	return g_failures != 0;
}
#endif
