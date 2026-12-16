// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// DrawMenuBar before any window exists (32-bit Carbon): the menu bar window of the application is created on demand and the call returns,
// on every window system backend (a Wayland session blocked in it). Prints PASS when the call returns within 10 seconds. Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the classic Menu Manager is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <pthread.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static volatile int g_done;

static void *watchdog(void *arg)
{
	(void) arg;
	for (int i = 0; i < 100 && !g_done; i++)
		usleep(100 * 1000);
	if (!g_done) {
		printf("FAIL: DrawMenuBar did not return within 10 seconds\n");
		fflush(stdout);
		_exit(1);
	}
	return NULL;
}

int main(void)
{
	pthread_t t;
	MenuRef menu = NULL;

	pthread_create(&t, NULL, watchdog, NULL);
	InitCursor();
	if (CreateNewMenu(1, 0, &menu) != noErr || !menu) {
		printf("FAIL: CreateNewMenu\n");
		return 1;
	}
	SetMenuTitleWithCFString(menu, CFSTR("Test"));
	InsertMenu(menu, 0);
	DrawMenuBar();
	g_done = 1;
	pthread_join(t, NULL);
	printf("PASS\n");
	return 0;
}

#endif
