// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// LaunchIIgsApp: one program with its machine, from the launch to its end. The files follow those of the classic programs:
// iigs_launch.c sets the machine and the screen up and starts the program (classic_launch.c), iigs_run.c runs it (classic_run.c),
// iigs_alert.c tells the user why it ended (cfm_quit_alert.c), and iigs_requests.c remembers what the program asked for.
#ifndef IIGS_SESSION_H
#define IIGS_SESSION_H

#include "iigs_clock.h"
#include "iigs_end.h"
#include "iigs_hardware.h"
#include "iigs_host_audio.h"
#include "iigs_managers.h"
#include "iigs_math.h"
#include "iigs_os.h"
#include "iigs_text_screen.h"
#include "iigs_tools.h"

/* What the program asked for, as far as its end needs it */
struct iigs_requests {
	unsigned long refused; /* calls that are not there, and missing tool sets */
	unsigned names;
	char name[IIGS_END_NAMES][IIGS_END_NAME];
	bool toolsets[256];    /* those that were reported */
	bool at_work;          /* the program has begun to work with its user */
	uint64_t looked;       /* when it last asked the system for what the user does, in cycles */
};

struct iigs_session {
	struct iigs_memory memory;
	struct iigs_cpu cpu;
	struct iigs_hardware hardware;
	struct iigs_clock clock;
	struct { unsigned depth; double since; } calls; /* of the program that are not over, and when the first of them began */
	struct iigs_dispatch dispatch;
	struct iigs_qd qd;
	struct iigs_managers managers;
	struct iigs_math math;
	struct iigs_sane sane;
	struct iigs_audio audio;
	struct iigs_sound sound;
	struct iigs_output *output;
	struct iigs_omf *file;
	struct iigs_omf_image image;
	uint8_t *bytes;             /* of the load file */
	uint8_t shown[0x300];       /* the control bytes and palettes that the screen was last drawn with */
	struct iigs_text_screen text;
	bool shown_on, text_on, screen;
	int scale;
	struct iigs_requests requests;
	struct iigs_end end;        /* why the program does not go on, as soon as that is known */
	char name[64];
};

enum { IIGS_MORE_DISKS = 8 };

struct iigs_launch_options {
	const char *program;        /* a load file of the host */
	const char *disks[IIGS_MORE_DISKS]; /* folders that are the other disks of the machine */
	size_t disk_count;
	const char *volume;         /* the folder that is the disk of the program; NULL for the program's own */
	const char *const *documents;
	size_t document_count;
	bool print;                 /* the documents are to be printed, not opened */
	int scale;                  /* host pixels for one of the 640 by 400 */
};

/* False with a line on stderr when the program cannot be started; the end says so when there is something to tell the user. */
bool iigs_session_start(struct iigs_session *session, const struct iigs_launch_options *options);
/* Runs the program to its end; the result is the status to exit with. The GS/OS path of a program that is to be started next is in
 * next, which is empty without one. */
int iigs_session_run(struct iigs_session *session, char *next, size_t size);
void iigs_session_end(struct iigs_session *session);

/* The classic screen of HIToolbox over the guest's screen memory */
bool iigs_screen_open(struct iigs_session *session);
/* Shows changed palettes and line control bytes; pixels show themselves. */
void iigs_screen_refresh(struct iigs_session *session);

/* iigs_run.c, for the tool sets: the tick count of the machine */
uint64_t iigs_run_ticks(void *context);
/* iigs_run.c, for the registers: the program reads the keyboard register, or has looked for a disk for a long time. */
void iigs_run_want_key(void *context);
void iigs_run_disk(void *context, uint32_t address, bool write);

/* iigs_requests.c. A call, tool set or register that is not there gets a line on stderr when the program first asks for it. */
void iigs_requests_served(struct iigs_session *session);
void iigs_requests_unserved(void *context, const struct iigs_dispatch_result *call);
void iigs_requests_toolset(void *context, uint16_t number);
void iigs_requests_register(void *context, uint32_t address, bool write);
/* Whether a program that has quit gave up because something is not there */
bool iigs_requests_gave_up(const struct iigs_session *session);

/* Tells the end on stderr and, where there is a display, in an alert, which stays until the user has read it. Once in a run. */
void iigs_alert(struct iigs_session *session);
void iigs_alert_begin(struct iigs_session *session);
/* The user closes the window of the screen. */
void iigs_close_requested(void);
/* The process of the alert itself: whether these are its arguments */
bool iigs_alert_run(int argc, char **argv, int *status);

#endif
