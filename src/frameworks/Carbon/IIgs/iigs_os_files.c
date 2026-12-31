// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#define _GNU_SOURCE
#include "iigs_os_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

uint32_t os_blocks(uint32_t size)
{
	return size / OS_BLOCK + (size % OS_BLOCK != 0);
}

uint32_t os_size(off_t size)
{
	if (size <= 0)
		return 0;
	return (uint64_t)size > UINT32_MAX ? UINT32_MAX : (uint32_t)size;
}

bool os_same_object(const struct stat *a, const struct stat *b)
{
	return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

bool os_subject_current(int parent, const char *leaf, const struct stat *identity)
{
	struct stat st;
	return fstatat(parent, leaf, &st, AT_SYMLINK_NOFOLLOW) == 0 && os_same_object(&st, identity) &&
		(S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && st.st_nlink == 1));
}

static bool decode_clock(struct tm *record, time_t *value)
{
	if (record->tm_mon < 0 || record->tm_mon > 11 || record->tm_mday < 1 ||
		record->tm_mday > 31 || record->tm_hour > 23 || record->tm_min > 59 || record->tm_sec > 59)
		return false;
	int day = record->tm_mday;
	/* The clock of the guest is that of its user: it knows no time zones. */
	record->tm_isdst = -1;
	*value = mktime(record);
	return day == record->tm_mday;
}

/* GS/OS Reference, table 4-2, and the two words of ProDOS 16 in appendix A, CREATE. Whatever is zero is taken from base. */
static bool change_date(const struct os_call *call, unsigned field, time_t base, time_t *when)
{
	const uint8_t *bytes = os_field(call, field);
	if (!bytes)
		return true;
	struct tm record = {0};
	if (call->standard) {
		static const uint8_t zero[8];
		if (memcmp(bytes, zero, sizeof(zero)) == 0) {
			*when = base;
			return true;
		}
		record.tm_sec = bytes[0];
		record.tm_min = bytes[1];
		record.tm_hour = bytes[2];
		record.tm_year = bytes[3];
		record.tm_mday = bytes[4] + 1;
		record.tm_mon = bytes[5];
	} else {
		uint32_t date = os_arg(call, field), clock = os_arg(call, field + 1);
		if (!date && !clock) {
			*when = base;
			return true;
		}
		if (!localtime_r(&base, &record) || (clock & 0xe0c0u))
			return false;
		if (date) {
			/* Appendix A counts from 1901 as 1, as ProDOS does. */
			record.tm_year = (int)(date >> 9);
			record.tm_mon = (int)((date >> 5) & 15u) - 1;
			record.tm_mday = (int)(date & 31u);
		}
		if (clock) {
			record.tm_hour = (int)(clock >> 8);
			record.tm_min = (int)(clock & 63u);
			record.tm_sec = 0;
		}
	}
	return decode_clock(&record, when);
}

void os_dates(struct os_call *call, unsigned field, time_t value, bool packed)
{
	struct tm record;
	bool valid = localtime_r(&value, &record) && record.tm_year >= 0 &&
		record.tm_year <= (packed ? 127 : 255);
	if (packed) {
		uint32_t date = 0, clock = 0;
		if (valid) {
			date = ((unsigned)record.tm_year << 9) | ((unsigned)(record.tm_mon + 1) << 5) |
				(unsigned)record.tm_mday;
			clock = ((unsigned)record.tm_hour << 8) | (unsigned)record.tm_min;
		}
		os_put(call, field, date);
		os_put(call, field + 1, clock);
	} else {
		uint8_t date[8] = {0};
		if (valid) {
			date[0] = (uint8_t)record.tm_sec;
			date[1] = (uint8_t)record.tm_min;
			date[2] = (uint8_t)record.tm_hour;
			date[3] = (uint8_t)record.tm_year;
			date[4] = (uint8_t)(record.tm_mday - 1);
			date[5] = (uint8_t)record.tm_mon;
			date[7] = (uint8_t)(record.tm_wday + 1);
		}
		os_put_bytes(call, field, date);
	}
}

unsigned os_storage(const struct stat *stat, const struct os_metadata *metadata)
{
	return S_ISDIR(stat->st_mode) ? 0x0d : metadata->resource ? 5 : 1;
}

