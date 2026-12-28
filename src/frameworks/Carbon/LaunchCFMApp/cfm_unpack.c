/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "cfm_unpack.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

#include <pef/macbinary.h>

#ifndef __APPLE__

int cfm_unpack(const char *path, struct cfm_file *file, const struct cfm_host *host, char *err, size_t cap)
{
	(void)path; (void)file; (void)host; (void)err; (void)cap;
	return 1;
}

#else

/* The cache: one folder per state of a MacBinary file (device, node, size, time of change), with the unpacked file under the MacBinary
   file's name, "origin" with its path and "lock", which every process that uses the folder holds shared for as long as it runs */

enum { HEADER = 128 };

/* CRC-16 with the polynomial 0x1021, initially 0: the header CRC of MacBinary II */
static unsigned header_crc(const unsigned char *b)
{
	unsigned crc = 0, i, bit;

	for (i = 0; i < 124; i++) {
		crc ^= (unsigned)b[i] << 8;
		for (bit = 0; bit < 8; bit++)
			crc = (crc & 0x8000) != 0 ? crc << 1 ^ 0x1021 : crc << 1;
		crc &= 0xFFFF;
	}
	return crc;
}

static void key_of(const struct stat *st, char *key, size_t cap)
{
	snprintf(key, cap, "%llx-%llx-%llx-%llx.%lx", (unsigned long long)st->st_dev, (unsigned long long)st->st_ino,
		(unsigned long long)st->st_size, (unsigned long long)st->st_mtimespec.tv_sec, st->st_mtimespec.tv_nsec);
}

static int join(char *out, const char *dir, const char *name)
{
	return snprintf(out, PATH_MAX, "%s/%s", dir, name) < PATH_MAX;
}

static int write_whole(const char *path, const void *data, size_t length)
{
	const unsigned char *b = data;
	size_t done = 0;
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);

	if (fd < 0)
		return 0;
	while (done < length) {
		ssize_t n = write(fd, b + done, length - done);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0) {
			int why = n == 0 ? ENOSPC : errno;

			close(fd);
			errno = why;
			return 0;
		}
		done += (size_t)n;
	}
	return close(fd) == 0;
}

/* The lock of an entry, held shared; -1 if the entry is gone or going */
static int hold(const char *entry, int create)
{
	char path[PATH_MAX];
	struct stat st;
	int fd;

	if (!join(path, entry, "lock") || (fd = open(path, O_RDWR | O_CLOEXEC | (create ? O_CREAT : 0), 0600)) < 0)
		return -1;
	if (flock(fd, LOCK_SH) != 0 || fstat(fd, &st) != 0 || st.st_nlink == 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static void remove_entry(const char *entry)
{
	char path[PATH_MAX];
	struct dirent *e;
	DIR *d = opendir(entry);

	if (d == NULL)
		return;
	while ((e = readdir(d)) != NULL) {
		if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 && join(path, entry, e->d_name))
			unlink(path);
	}
	closedir(d);
	rmdir(entry);
}

/* Removes the entries whose MacBinary file is gone or changed, and what an interrupted start left, unless a process uses them */
static void prune(const char *cache, const char *keep)
{
	char entry[PATH_MAX], path[PATH_MAX], origin[PATH_MAX], key[96];
	struct dirent *e;
	struct stat st;
	DIR *d = opendir(cache);

	if (d == NULL)
		return;
	while ((e = readdir(d)) != NULL) {
		ssize_t n = 0;
		int fd, stale;

		if (e->d_name[0] == '.' || strcmp(e->d_name, keep) == 0 || !join(entry, cache, e->d_name))
			continue;
		if (strncmp(e->d_name, "new.", 4) == 0) {
			/* a young one may not have its lock yet */
			stale = stat(entry, &st) == 0 && time(NULL) - st.st_mtimespec.tv_sec > 3600;
		} else {
			if (join(path, entry, "origin") && (fd = open(path, O_RDONLY)) >= 0) {
				n = read(fd, origin, sizeof origin - 1);
				close(fd);
			}
			origin[n > 0 ? n : 0] = '\0';
			stale = n <= 0 || stat(origin, &st) != 0;
			if (!stale) {
				key_of(&st, key, sizeof key);
				stale = strcmp(key, e->d_name) != 0;
			}
		}
		if (!stale || !join(path, entry, "lock"))
			continue;
		fd = open(path, O_RDWR);
		if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) != 0) {
			close(fd);
			continue;
		}
		remove_entry(entry);
		if (fd >= 0)
			close(fd);
	}
	closedir(d);
}

