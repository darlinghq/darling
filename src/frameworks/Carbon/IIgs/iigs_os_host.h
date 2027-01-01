// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the files of the operating system calls ask of the host and what Linux and Darwin call by other names.
#ifndef IIGS_OS_HOST_H
#define IIGS_OS_HOST_H

#include <stdbool.h>
#include <sys/types.h>
#include <time.h>

/* False where the file system does not know it. */
bool os_host_birth(int parent, const char *leaf, time_t *when);
/* Room on the disk behind a file whose size stays; 0 or -1 with errno. */
int os_host_reserve(int fd, off_t offset, off_t size);
/* Fails with EEXIST when the new name is taken. */
int os_host_rename_new(int from, const char *old_name, int to, const char *new_name);
/* A new file for our own use that has no name */
int os_host_unnamed(void);

/* Extended attributes by the names that they have on macOS. The size of the value, or -1 with errno; with a size of 0, nothing is read. */
ssize_t os_host_attribute(int fd, const char *name, void *value, size_t size);
int os_host_set_attribute(int fd, const char *name, const void *value, size_t size);
/* 0 also when there is no such attribute. */
int os_host_remove_attribute(int fd, const char *name);

#endif