static uint16_t get_info(struct os_call *call, const struct os_location *location,
	const struct os_metadata *metadata)
{
	os_put(call, 2, metadata->access);
	os_put(call, 3, metadata->type.type);
	os_put(call, 4, metadata->type.aux);
	os_put(call, 5, os_storage(&location->stat, metadata));
	os_dates(call, 6, metadata->created, !call->standard);
	os_dates(call, call->standard ? 7u : 8u, metadata->modified, !call->standard);
	uint32_t blocks = os_size(location->stat.st_blocks);
	os_put(call, 10, blocks);
	if (!call->standard)
		return 0;
	os_put(call, 9, os_size(location->stat.st_size));
	os_put(call, 11, metadata->resource_eof);
	os_put(call, 12, os_blocks(metadata->resource_eof));
	return os_options(call, 8);
}

/* A program that the guest makes can be started by its path, like any other of the host. */
static void make_executable(const struct os_location *location, const struct os_metadata *metadata)
{
	mode_t mode = location->stat.st_mode & 07777;
	mode_t wanted = mode | (mode & 0444) >> 2;
	if (!S_ISREG(location->stat.st_mode) || metadata->type.type != IIGS_TYPE_S16 || mode == wanted)
		return;
	int fd = os_open_subject(location, O_RDONLY);
	if (fd >= 0) {
		/* ProDOS has no such permission: a file that only another user may change is no error for the guest. */
		(void)fchmod(fd, wanted);
		close(fd);
	}
}

static uint16_t set_info(struct os_call *call, struct os_location *location, struct os_metadata *metadata)
{
	bool program = metadata->type.type == IIGS_TYPE_S16;
	if (call->operation == 0x0b) {
		if (!(metadata->access & OS_BACKUP))
			return 0;
		metadata->access &= (uint16_t)~OS_BACKUP;
	} else {
		if (call->count >= 2)
			metadata->access = (uint16_t)(os_arg(call, 2) | OS_BACKUP);
		if (call->count >= 3)
			metadata->type.type = (uint16_t)os_arg(call, 3);
		if (call->count >= 4)
			metadata->type.aux = os_arg(call, 4);
		if (!change_date(call, 6, metadata->created, &metadata->created) ||
			!change_date(call, call->standard ? 7u : 8u, time(NULL), &metadata->modified))
			return OS_PARAM;
		if (call->standard) {
			uint16_t error = os_options(call, 8);
			if (error)
				return error;
		}
	}
	uint16_t error = os_metadata_write(location, metadata, NULL);
	if (!error && !program)
		make_executable(location, metadata);
	return error;
}

static uint16_t fresh_name(const struct os_location *location)
{
	char visible[OS_NAME + 1], companion[OS_NAME + 1];
	if (!os_sidecar_name(location->leaf, companion) || !os_visible(location->leaf, visible) || strcmp(visible, location->leaf) != 0)
		return OS_SYNTAX;
	struct stat st;
	if (fstatat(location->parent, companion, &st, AT_SYMLINK_NOFOLLOW) == 0)
		return S_ISLNK(st.st_mode) ? OS_ACCESS : OS_EXISTS;
	return errno == ENOENT ? 0 : os_errno(errno);
}