/* The unpacked file in the folder dir: the data fork, the resource fork and the Finder information, as the File Manager keeps them */
static int write_copy(const char *copy, const unsigned char *header, const struct cfm_file *file)
{
	unsigned char info[32] = {0};

	if (!write_whole(copy, file->data, file->length))
		return 0;
	if (file->fork != NULL && setxattr(copy, "com.apple.ResourceFork", file->fork, file->fork_length, 0, 0) != 0)
		return 0;
	memcpy(info, header + 65, 8);          /* type and creator */
	info[8] = header[73];                  /* Finder flags, high byte */
	info[9] = header[122] >= 129 ? header[101] : 0;
	/* MacBinary II: these flags of the original are not carried over (on the desktop, "inited", invisible to the program and the like) */
	info[8] &= (unsigned char)~0x01;
	info[9] &= (unsigned char)~0x03;
	memcpy(info + 10, header + 75, 6);     /* location and window */
	return setxattr(copy, "com.apple.FinderInfo", info, sizeof info, 0, 0) == 0;
}

static int make_folders(char *path)
{
	char *p;

	for (p = path + 1; (p = strchr(p, '/')) != NULL; p++) {
		*p = '\0';
		if (mkdir(path, 0700) != 0 && errno != EEXIST) {
			*p = '/';
			return 0;
		}
		*p = '/';
	}
	return mkdir(path, 0700) == 0 || errno == EEXIST;
}

int cfm_unpack(const char *path, struct cfm_file *file, const struct cfm_host *host, char *err, size_t cap)
{
	typedef unsigned char (*set_content_fn)(const char *, const char *);
	set_content_fn set = host->find_routine != NULL ? (set_content_fn)host->find_routine(host->ctx, "_FSSetProgramContent") : NULL;
	char cache[PATH_MAX], entry[PATH_MAX], temporary[PATH_MAX], copy[PATH_MAX], record[PATH_MAX], original[PATH_MAX], key[96];
	unsigned char header[HEADER];
	const char *home = getenv("HOME"), *name;
	struct stat st;
	int fd, lock = -1;

	if (set == NULL)
		return 1;
	fd = open(path, O_RDONLY);
	if (fd < 0 || fstat(fd, &st) != 0 || read(fd, header, HEADER) != HEADER) {
		snprintf(err, cap, "cannot read the MacBinary header: %s", strerror(errno));
		if (fd >= 0)
			close(fd);
		return 0;
	}
	close(fd);
	/* byte 122 is the version that wrote the file, byte 123 the oldest that can read it; from II (129) on the header has a CRC */
	if (header[122] >= 129 && header_crc(header) != ((unsigned)header[124] << 8 | header[125])) {
		snprintf(err, cap, "damaged MacBinary file: the header's CRC does not match");
		return 0;
	}
	if (header[122] >= 129 && header[123] > 130) {
		snprintf(err, cap, "the MacBinary file needs a newer version of the format (%u)", header[123]);
		return 0;
	}
	if (realpath(path, original) == NULL || home == NULL
			|| snprintf(cache, sizeof cache, "%s/Library/Caches/org.darlinghq.LaunchCFMApp/MacBinary", home) >= (int)sizeof cache) {
		snprintf(err, cap, "cannot tell where to unpack the MacBinary file");
		return 0;
	}
	name = strrchr(original, '/') + 1;
	key_of(&st, key, sizeof key);
	if (!make_folders(cache) || !join(entry, cache, key) || !join(copy, entry, name)) {
		snprintf(err, cap, "cannot unpack the MacBinary file: %s", strerror(errno));
		return 0;
	}
	prune(cache, key);
	if (access(copy, F_OK) == 0)
		lock = hold(entry, 0);
	if (lock < 0) {
		/* built aside and renamed into place, so that an entry that exists is whole */
		if (!join(temporary, cache, "new.XXXXXX") || mkdtemp(temporary) == NULL || (lock = hold(temporary, 1)) < 0
				|| !join(record, temporary, "origin") || !write_whole(record, original, strlen(original))
				|| !join(record, temporary, name) || !write_copy(record, header, file)) {
			snprintf(err, cap, "cannot unpack the MacBinary file into %s: %s", cache, strerror(errno));
			remove_entry(temporary);
			return 0;
		}
		if (rename(temporary, entry) != 0) {
			/* another start of the same file got there first */
			remove_entry(temporary);
			close(lock);
			if ((lock = hold(entry, 0)) < 0 || access(copy, F_OK) != 0) {
				snprintf(err, cap, "cannot unpack the MacBinary file into %s: %s", entry, strerror(errno));
				return 0;
			}
		}
	}
	/* the file may have been moved since the copy was made */
	if (join(record, entry, "origin"))
		write_whole(record, original, strlen(original));
	if (!set(original, copy)) {
		snprintf(err, cap, "cannot use the unpacked copy of the MacBinary file");
		return 0;
	}
	/* lock stays open for the life of the process */
	file->unpacked = 1;
	return 1;
}

#endif
