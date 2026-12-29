// Copyright (C) 2026 Lubos Dolezel
//
// Navigation Services 3.0: the calls that make dialogs, the accessors of a dialog, and the questions about unsaved
// documents. The program first makes and disposes of every kind of dialog without showing one, then runs some of
// them while a harness (carbon_dialog_user.py) acts as the user, with these keys:
//
//   carbon_dialog_user.py MODE carbon_navigation_create_dialogs-i386 Return,Escape,Return,Escape,Escape,Escape,Return
//
// What is checked: an application modal dialog is over when NavDialogRun returns, a modeless one is not; the event
// procedure gets kNavCBStart, kNavCBUserAction and kNavCBTerminate in this order; the user action matches the
// button; a dialog may be disposed of by its event procedure. (Navigation Services Reference.)
//
// Needs a window system (X11 or Wayland); 32-bit only (the dialogs are not in the 64-bit API).
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_navigation_create_dialogs (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_events[8], g_eventCount, g_dialogNumber, g_done;
static NavUserAction g_action;
static Boolean g_disposeInCallback;

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	_exit(1);
}

static void quitTimer(EventLoopTimerRef timer, void* userData) { QuitApplicationEventLoop(); }

static void navEvent(NavEventCallbackMessage message, NavCBRecPtr parameters, void* userData)
{
	if (g_eventCount < 8)
		g_events[g_eventCount++] = (int) message;
	if (message == kNavCBStart)
		printf("DIALOG_READY %d\n", ++g_dialogNumber);
	else if (message == kNavCBUserAction)
	{
		g_action = NavDialogGetUserAction(parameters->context);
		if (g_disposeInCallback)
			NavDialogDispose(parameters->context);
	}
	else if (message == kNavCBTerminate)
		g_done = 1;
}

static void reset(void)
{
	g_eventCount = g_done = 0;
	g_action = kNavUserActionNone;
}

// The dialogs that browse files are first asked for the size of the program's area (kNavCBCustomize)
static void checkEvents(void)
{
	int first = g_events[0] == kNavCBCustomize;

	CHECK(g_eventCount == 3 + first && g_events[first] == kNavCBStart && g_events[first + 1] == kNavCBUserAction
		&& g_events[first + 2] == kNavCBTerminate);
}

// Runs an application modal dialog, which is over when the call returns
static void runModal(NavDialogRef dialog, NavUserAction expected)
{
	NavReplyRecord reply;

	CHECK(NavDialogRun(dialog) == noErr);
	CHECK(g_done);
	checkEvents();
	CHECK(g_action == expected);
	CHECK(NavDialogGetUserAction(dialog) == expected);
	CHECK(NavDialogGetReply(dialog, &reply) == noErr);
	CHECK(!reply.validRecord);
	NavDisposeReply(&reply);
	NavDialogDispose(dialog);
}

static void checkAccessors(const NavDialogCreationOptions* options)
{
	NavDialogRef dialog = NULL;
	NavReplyRecord reply;
	CFStringRef type = CFSTR("public.text");
	CFArrayRef types = CFArrayCreate(NULL, (const void**) &type, 1, &kCFTypeArrayCallBacks);
	NavTypeListHandle list = (NavTypeListHandle) NewHandleClear(sizeof(NavTypeList));

	CHECK(NavCreateGetFileDialog(options, list, NULL, NULL, NULL, NULL, NULL) == paramErr);
	CHECK(NavCreateGetFileDialog(options, list, NULL, NULL, NULL, NULL, &dialog) == noErr && dialog);
	// the dialog has its own copy of the type list
	DisposeHandle((Handle) list);
	CHECK(NavDialogGetUserAction(dialog) == kNavUserActionNone);
	CHECK(NavDialogGetReply(dialog, &reply) == noErr && !reply.validRecord);
	NavDisposeReply(&reply);
	CHECK(NavDialogSetFilterTypeIdentifiers(dialog, types) == noErr);
	CHECK(NavDialogSetFilterTypeIdentifiers(dialog, NULL) == noErr);
	CHECK(NavDialogSetSaveFileName(dialog, CFSTR("x")) == kNavWrongDialogClassErr);
	CHECK(NavDialogGetSaveFileName(dialog) == NULL);
	NavDialogDispose(dialog);

	CHECK(NavCreatePutFileDialog(options, 'TEXT', 'ttxt', NULL, NULL, &dialog) == noErr);
	CHECK(CFEqual(NavDialogGetSaveFileName(dialog), CFSTR("Draft.txt")));
	CHECK(NavDialogSetSaveFileName(dialog, CFSTR("Other.txt")) == noErr);
	CHECK(CFEqual(NavDialogGetSaveFileName(dialog), CFSTR("Other.txt")));
	CHECK(NavDialogSetFilterTypeIdentifiers(dialog, types) == kNavWrongDialogClassErr);
	NavDialogDispose(dialog);

	CHECK(NavCreateChooseFileDialog(NULL, NULL, NULL, NULL, NULL, NULL, &dialog) == noErr);
	NavDialogDispose(dialog);
	CHECK(NavCreateChooseFolderDialog(NULL, NULL, NULL, NULL, &dialog) == noErr);
	NavDialogDispose(dialog);
	CHECK(NavCreateChooseVolumeDialog(NULL, NULL, NULL, NULL, &dialog) == noErr);
	NavDialogDispose(dialog);
	CHECK(NavCreateChooseObjectDialog(NULL, NULL, NULL, NULL, NULL, &dialog) == noErr);
	NavDialogDispose(dialog);
	CHECK(NavCreateNewFolderDialog(NULL, NULL, NULL, &dialog) == noErr);
	NavDialogDispose(dialog);
	CFRelease(types);
}