static uint16_t create(struct os_call *call, struct os_location *location)
{
	/* GS/OS Reference, Create */
	uint32_t storage = os_arg(call, 5);
	uint32_t data = call->standard ? os_arg(call, 6) : 0;
	uint32_t resource = call->standard ? os_arg(call, 7) : 0;
	if (storage > 3 && storage != 0x0d && storage != 5 && storage != 0x8005)
		return OS_STORAGE;
	if (data > OS_MAX_FILE || resource > OS_MAX_FILE)
		return OS_PARAM;
	if (location->root)
		return OS_EXISTS;
	if (storage == 0x8005) {
		if (!location->exists)
			return OS_FILE;
		if (!S_ISREG(location->stat.st_mode))
			return OS_ADD_FORK;
		if (os_is_open(call->os, &location->stat))
			return OS_BUSY;
		struct os_metadata metadata;
		uint16_t error = os_metadata_read(location, &metadata, NULL);
		if (error)
			return error;
		if (metadata.resource || !(metadata.access & OS_WRITE))
			return metadata.resource ? OS_HAS_FORK : OS_ACCESS;
		metadata.resource = true;
		metadata.access |= OS_BACKUP;
		error = os_metadata_write(location, &metadata, &(struct os_fork){.fd = -1});
		return error;
	}
	if (location->exists)
		return OS_EXISTS;
	bool directory = storage == 0x0d;
	if (location->trailing && !directory)
		return OS_SYNTAX;
	if (call->os->uppercase)
		os_uppercase(location->leaf);
	uint16_t error = fresh_name(location);
	if (error)
		return error;
	int fd = -1;
	if (directory) {
		if (mkdirat(location->parent, location->leaf, 0777) < 0)
			return os_errno(errno);
	} else {
		fd = openat(location->parent, location->leaf, O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_EXCL | O_CREAT, 0666);
		if (fd < 0)
			return os_errno(errno);
		if (data && os_host_reserve(fd, 0, (off_t)data) < 0)
			error = os_errno(errno);
	}
	struct os_metadata metadata;
	if (!error && fstatat(location->parent, location->leaf, &location->stat, AT_SYMLINK_NOFOLLOW) < 0)
		error = os_errno(errno);
	if (!error)
		error = os_metadata_read(location, &metadata, NULL);
	if (!error) {
		if (call->count >= 2)
			metadata.access = (uint16_t)(os_arg(call, 2) | OS_BACKUP);
		if (!directory)
			metadata.type.type = (uint16_t)os_arg(call, 3);
		metadata.type.aux = os_arg(call, 4);
		metadata.resource = storage == 5;
		if (!call->standard && !change_date(call, 6, metadata.created, &metadata.created))
			error = OS_PARAM;
	}
	if (!error)
		error = os_metadata_write(location, &metadata, metadata.resource ? &(struct os_fork){.fd = -1} : NULL);
	if (fd >= 0)
		close(fd);
	if (error) {
		(void)unlinkat(location->parent, location->leaf, directory ? AT_REMOVEDIR : 0);
		return error;
	}
	make_executable(location, &metadata);
	if (storage < 4)
		os_put(call, 5, 1);
	return 0;
}

static bool has_companion(const struct os_location *location, char name[OS_NAME + 1])
{
	struct stat st;
	return os_sidecar_name(location->leaf, name) &&
		fstatat(location->parent, name, &st, AT_SYMLINK_NOFOLLOW) == 0 &&
		S_ISREG(st.st_mode) && st.st_nlink == 1;
}

static uint16_t destroy_file(const struct os_location *location)
{
	char companion[OS_NAME + 1], temp[64];
	bool has = has_companion(location, companion);
	if (has) {
		for (unsigned i = 0; ; ++i) {
			(void)snprintf(temp, sizeof(temp), "._iigs-delete-%ld-%u", (long)getpid(), i);
			if (os_host_rename_new(location->parent, companion, location->parent, temp) == 0)
				break;
			if (errno != EEXIST || i == 127)
				return os_errno(errno);
		}
	}
	int mode = S_ISDIR(location->stat.st_mode) ? AT_REMOVEDIR : 0;
	uint16_t error = 0;
	if (!os_subject_current(location->parent, location->leaf, &location->stat))
		error = OS_ACCESS;
	else if (unlinkat(location->parent, location->leaf, mode) < 0)
		error = os_errno(errno);
	if (has) {
		if (error)
			(void)os_host_rename_new(location->parent, temp, location->parent, companion);
		else if (unlinkat(location->parent, temp, 0) < 0)
			error = os_errno(errno);
	}
	return error;
}

/* GS/OS Reference, chapter 12, ProDOS FST, SetTimeStamp: a change of a file is one of all the folders that it is in. The call has done its
 * work by now, so a folder that belongs to another user keeps its date and is no error.
 */
void os_stamp_parents(const struct iigs_os *os, const char *path)
{
	char parent[OS_PATH];
	if (os->stamp == OS_STAMP_FILE)
		return;
	strcpy(parent, path);
	size_t length = strlen(parent);
	if (parent[length - 1] == ':')
		parent[length - 1] = 0;
	for (char *end; (end = strrchr(parent, ':')) && end != parent; ) {
		*end = 0;
		struct os_location location;
		if (os_resolve(os, parent, &location))
			break;
		int fd = location.exists ? os_open_subject(&location, O_RDONLY | O_DIRECTORY) : -1;
		if (fd >= 0) {
			(void)futimens(fd, (const struct timespec[2]){{.tv_nsec = UTIME_OMIT}, {.tv_nsec = UTIME_NOW}});
			close(fd);
		}
		close(location.parent);
		if (os->stamp == OS_STAMP_PARENT)
			break;
	}
}

