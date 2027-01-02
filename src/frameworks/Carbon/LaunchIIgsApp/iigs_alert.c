// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Tells the user why the program ended. As with LaunchCFMApp's alert (cfm_quit_alert.c), a clean process of the launcher shows it: in
// the program's own, the Dialog Manager draws into a screen of 320 or 640 pixels in the guest's memory, which is too small for a
// standard alert. Unlike there, this process stays until the alert is closed, so that the program's windows can be seen behind it.
#include "iigs_session.h"

#include <errno.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static const char argument[] = "-explain-end", question[] = "-ask-to-quit";

static struct iigs_session *running;
static pid_t shown; /* the process of the alert or the question, while there is one */

#pragma mark In the program's process

static bool start(const char *kind, const char *title, const char *body, const char *details)
{
	char path[MAXPATHLEN];
	uint32_t size = sizeof(path);
	char *arguments[] = {path, (char *)kind, (char *)title, (char *)body, (char *)details, NULL};
	if (_NSGetExecutablePath(path, &size) || posix_spawn(&shown, path, NULL, NULL, arguments, environ))
		shown = 0;
	return shown > 0;
}

/* Whether the alert is gone, and what it answered */
static bool over(int flags, int *status)
{
	pid_t ended = waitpid(shown, status, flags);
	if (!ended || (ended < 0 && errno == EINTR))
		return false;
	if (ended != shown)
		*status = -1;
	shown = 0;
	return true;
}

static void take_away(void)
{
	int status;
	if (!shown)
		return;
	kill(shown, SIGTERM);
	while (!over(0, &status))
		;
}

static void look_for_answer(CFRunLoopTimerRef timer, void *context)
{
	int status;
	(void)context;
	if (shown && !over(WNOHANG, &status))
		return;
	CFRunLoopTimerInvalidate(timer);
	if (shown || !WIFEXITED(status) || WEXITSTATUS(status))
		return;
	iigs_output_close(running->output);
	running->output = NULL;
	exit(0);
}

/* The programs know no event that asks them to quit, so the user is asked at once whether to end the program, as the user of a classic
 * Macintosh program is that does not know the event either. The program goes on meanwhile. The question has a process of its own for the
 * same reasons as the alert. */
void iigs_close_requested(void)
{
	char title[512];
	if (shown && iigs_end_told(&running->end)) {
		/* The alert at the end: closing the window is an answer to it. */
		kill(shown, SIGTERM);
		return;
	}
	/* Asked again, perhaps because the program's window is in front of the question: a new one is in front of it. */
	bool again = shown != 0;
	take_away();
	snprintf(title, sizeof(title), "Do you want to force \u201c%s\u201d to quit?", running->name);
	if (!start(question, title, "Any unsaved work in it will be lost.", ""))
		return;
	if (again)
		return;
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent(), 0.1, 0, 0, look_for_answer, NULL);
	if (timer) {
		CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
		CFRelease(timer);
	}
}

void iigs_alert_begin(struct iigs_session *session)
{
	running = session;
}

static void show(struct iigs_session *session, const struct iigs_end_text *text)
{
	const char *x11 = getenv("DISPLAY"), *wayland = getenv("WAYLAND_DISPLAY");
	EventRecord event;
	int status;
	if ((!x11 || !*x11) && (!wayland || !*wayland))
		return;
	/* The program is over, and with it the question whether to end it. */
	take_away();
	if (session->screen) {
		HideMenuBar();
		InitCursor();
		/* The last that the program wrote may be the reason. */
		iigs_screen_refresh(session);
	}
	if (!start(argument, text->title, text->body, text->details))
		return;
	/* The clicks and keys that are for the program are taken meanwhile, and its windows are shown. A click may bring the program's window
	 * in front of the alert. It would look as if the program did not answer, so the alert is shown again, in front. */
	while (!over(session->screen ? WNOHANG : 0, &status))
		if (session->screen && WaitNextEvent(everyEvent, &event, 2, NULL) && event.what == mouseUp) {
			take_away();
			if (!start(argument, text->title, text->body, text->details))
				return;
		}
}

