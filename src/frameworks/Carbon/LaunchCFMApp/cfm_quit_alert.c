/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "cfm_quit_alert.h"

#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ARGUMENT "-unexpected-quit"
/* LaunchServices starts a classic program as a launchd job of this name */
#define JOB_PREFIX "application.classic."

#define COREFOUNDATION "/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"
#define CARBON "/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon"

static const int fault_signals[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT };

/* made before there is a fault: a signal handler cannot */
static char self_path[4096];
static char number[16];
static char *alert_argv[] = { self_path, (char *)ARGUMENT, number, NULL, NULL };

static void on_fault(int sig)
{
	/* "-" and the signal's two digits at most */
	number[0] = '-';
	number[1] = (char)('0' + sig / 10);
	number[2] = (char)('0' + sig % 10);
	number[3] = '\0';
	execv(self_path, alert_argv);
	/* the handler was reset when the signal came: returning faults again and ends the process */
}

void cfm_quit_alert_arm(const char *program_path)
{
	static char stack[64 * 1024];
	stack_t alternate = { .ss_sp = stack, .ss_size = sizeof stack };
	const char *job = getenv("XPC_SERVICE_NAME"), *x11 = getenv("DISPLAY"), *wayland = getenv("WAYLAND_DISPLAY");
	const char *name = strrchr(program_path, '/');
	uint32_t size = sizeof self_path;
	struct sigaction action;
	size_t i;

	if (job == NULL || strncmp(job, JOB_PREFIX, sizeof JOB_PREFIX - 1) != 0 || isatty(STDERR_FILENO))
		return;
	if ((x11 == NULL || *x11 == '\0') && (wayland == NULL || *wayland == '\0'))
		return;
	if (_NSGetExecutablePath(self_path, &size) != 0)
		return;
	alert_argv[3] = strdup(name != NULL ? name + 1 : program_path);
	if (alert_argv[3] == NULL)
		return;
	/* a fault of the stack has no room for the handler there */
	sigaltstack(&alternate, NULL);
	memset(&action, 0, sizeof action);
	action.sa_handler = on_fault;
	action.sa_flags = SA_ONSTACK | SA_RESETHAND;
	sigemptyset(&action.sa_mask);
	for (i = 0; i < sizeof fault_signals / sizeof fault_signals[0]; i++)
		sigaction(fault_signals[i], &action, NULL);
}

void cfm_quit_alert(int status)
{
	if (alert_argv[3] == NULL)
		return;
	snprintf(number, sizeof number, "%d", status);
	fflush(NULL);
	execv(self_path, alert_argv);
}

/* kCFStringEncodingUTF8 and kAlertStopAlert (CFString.h, Dialogs.h) */
static void show(const char *program)
{
	void *cf = dlopen(COREFOUNDATION, RTLD_NOW), *carbon = dlopen(CARBON, RTLD_NOW);
	void *(*string)(const void *, const char *, uint32_t);
	int32_t (*create)(int16_t, const void *, const void *, const void *, void **);
	int32_t (*run)(void *, void *, int16_t *);
	char text[512];
	const void *message;
	void *alert = NULL;
	int16_t item;

	if (cf == NULL || carbon == NULL)
		return;
	string = (void *(*)(const void *, const char *, uint32_t))dlsym(cf, "CFStringCreateWithCString");
	create = (int32_t (*)(int16_t, const void *, const void *, const void *, void **))dlsym(carbon, "CreateStandardAlert");
	run = (int32_t (*)(void *, void *, int16_t *))dlsym(carbon, "RunStandardAlert");
	if (string == NULL || create == NULL || run == NULL)
		return;
	snprintf(text, sizeof text, "The application \xe2\x80\x9c%s\xe2\x80\x9d quit unexpectedly.", program);
	message = string(NULL, text, 0x08000100);
	if (message != NULL && create(0, message, NULL, NULL, &alert) == 0)
		run(alert, NULL, &item);
}

int cfm_quit_alert_run(int argc, char **argv, int *status)
{
	sigset_t none;

	if (argc != 4 || strcmp(argv[1], ARGUMENT) != 0)
		return 0;
	/* the signal that brought the process here is still blocked */
	sigemptyset(&none);
	sigprocmask(SIG_SETMASK, &none, NULL);
	show(argv[3]);
	*status = atoi(argv[2]);
	/* a fault ends the process as the same signal would have */
	if (*status < 0) {
		signal(-*status, SIG_DFL);
		raise(-*status);
		*status = 128 - *status;
	}
	return 1;
}
