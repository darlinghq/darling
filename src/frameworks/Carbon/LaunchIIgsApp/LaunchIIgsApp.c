// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// LaunchIIgsApp [--volume folder] [--disk folder]... [--scale n] [--print] [--] program [document ...]
//
// execve of libsystem_kernel starts it for the path of a program; its first argument is then the one that the caller gave the program.
#include "iigs_session.h"

#include <fcntl.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <unistd.h>

static struct iigs_session session;

/* The program that a program starts gets a process of its own, as each program of the Mac has one. */
static int start_next(const char *scale, const struct iigs_launch_options *options, const char *next)
{
	char path[MAXPATHLEN], self[MAXPATHLEN];
	uint32_t size = sizeof(self);
	int file = iigs_os_open_path(session.dispatch.os, next);
	if (file < 0 || fcntl(file, F_GETPATH, path) < 0) {
		fprintf(stderr, "LaunchIIgsApp: the program ends to start another one, which is not there: %s\n", next);
		return 1;
	}
	if (_NSGetExecutablePath(self, &size))
		return 1;
	char *args[8 + 2 * IIGS_MORE_DISKS] = {self, (char *)"--scale", (char *)scale, (char *)"--volume", (char *)options->volume};
	size_t count = 5;
	for (size_t i = 0; i < options->disk_count; ++i) {
		args[count++] = (char *)"--disk";
		args[count++] = (char *)options->disks[i];
	}
	args[count++] = (char *)"--";
	args[count] = path;
	execv(self, args);
	perror("LaunchIIgsApp");
	return 1;
}

int main(int argc, char **argv)
{
	struct iigs_launch_options options = {.scale = 1};
	const char *scale = "1";
	int at = 1, status;
	bool ended = false; /* the options, by -- */
	if (iigs_alert_run(argc, argv, &status))
		return status;
	for (; at < argc && !ended && !strncmp(argv[at], "--", 2); ++at) {
		if (!argv[at][2])
			ended = true;
		else if (!strcmp(argv[at], "--volume") && at + 1 < argc)
			options.volume = argv[++at];
		else if (!strcmp(argv[at], "--disk") && at + 1 < argc && options.disk_count < IIGS_MORE_DISKS)
			options.disks[options.disk_count++] = argv[++at];
		else if (!strcmp(argv[at], "--scale") && at + 1 < argc)
			options.scale = atoi(scale = argv[++at]);
		else if (!strcmp(argv[at], "--print"))
			options.print = true;
		else
			break;
	}
	if (at >= argc || (!ended && !strncmp(argv[at], "--", 2)) || options.scale < 1 || options.scale > 4) {
		fprintf(stderr, "usage: LaunchIIgsApp [--volume folder] [--disk folder]... [--scale 1-4] [--print] [--] program [document ...]\n");
		return 64;
	}
	options.program = argv[at];
	options.documents = (const char *const *)argv + at + 1;
	options.document_count = (size_t)(argc - at - 1);
	if (!iigs_session_start(&session, &options)) {
		iigs_alert(&session);
		return 1;
	}
	char next[1024], folder[MAXPATHLEN];
	status = iigs_session_run(&session, next, sizeof(next));
	iigs_alert(&session);
	if (!status && *next) {
		if (!options.volume) {
			if (!realpath(options.program, folder))
				return 1;
			*strrchr(folder, '/') = 0;
			options.volume = folder;
		}
		return start_next(scale, &options, next);
	}
	iigs_session_end(&session);
	return status;
}