void iigs_alert(struct iigs_session *session)
{
	struct iigs_end *end = &session->end;
	static bool told;
	struct iigs_end_text text;
	if (told || !iigs_end_told(end))
		return;
	told = true;
	iigs_output_close(session->output);
	session->output = NULL;
	if (session->file)
		iigs_end_locate(end, &session->dispatch);
	end->refused = session->requests.refused;
	end->refused_names = session->requests.names;
	memcpy(end->refused_name, session->requests.name, sizeof(end->refused_name));
	iigs_end_text(end, session->name, &text);
	fprintf(stderr, "LaunchIIgsApp: %s %s\n%s%s", text.title, text.body, text.details, text.details[0] ? "\n" : "");
	fflush(NULL);
	show(session, &text);
}

#pragma mark In the process of the alert

static CFStringRef copied;

static void copy_details(void)
{
	PasteboardRef clipboard;
	CFDataRef text = CFStringCreateExternalRepresentation(NULL, copied, kCFStringEncodingUTF8, 0);
	if (text && PasteboardCreate(kPasteboardClipboard, &clipboard) == noErr) {
		if (PasteboardClear(clipboard) == noErr) {
			PasteboardSynchronize(clipboard);
			PasteboardPutItemFlavor(clipboard, (PasteboardItemID)1, CFSTR("public.utf8-plain-text"), text, kPasteboardFlavorNoFlags);
		}
		CFRelease(clipboard);
	}
	if (text)
		CFRelease(text);
}

/* The hit goes no further than the button, or else the Dialog Manager would close the alert. */
static OSStatus copy_hit(EventHandlerCallRef next, EventRef event, void *context)
{
	(void)next;
	(void)event;
	(void)context;
	copy_details();
	return noErr;
}

static Boolean filter(DialogRef alert, EventRecord *event, DialogItemIndex *hit)
{
	if (getppid() != 1)
		return StdFilterProc(alert, event, hit);
	/* The program's process is gone, and there is nothing left to quit. */
	*hit = kAlertStdAlertCancelButton;
	return true;
}

bool iigs_alert_run(int argc, char **argv, int *status)
{
	if (argc != 5 || (strcmp(argv[1], argument) && strcmp(argv[1], question)))
		return false;
	bool ask = !strcmp(argv[1], question);
	*status = 1;
	CFStringRef title = CFStringCreateWithCString(NULL, argv[2], kCFStringEncodingUTF8);
	const char *blank = argv[4][0] ? "\n\n" : "";
	CFStringRef body = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@%s%@"), CFStringCreateWithCString(NULL, argv[3], kCFStringEncodingUTF8),
		blank, CFStringCreateWithCString(NULL, argv[4], kCFStringEncodingUTF8));
	AlertStdCFStringAlertParamRec buttons;
	DialogRef alert;
	DialogItemIndex hit;
	ProcessSerialNumber self = {0, kCurrentProcess};
	if (!title || !body || GetStandardAlertDefaultParams(&buttons, kStdCFStringAlertVersionOne) != noErr)
		return true;
	copied = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@\n%@\n"), title, body);
	buttons.movable = true;
	buttons.defaultText = ask ? CFSTR("Force Quit") : CFSTR("Quit");
	if (ask)
		buttons.cancelText = CFSTR("Cancel");
	else
		buttons.otherText = CFSTR("Copy Details");
	buttons.defaultButton = kAlertStdAlertOKButton;
	buttons.cancelButton = ask ? kAlertStdAlertCancelButton : kAlertStdAlertOKButton;
	TransformProcessType(&self, kProcessTransformToForegroundApplication);
	if (CreateStandardAlert(ask ? kAlertCautionAlert : kAlertStopAlert, title, body, &buttons, &alert) != noErr)
		return true;
	const EventTypeSpec hits = {kEventClassControl, kEventControlHit};
	ControlRef button;
	if (!ask && GetDialogItemAsControl(alert, kAlertStdAlertOtherButton, &button) == noErr)
		InstallControlEventHandler(button, NewEventHandlerUPP(copy_hit), 1, &hits, NULL, NULL);
	SetFrontProcess(&self);
	ModalFilterUPP routine = NewModalFilterUPP(filter);
	if (RunStandardAlert(alert, routine, &hit) == noErr && (!ask || hit == kAlertStdAlertOKButton))
		*status = 0;
	return true;
}
