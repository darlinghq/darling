// Copyright (C) 2026 Lubos Dolezel
//
// Which program gets the keys when a Carbon program selects a window while another program holds the keyboard focus:
// a program that is starting takes them, one that declared itself a background (UI element) application does not.
// The program runs itself twice: first as the one that holds the focus, then as the one under test.
//
// Needs a window system. On Wayland the compositor alone decides about the focus of a new window, so the background
// case is left out there. The keys are posted with CGEventPost().
#include <Carbon/Carbon.h>
#include <crt_externs.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int g_keys;

static void post(void)
{
	for (int down = 1; down >= 0; down--)
	{
		CGEventRef event = CGEventCreateKeyboardEvent(NULL, 0x00, down);

		CGEventPost(kCGSessionEventTap, event);
		CFRelease(event);
		usleep(50000);
	}
}

static OSStatus keyPressed(EventHandlerCallRef call, EventRef event, void* data)
{
	g_keys++;
	printf("KEY\n");
	return noErr;
}

// The program under test types once its window had time to get the focus, and says whether it got the key itself
static void* typer(void* arg)
{
	usleep(2000000);
	post();
	usleep(1000000);
	printf(g_keys ? "OWN\n" : "NOTOWN\n");
	_exit(0);
}

static int window(const char* role)
{
	ProcessSerialNumber self = { 0, kCurrentProcess };
	EventTypeSpec type = { kEventClassKeyboard, kEventRawKeyDown };
	Rect holderBounds = { 100, 100, 300, 400 };
	Rect otherBounds = { 350, 500, 550, 800 };
	int holder = strcmp(role, "holder") == 0;
	WindowRef shown;
	pthread_t thread;

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(holder ? 40 : 20);
	TransformProcessType(&self, strcmp(role, "background") == 0 ? kProcessTransformToUIElementApplication
		: kProcessTransformToForegroundApplication);
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowCompositingAttribute,
		holder ? &holderBounds : &otherBounds, &shown) != noErr)
		return 1;
	InstallEventHandler(GetApplicationEventTarget(), keyPressed, 1, &type, NULL, NULL);
	ShowWindow(shown);
	SelectWindow(shown);
	if (holder)
		printf("READY\n");
	else
		pthread_create(&thread, NULL, typer, NULL);
	RunApplicationEventLoop();
	return 0;
}

static FILE* run(const char* program, const char* role, pid_t* pid)
{
	int ends[2];
	posix_spawn_file_actions_t actions;
	char* arguments[] = { (char*) program, (char*) role, NULL };

	if (pipe(ends) != 0)
		return NULL;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, ends[1], STDOUT_FILENO);
	posix_spawn_file_actions_addclose(&actions, ends[0]);
	int error = posix_spawn(pid, program, &actions, NULL, arguments, *_NSGetEnviron());
	posix_spawn_file_actions_destroy(&actions);
	close(ends[1]);
	return error == 0 ? fdopen(ends[0], "r") : NULL;
}

// Whether a line that is exactly the given one comes before the end of the output
static int says(FILE* output, const char* line)
{
	char got[512];

	while (fgets(got, sizeof(got), output))
		if (strcmp(got, line) == 0)
			return 1;
	return 0;
}

// Runs the program under test beside the holder; returns whether it got the key it typed
static int gotKey(const char* program, const char* role)
{
	pid_t holder, other;
	FILE* held = run(program, "holder", &holder);
	char line[512];
	int own = -1;

	if (!held || !says(held, "READY\n"))
		return -1;
	usleep(2000000);

	FILE* tested = run(program, role, &other);

	while (tested && fgets(line, sizeof(line), tested))
	{
		if (strcmp(line, "OWN\n") == 0)
			own = 1;
		else if (strcmp(line, "NOTOWN\n") == 0)
			own = 0;
	}
	kill(holder, SIGKILL);
	// A key the program under test did not get went to the program that had the focus
	if (own == 0 && !says(held, "KEY\n"))
		own = -1;
	waitpid(holder, NULL, 0);
	waitpid(other, NULL, 0);
	return own;
}

int main(int argc, char** argv)
{
	if (argc > 1)
		return window(argv[1]);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}

	int failures = 0;
	int own = gotKey(argv[0], "front");

	printf("%s: a starting program takes the keys from another one (%d)\n", own == 1 ? "ok" : "FAIL", own);
	failures += own != 1;
	if (!getenv("WAYLAND_DISPLAY"))
	{
		own = gotKey(argv[0], "background");
		printf("%s: a background program leaves them where they are (%d)\n", own == 0 ? "ok" : "FAIL", own);
		failures += own != 0;
	}
	printf(failures ? "FAILED: %d\n" : "PASS carbon_window_focus\n", failures);
	return failures != 0;
}