static uint16_t change_path(struct os_call *call, const struct os_location *from,
	struct os_metadata *metadata)
{
	char path[OS_PATH];
	struct os_location to;
	uint16_t error = os_path_arg(call, 2, path);
	if (!error)
		error = os_resolve(call->os, path, &to);
	if (error)
		return error;
	if (from->volume != to.volume || to.root || from->root)
		error = OS_PATH_PAIR;
	else if (to.exists && !os_same_object(&from->stat, &to.stat))
		error = OS_EXISTS;
	else if (to.exists) {
		/* A case-only rename uses the spelling the guest supplied. */
		const char *leaf = strrchr(path, ':') + 1;
		if (leaf[0] && strlen(leaf) <= OS_NAME && strcmp(leaf, from->leaf) != 0) {
			strcpy(to.leaf, leaf);
			to.exists = false;
		}
	}
	if (!error && !to.exists) {
		if (call->os->uppercase)
			os_uppercase(to.leaf);
		error = fresh_name(&to);
		bool data_moved = false;
		char old_name[OS_NAME + 1], new_name[OS_NAME + 1];
		bool has = has_companion(from, old_name);
		if (!error && !os_subject_current(from->parent, from->leaf, &from->stat))
			error = OS_ACCESS;
		if (!error && os_host_rename_new(from->parent, from->leaf, to.parent, to.leaf) < 0)
			error = errno == EINVAL ? OS_PATH_PAIR : os_errno(errno);
		else if (!error)
			data_moved = true;
		if (!error && has) {
			(void)os_sidecar_name(to.leaf, new_name);
			/* Darling's kernel renames it with the file. */
			if (os_host_rename_new(from->parent, old_name, to.parent, new_name) < 0 && errno != ENOENT)
				error = os_errno(errno);
		}
		if (!error) {
			metadata->access |= OS_BACKUP;
			to.stat = from->stat;
			error = os_metadata_write(&to, metadata, NULL);
			if (error && has)
				(void)os_host_rename_new(to.parent, new_name, from->parent, old_name);
		}
		if (error && data_moved)
			(void)os_host_rename_new(to.parent, to.leaf, from->parent, from->leaf);
		if (!error)
			os_stamp_parents(call->os, path);
	}
	close(to.parent);
	return error;
}

uint16_t os_named_file(struct os_call *call)
{
	char path[OS_PATH];
	struct os_location location;
	uint16_t error = os_path_arg(call, 1, path);
	if (!error)
		error = os_resolve(call->os, path, &location);
	if (error)
		return error;
	unsigned op = call->operation;
	call->os->last_device = (uint16_t)location.volume;
	if (op != 6 && call->os->volumes[location.volume - 1].read_only)
		error = OS_PROTECTED;
	else if (op == 1)
		error = create(call, &location);
	else if (!location.exists)
		error = OS_FILE;
	else {
		struct os_metadata metadata;
		error = os_metadata_read(&location, &metadata, NULL);
		if (!error && op == 6)
			error = get_info(call, &location, &metadata);
		else if (!error && location.root)
			error = OS_ACCESS;
		else if (!error && !os_subject_current(location.parent, location.leaf, &location.stat))
			error = OS_ACCESS;
		else if (!error && (op == 2 || op == 4)) {
			if (!(metadata.access & (op == 2 ? OS_DESTROY : OS_RENAME)))
				error = OS_ACCESS;
			else if (os_is_open(call->os, &location.stat))
				error = OS_BUSY;
			else
				error = op == 2 ? destroy_file(&location) : change_path(call, &location, &metadata);
		} else if (!error)
			error = set_info(call, &location, &metadata);
	}
	close(location.parent);
	if (!error && op != 6) {
		os_stamp_parents(call->os, path);
		call->changed_volume = (uint16_t)location.volume;
	}
	return error;
}