int main(void)
{
	NavDialogCreationOptions options;
	NavDialogRef dialog = NULL;
	NavAskDiscardChangesResult discard = 0;
	int spins = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGALRM, on_alarm);
	alarm(120);

	CHECK(NavGetDefaultDialogCreationOptions(&options) == noErr);
	options.saveFileName = CFSTR("Draft.txt");
	checkAccessors(&options);
	options.modality = kWindowModalityAppModal;

	reset();
	CHECK(NavCreateAskSaveChangesDialog(&options, kNavSaveChangesClosingDocument, navEvent, NULL, &dialog) == noErr);
	runModal(dialog, kNavUserActionSaveChanges);
	reset();
	CHECK(NavCreateAskSaveChangesDialog(&options, kNavSaveChangesQuittingApplication, navEvent, NULL, &dialog) == noErr);
	runModal(dialog, kNavUserActionCancel);
	reset();
	CHECK(NavCreateAskDiscardChangesDialog(&options, navEvent, NULL, &dialog) == noErr);
	runModal(dialog, kNavUserActionDiscardChanges);
	reset();
	CHECK(NavCreateAskReviewDocumentsDialog(&options, 3, navEvent, NULL, &dialog) == noErr);
	runModal(dialog, kNavUserActionCancel);
	reset();
	CHECK(NavCreateGetFileDialog(&options, NULL, navEvent, NULL, NULL, NULL, &dialog) == noErr);
	runModal(dialog, kNavUserActionCancel);

	// a modeless dialog, which its event procedure disposes of
	reset();
	options.modality = kWindowModalityNone;
	g_disposeInCallback = true;
	CHECK(NavCreateChooseFolderDialog(&options, navEvent, NULL, NULL, &dialog) == noErr);
	CHECK(NavDialogRun(dialog) == noErr);
	CHECK(g_eventCount == 0);
	while (!g_done && spins++ < 600)
	{
		EventLoopTimerRef timer;

		// the timer repeats: the dialog runs from a timer of this loop, and a quit asked for while its panel is up
		// does not end this loop
		InstallEventLoopTimer(GetMainEventLoop(), 0.1, 0.1, NewEventLoopTimerUPP(quitTimer), NULL, &timer);
		RunApplicationEventLoop();
		RemoveEventLoopTimer(timer);
	}
	checkEvents();
	CHECK(g_action == kNavUserActionCancel);
	g_disposeInCallback = false;

	// the first API
	reset();
	CHECK(NavAskDiscardChanges(NULL, NULL, NULL, NULL) == paramErr);
	CHECK(NavAskDiscardChanges(NULL, &discard, navEvent, NULL) == noErr);
	CHECK(discard == kNavAskDiscardChanges);
	checkEvents();

	printf(g_failures ? "FAIL carbon_navigation_create_dialogs\n" : "PASS carbon_navigation_create_dialogs\n");
	return g_failures != 0;
}
#endif
