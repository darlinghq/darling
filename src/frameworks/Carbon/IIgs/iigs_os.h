// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The files of the host as the operating system calls (GS/OS and ProDOS 16) show them. Folders are given to the guest as volumes, and it
// reaches nothing outside of them.
#ifndef IIGS_OS_H
#define IIGS_OS_H

#include <stdbool.h>
#include <stdint.h>

/* What GetVersion returns. GUESS: a version of GS/OS with the calls that the manuals of System 6 describe. */
#define IIGS_OS_VERSION 0x0402u

/* The embedder owns this state and can use it for one program after the other. The functions below return GS/OS errors, or 0. */
struct iigs_os;
struct iigs_os *iigs_os_create(void);
void iigs_os_destroy(struct iigs_os *os);
/* The first volume is the one that the machine started from. */
uint16_t iigs_os_register_volume(struct iigs_os *os, const char *name, const char *folder, bool read_only);
/* 0 to 31, or the one that GS/OS writes @ */
#define IIGS_OS_USER_PREFIX 32u
uint16_t iigs_os_set_prefix(struct iigs_os *os, unsigned number, const char *path);
/* The program that is about to start; the prefixes become those that it finds then. The first one is what GS/OS calls the start program. */
uint16_t iigs_os_set_program(struct iigs_os *os, const char *path);
/* The file or folder of the host that a path names, opened for reading, or -1. The descriptor is the caller's. */
int iigs_os_open_path(const struct iigs_os *os, const char *path);

/* After IIGS_DISPATCH_QUIT: what is to run next. It is good until the next program ends. */
struct iigs_os_quit {
	const char *path; /* NULL if there is none */
	uint16_t flags;   /* as the program gave them */
	uint16_t error;   /* what is wrong with the pathname that the program gave, or 0 */
	bool first;       /* The program names none and none waits for its end: path is the start program. */
};
const struct iigs_os_quit *iigs_os_quit_result(const struct iigs_os *os);
/* After IIGS_DISPATCH_SHUTDOWN: bit 0, restart; bit 1, erase the RAM disks */
uint16_t iigs_os_shutdown_flags(const struct iigs_os *os);

#endif
