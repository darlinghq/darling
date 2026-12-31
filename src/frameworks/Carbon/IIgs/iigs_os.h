// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The files of the host as the operating system calls (GS/OS and ProDOS 16) show them. Folders are given to the guest as volumes, and it
// reaches nothing outside of them.
#ifndef IIGS_OS_H
#define IIGS_OS_H

#include <stdbool.h>
#include <stdint.h>

/* The embedder owns this state and can use it for one program after the other. The functions below return GS/OS errors, or 0. */
struct iigs_os;
struct iigs_os *iigs_os_create(void);
void iigs_os_destroy(struct iigs_os *os);
/* The first volume is the one that the machine started from. */
uint16_t iigs_os_register_volume(struct iigs_os *os, const char *name, const char *folder, bool read_only);
/* 0 to 31, or the one that GS/OS writes @ */
#define IIGS_OS_USER_PREFIX 32u
uint16_t iigs_os_set_prefix(struct iigs_os *os, unsigned number, const char *path);
/* The program that is about to start; the prefixes become those that it finds then. */
uint16_t iigs_os_set_program(struct iigs_os *os, const char *path);

#endif
