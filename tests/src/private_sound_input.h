// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keeps the recording tests away from a real microphone. They record only from a sound server that the run names itself, with
// PULSE_SERVER or PIPEWIRE_REMOTE, or from any with --real-microphone.

#ifndef PRIVATE_SOUND_INPUT_H
#define PRIVATE_SOUND_INPUT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define SOUND_INPUT_SKIP 77

static int sound_input_is_socket(const char *folder, const char *name)
{
	char path[2048];
	struct stat info;
	return snprintf(path, sizeof(path), "/Volumes/SystemRoot%s%s%s", folder, *folder ? "/" : "", name) < (int)sizeof(path)
		&& !stat(path, &info) && S_ISSOCK(info.st_mode);
}

// Whether the tests may record. CoreAudio tries the user's own server of the other kind when the one that is named does not answer,
// so a server that is named alone has to be there.
static int sound_input_allowed(int argc, const char *const *argv)
{
	for (int i = 1; i < argc; i++)
		if (!strcmp(argv[i], "--real-microphone"))
			return 1;
	const char *pulse = getenv("PULSE_SERVER"), *pipewire = getenv("PIPEWIRE_REMOTE"), *runtime = getenv("XDG_RUNTIME_DIR");
	const int named = pulse && *pulse, remote = pipewire && *pipewire;
	int allowed = named && remote;
	if (named && !remote)
	{
		if (!strncmp(pulse, "unix:", 5))
			pulse += 5;
		allowed = pulse[0] == '/' && sound_input_is_socket("", pulse);
	}
	else if (remote && !named)
		allowed = pipewire[0] == '/' ? sound_input_is_socket("", pipewire) : runtime && sound_input_is_socket(runtime, pipewire);
	if (!allowed)
		printf("SKIP recording: no sound server of the run's own in PULSE_SERVER or PIPEWIRE_REMOTE (--real-microphone for the real one)\n");
	return allowed;
}

#endif
