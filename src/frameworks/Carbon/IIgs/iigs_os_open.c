// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The operating system calls that work with open files. What a program writes to the data of a file goes to the host at once. A resource
// fork that it writes to is a file of our own until Flush or Close, because an extended attribute is written as a whole.

#define _GNU_SOURCE
#include "iigs_os_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct os_file *reference(struct iigs_os *os, uint32_t number)
{
	return number && number <= OS_FILES && os->files[number - 1].path ? &os->files[number - 1] : NULL;
}

/* Another program of the host may have put something else in the place of the file. */
static bool current(const struct os_file *file)
{
	return os_subject_current(file->parent, file->leaf, &file->identity) && (file->resource || os_identity(file->fd, &file->identity));
}

bool os_is_open(const struct iigs_os *os, const struct stat *identity)
{
	for (unsigned i = 0; i < OS_FILES; ++i) {
		if (os->files[i].path && os_same_object(identity, &os->files[i].identity))
			return true;
	}
	return false;
}

static bool can_share(const struct iigs_os *os, const struct os_file *wanted)
{
	for (unsigned i = 0; i < OS_FILES; ++i) {
		const struct os_file *file = &os->files[i];
		if (!file->path || file->resource != wanted->resource || !os_same_object(&file->identity, &wanted->identity))
			continue;
		if (wanted->exclusive || file->exclusive || ((wanted->access & OS_WRITE) && file->deny_write) ||
			(wanted->deny_write && (file->access & OS_WRITE)))
			return false;
	}
	return true;
}

/* Open the file for what the program asks for, or for the most that it can have (GS/OS Reference, table 4-1, and appendix A, OPEN). */
static uint16_t open_access(const struct os_call *call, const struct os_location *location, unsigned access, struct os_file *file)
{
	static const uint16_t usual[] = {OS_READ | OS_WRITE, OS_READ, OS_WRITE};
	uint16_t requested = (uint16_t)(call->standard ? os_arg(call, 3) : 0);
	bool read_only = call->os->volumes[location->volume - 1].read_only;
	if (requested > (OS_READ | OS_WRITE))
		return OS_PARAM;
	access &= read_only || file->directory ? OS_READ : OS_READ | OS_WRITE;
	if ((requested & access) != requested)
		return read_only && (requested & OS_WRITE) ? OS_PROTECTED : OS_ACCESS;
	uint16_t error = OS_ACCESS;
	for (unsigned i = 0; i < (requested ? 1 : 3); ++i) {
		file->access = requested ? requested : usual[i];
		if ((file->access & access) != file->access)
			continue;
		file->exclusive = requested ? (requested & OS_WRITE) != 0 : call->standard;
		file->deny_write = call->standard || (file->access & OS_WRITE);
		if (!can_share(call->os, file)) {
			if (requested)
				return OS_BUSY;
			continue;
		}
		int flags = file->access == OS_READ ? O_RDONLY : file->access == OS_WRITE ? O_WRONLY : O_RDWR;
		int fd = os_open_subject(location, flags | (file->directory ? O_DIRECTORY : 0));
		if (fd < 0) {
			error = os_errno(errno);
			continue;
		}
		if (file->resource)
			close(fd); /* The file only had to allow it. */
		else
			file->fd = fd;
		return 0;
	}
	return error;
}

static uint16_t open_directory(struct os_file *file)
{
	int fd = openat(file->fd, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd >= 0 && (file->entries = fdopendir(fd)))
		return 0;
	uint16_t error = os_errno(errno);
	if (fd >= 0)
		close(fd);
	return error;
}

static void release(struct os_file *file)
{
	if (file->entries)
		closedir(file->entries);
	if (file->fd >= 0)
		close(file->fd);
	close(file->parent);
	free(file->path);
	*file = (struct os_file){0};
}

static uint16_t open_file(struct os_call *call)
{
	struct iigs_os *os = call->os;
	/* GUESS: the GS/OS Reference wants 0 in the third field of the ProDOS 16 call, but in the ProDOS 16 Reference it is a result, and
	   programs from that time leave anything in it. */
	uint32_t fork_number = call->standard ? os_arg(call, 4) : 0;
	if (fork_number > 1)
		return OS_PARAM;
	unsigned slot = 0;
	while (slot < OS_FILES && os->files[slot].path)
		++slot;
	char input[OS_PATH], path[OS_PATH];
	struct os_location location;
	struct os_metadata metadata;
	struct os_fork fork = {.fd = -1};
	uint16_t error = os_string(call, os_arg(call, 2), input);
	if (!error)
		error = os_expand(os, input, 0, true, path);
	if (!error)
		error = os_resolve(os, path, &location);
	if (error)
		return error;
	os->last_device = (uint16_t)location.volume;
	struct os_file file = {
		.fd = -1, .parent = location.parent, .identity = location.stat, .volume = (uint16_t)location.volume, .resource = fork_number != 0,
		.directory = location.exists && S_ISDIR(location.stat.st_mode), .level = os->level, .internal_level = os->internal_level,
	};
	strcpy(file.leaf, location.leaf);
	error = !location.exists ? OS_FILE : slot == OS_FILES ? OS_MEMORY : os_metadata_read(&location, &metadata, file.resource ? &fork : NULL);
	if (file.resource) {
		file.fd = fork.fd;
		file.base = fork.base;
		file.size = fork.size;
	}
	if (!error && file.resource && !metadata.resource)
		error = OS_NO_FORK;
	if (!error)
		error = open_access(call, &location, metadata.access, &file);
	if (!error && file.directory)
		error = open_directory(&file);
	if (!error && call->standard)
		error = os_options(call, 11);
	if (!error && !(file.path = strdup(path)))
		error = OS_MEMORY;
	if (error) {
		release(&file);
		return error;
	}
	unsigned prefix = os_prefix_only(input);
	if (prefix >= 10 && prefix <= 12) {
		file.standard = (uint16_t)prefix;
		os->standard[prefix - 10] = (uint16_t)(slot + 1);
	}
	os->files[slot] = file;
	os_put(call, 1, slot + 1);
	if (call->standard) {
		os_put(call, 5, metadata.access);
		os_put(call, 6, metadata.type.type);
		os_put(call, 7, metadata.type.aux);
		os_put(call, 8, os_storage(&location.stat, &metadata));
		os_dates(call, 9, metadata.created, false);
		os_dates(call, 10, metadata.modified, false);
		os_put(call, 12, os_size(location.stat.st_size));
		os_put(call, 13, os_size(location.stat.st_blocks));
		os_put(call, 14, metadata.resource_eof);
		os_put(call, 15, os_blocks(metadata.resource_eof));
	}
	return 0;
}

static struct os_location place(const struct os_file *file)
{
	struct os_location location = {.parent = file->parent, .volume = file->volume, .stat = file->identity, .exists = true};
	strcpy(location.leaf, file->leaf);
	return location;
}

/* Give the file of the host what it does not have yet: its resource fork, and the mark that it has changed since the last backup. */
static uint16_t write_out(const struct iigs_os *os, struct os_file *file)
{
	if (!file->dirty)
		return 0;
	struct os_location location = place(file);
	struct os_metadata metadata;
	if (!current(file) || fstatat(location.parent, location.leaf, &location.stat, AT_SYMLINK_NOFOLLOW) < 0)
		return OS_ACCESS;
	uint16_t error = os_metadata_read(&location, &metadata, NULL);
	bool marked = (metadata.access & OS_BACKUP) != 0;
	metadata.access |= OS_BACKUP;
	if (!error && file->resource) {
		metadata.resource = true;
		metadata.modified = file->changed;
		error = os_metadata_write(&location, &metadata, &(struct os_fork){.fd = file->fd, .base = file->base, .size = file->size});
	} else if (!error && !marked) {
		error = os_metadata_write(&location, &metadata, NULL);
	}
	if (!error) {
		file->dirty = false;
		os_stamp_parents(os, file->path);
	}
	return error;
}

struct os_file *os_open_fork(struct iigs_os *os, uint16_t number)
{
	struct os_file *file = reference(os, number);
	return file && file->resource && current(file) ? file : NULL;
}

uint16_t os_replace_fork(const struct iigs_os *os, struct os_file *file, int fd, uint32_t size)
{
	struct os_file old = *file;
	file->fd = fd;
	file->base = file->mark = 0;
	file->size = size;
	file->owned = file->dirty = true;
	file->changed = time(NULL);
	uint16_t error = write_out(os, file);
	if (error)
		*file = old;
	else
		close(old.fd);
	return error;
}

static uint16_t to_disk(int fd)
{
	/* Not every file system can do it for a folder. */
	return fsync(fd) == 0 || errno == EINVAL ? 0 : os_errno(errno);
}

/* After Flush the file must survive a power failure. */
static uint16_t flush_file(const struct iigs_os *os, struct os_file *file, bool data_only)
{
	uint16_t error = write_out(os, file);
	if (error || !(file->access & OS_WRITE))
		return error;
	struct os_location location = place(file);
	char companion[OS_NAME + 1];
	int fd = file->resource ? os_open_subject(&location, O_RDONLY) : -1;
	int apart = os_sidecar_name(file->leaf, companion) ?
		openat(file->parent, companion, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC) : -1;
	if (!file->resource)
		error = to_disk(file->fd);
	else if (fd >= 0)
		error = to_disk(fd);
	if (!error && apart >= 0)
		error = to_disk(apart);
	if (!error && !data_only)
		error = to_disk(file->parent);
	if (fd >= 0)
		close(fd);
	if (apart >= 0)
		close(apart);
	return error;
}

/* The file is closed even if the host cannot take what is left to write. */
static uint16_t close_file(struct iigs_os *os, struct os_file *file)
{
	uint16_t error = write_out(os, file);
	if (file->standard && os->standard[file->standard - 10] == file - os->files + 1)
		os->standard[file->standard - 10] = 0;
	release(file);
	return error;
}

void os_close_all(struct iigs_os *os)
{
	for (unsigned i = 0; i < OS_FILES; ++i) {
		if (os->files[i].path)
			(void)close_file(os, &os->files[i]);
	}
	os->session = false;
}

static uint16_t close_or_flush(struct os_call *call)
{
	struct iigs_os *os = call->os;
	uint32_t number = os_arg(call, 1);
	/* GS/OS Technical Note 13, Flush: with $8000, what belongs to the file system may wait. */
	uint32_t kind = call->operation == 0x15 ? os_arg(call, 2) : 0;
	if (kind && kind != 0x8000)
		return OS_PARAM;
	if (number && !reference(os, number))
		return OS_REF;
	uint16_t first = 0;
	for (unsigned i = number ? number - 1 : 0; i < (number ? number : OS_FILES); ++i) {
		struct os_file *file = &os->files[i];
		/* Technical Note 13 again: a file that was opened at an internal level is safe from a program that knows nothing of it. */
		if (!file->path || (!number && (file->level < os->level || (file->internal_level && !os->internal_level))))
			continue;
		uint16_t error = call->operation == 0x14 ? close_file(os, file) : flush_file(os, file, kind != 0);
		if (!first)
			first = error;
	}
	return first;
}

static uint16_t newline(const struct os_call *call, struct os_file *file)
{
	uint32_t mask = os_arg(call, 2);
	uint8_t bytes[256];
	uint32_t count = 1;
	if (mask && call->standard) {
		count = os_arg(call, 3);
		if (!count || count > sizeof(bytes) || !iigs_guest_read(call->inv->memory, os_pointer(os_arg(call, 4)), bytes, count))
			return OS_PARAM;
	} else {
		bytes[0] = (uint8_t)os_arg(call, 3);
	}
	memset(file->terminators, 0, sizeof(file->terminators));
	for (uint32_t i = 0; mask && i < count; ++i)
		file->terminators[bytes[i]] = true;
	file->newline = mask != 0;
	file->mask = (uint8_t)mask;
	return 0;
}

static uint16_t file_size(const struct os_file *file, uint32_t *size)
{
	struct stat st;
	*size = file->size;
	if (file->resource)
		return 0;
	if (fstat(file->fd, &st) < 0)
		return os_errno(errno);
	*size = os_size(st.st_size);
	return 0;
}

static uint16_t read_file(struct os_call *call, struct os_file *file)
{
	struct iigs_memory *memory = call->inv->memory;
	uint32_t address = os_pointer(os_arg(call, 2)), count = os_arg(call, 3), eof, done = 0;
	os_put(call, 4, 0);
	if (file->directory || !(file->access & OS_READ))
		return OS_ACCESS;
	uint16_t error = file_size(file, &eof);
	if (error)
		return error;
	if (count > OS_MAX_FILE)
		return OS_PARAM;
	if (!count)
		return 0;
	/* A program may ask for much more than the file has, to get all of it: only what is there needs room in memory. */
	uint32_t left = file->mark < eof ? eof - file->mark : 0;
	if (count > left)
		count = left;
	if (count && !iigs_guest_range(memory, address, count, true))
		return OS_PARAM;
	for (bool found = false; done < count && !found; ) {
		uint8_t bytes[16384];
		uint32_t portion = count - done < sizeof(bytes) ? count - done : sizeof(bytes);
		ssize_t amount = pread(file->fd, bytes, portion, (off_t)file->base + file->mark);
		if (amount < 0)
			error = os_errno(errno);
		if (amount <= 0)
			break;
		for (ssize_t i = 0; file->newline && i < amount && !found; ++i) {
			if (file->terminators[bytes[i] & file->mask]) {
				amount = i + 1;
				found = true;
			}
		}
		iigs_guest_write(memory, address + done, bytes, (uint32_t)amount);
		done += (uint32_t)amount;
		file->mark += (uint32_t)amount;
	}
	os_put(call, 4, done);
	/* GUESS: a read that gets some of the bytes succeeds; one that gets none, because the mark is at the end, says so. */
	return !error && !done ? OS_EOF : error;
}

/* A resource fork that is to change gets a file of its own. */
static uint16_t own_fork(struct os_file *file)
{
	if (!file->resource || file->owned)
		return 0;
	int fd = os_host_unnamed();
	uint16_t error = fd < 0 ? os_errno(errno) : os_copy(fd, 0, file->fd, file->base, file->size);
	if (error) {
		if (fd >= 0)
			close(fd);
		return error;
	}
	close(file->fd);
	file->fd = fd;
	file->base = 0;
	file->owned = true;
	return 0;
}

static void changed(struct os_call *call, struct os_file *file)
{
	file->dirty = true;
	file->changed = time(NULL);
	call->changed_volume = file->volume;
}

static uint16_t write_file(struct os_call *call, struct os_file *file)
{
	struct iigs_memory *memory = call->inv->memory;
	uint32_t address = os_pointer(os_arg(call, 2)), count = os_arg(call, 3), done = 0;
	os_put(call, 4, 0);
	if (file->directory || !(file->access & OS_WRITE))
		return OS_ACCESS;
	if (count > OS_MAX_FILE || (count && !iigs_guest_range(memory, address, count, false)))
		return OS_PARAM;
	if (count > OS_MAX_FILE - file->mark)
		return OS_RANGE;
	uint16_t error = count ? own_fork(file) : 0;
	while (!error && done < count) {
		uint8_t bytes[16384];
		uint32_t portion = count - done < sizeof(bytes) ? count - done : sizeof(bytes);
		iigs_guest_read(memory, address + done, bytes, portion);
		ssize_t amount = pwrite(file->fd, bytes, portion, (off_t)file->mark);
		if (amount <= 0) {
			error = amount < 0 ? os_errno(errno) : OS_IO;
			break;
		}
		done += (uint32_t)amount;
		file->mark += (uint32_t)amount;
	}
	os_put(call, 4, done);
	if (done) {
		if (file->resource && file->mark > file->size)
			file->size = file->mark;
		changed(call, file);
	}
	return error;
}

/* GetMark, SetMark, GetEOF and SetEOF */
static uint16_t position(struct os_call *call, struct os_file *file)
{
	uint32_t eof;
	if (file->directory)
		return OS_STORAGE;
	uint16_t error = file_size(file, &eof);
	if (error)
		return error;
	bool mark = call->operation < 0x18;
	if (call->operation & 1) {
		os_put(call, 2, mark ? file->mark : eof);
		return 0;
	}
	int64_t displacement = os_arg(call, call->standard ? 3u : 2u), value;
	switch (call->standard ? os_arg(call, 2) : 0) {
	case 0: value = displacement; break;
	case 1: value = eof - displacement; break;
	case 2: value = file->mark + displacement; break;
	case 3: value = file->mark - displacement; break;
	default: return OS_PARAM;
	}
	if (mark) {
		if (value < 0 || value > eof)
			return OS_RANGE;
		file->mark = (uint32_t)value;
		return 0;
	}
	if (!(file->access & OS_WRITE))
		return OS_ACCESS;
	/* GS/OS Reference, chapter 4, Setting and reading the EOF and mark: the end is never before the mark. */
	if (value < file->mark || value > OS_MAX_FILE)
		return OS_RANGE;
	if (value == eof)
		return 0;
	error = own_fork(file);
	if (!error && ftruncate(file->fd, (off_t)value) < 0)
		error = os_errno(errno);
	if (error)
		return error;
	if (file->resource)
		file->size = (uint32_t)value;
	changed(call, file);
	return 0;
}

static uint16_t level(struct os_call *call)
{
	struct iigs_os *os = call->os;
	/* GS/OS Technical Note 13: with a second field of 0, levels from $80 are internal ones. It does not say what else could be there. */
	if (os_arg(call, 2))
		return OS_LEVEL;
	if (call->operation == 0x1b) {
		os_put(call, 1, os->level);
		return 0;
	}
	uint32_t value = os_arg(call, 1);
	if (value > 0xff)
		return OS_LEVEL;
	os->level = (uint8_t)value;
	os->internal_level = call->count == 2 && value >= 0x80;
	return 0;
}

uint16_t os_open_file(struct os_call *call)
{
	switch (call->operation) {
	case 0x10: return open_file(call);
	case 0x14: case 0x15: return close_or_flush(call);
	case 0x1a: case 0x1b: return level(call);
	}
	struct os_file *file = reference(call->os, os_arg(call, 1));
	if (!file)
		return OS_REF;
	if (!current(file))
		return OS_ACCESS;
	call->os->last_device = file->volume;
	switch (call->operation) {
	case 0x11: return newline(call, file);
	case 0x12: return read_file(call, file);
	case 0x13: return write_file(call, file);
	default: return position(call, file);
	}
}

/* The next file or folder that the guest sees; false, with an error or 0, if there is none */
static bool next_entry(struct os_file *file, struct os_location *location, char visible[OS_NAME + 1], uint16_t *error)
{
	*error = 0;
	for (;;) {
		errno = 0;
		const struct dirent *entry = readdir(file->entries);
		if (!entry) {
			*error = errno ? os_errno(errno) : 0;
			return false;
		}
		*location = (struct os_location){.parent = file->fd, .volume = file->volume, .exists = true};
		if (!os_visible(entry->d_name, visible) || fstatat(file->fd, entry->d_name, &location->stat, AT_SYMLINK_NOFOLLOW) < 0 ||
			(!S_ISDIR(location->stat.st_mode) && (!S_ISREG(location->stat.st_mode) || location->stat.st_nlink != 1)))
			continue;
		strcpy(location->leaf, entry->d_name);
		++file->entries_read;
		return true;
	}
}

uint16_t os_directory_entry(struct os_call *call)
{
	struct os_file *file = reference(call->os, os_arg(call, 1));
	if (!file)
		return OS_REF;
	if (!file->directory)
		return OS_STORAGE;
	if (!current(file))
		return OS_ACCESS;
	call->os->last_device = file->volume;
	uint32_t base = os_arg(call, 3), displacement = os_arg(call, 4);
	if (base > 2)
		return OS_PARAM;
	int64_t index = base == 0 ? (int64_t)displacement : base == 1 ? (int64_t)file->entry + displacement : (int64_t)file->entry - displacement;
	bool count = base == 0 && displacement == 0;
	if (!count && (index <= 0 || index > UINT16_MAX))
		return OS_END_DIR;
	/* The usual step to the next entry goes on where the last call was, so a program can delete the files that it finds. */
	if (count || index <= file->entries_read) {
		rewinddir(file->entries);
		file->entries_read = 0;
	}
	struct os_location location;
	char visible[OS_NAME + 1];
	uint16_t error = 0;
	while ((count || file->entries_read < index) && next_entry(file, &location, visible, &error))
		;
	if (error || (!count && file->entries_read != index))
		return error ? error : OS_END_DIR;
	if (count) {
		if (file->entries_read > UINT16_MAX)
			return OS_RANGE;
		os_put(call, 6, file->entries_read);
		file->entry = 0;
		return 0;
	}
	struct os_metadata metadata;
	error = os_metadata_read(&location, &metadata, NULL);
	if (error)
		return error;
	if (call->os->uppercase)
		os_uppercase(visible);
	error = os_entry_string(call, os_arg(call, 5), visible);
	if (error && error != OS_BUFFER)
		return error;
	file->entry = (uint32_t)index;
	os_put(call, 2, metadata.resource ? 0x8000u : 0);
	os_put(call, 6, file->entry);
	os_put(call, 7, metadata.type.type);
	os_put(call, 8, os_size(location.stat.st_size));
	os_put(call, 9, os_size(location.stat.st_blocks));
	os_dates(call, 10, metadata.created, false);
	os_dates(call, 11, metadata.modified, false);
	os_put(call, 12, metadata.access);
	os_put(call, 13, metadata.type.aux);
	os_put(call, 14, OS_PRODOS);
	os_put(call, 16, metadata.resource_eof);
	os_put(call, 17, os_blocks(metadata.resource_eof));
	uint16_t options = os_options(call, 15);
	return error ? error : options;
}

/* GetStdRefNum, GetRefNum and GetRefInfo */
uint16_t os_reference(struct os_call *call)
{
	struct iigs_os *os = call->os;
	if (call->operation == 0x37) {
		uint32_t prefix = os_arg(call, 1);
		if (prefix < 10 || prefix > 12 || !os->standard[prefix - 10])
			return OS_UNAVAILABLE;
		os_put(call, 2, os->standard[prefix - 10]);
		return 0;
	}
	if (call->operation == 0x39) {
		const struct os_file *file = reference(os, os_arg(call, 1));
		if (!file)
			return OS_REF;
		os_put(call, 2, file->access);
		return call->count == 3 ? os_result_string(call, os_arg(call, 3), file->path) : 0;
	}
	char input[OS_PATH], path[OS_PATH];
	uint16_t error = os_string(call, os_arg(call, 1), input);
	if (!error)
		error = os_expand(os, input, 0, false, path);
	if (error)
		return error;
	if (path[0] != ':')
		return OS_SYNTAX;
	uint32_t fork = os_arg(call, 4), sensitive = os_arg(call, 5), wanted = call->count == 6 ? os_arg(call, 6) : 1, count = 0;
	if (fork > 1 || sensitive > 1)
		return OS_PARAM;
	for (unsigned i = 0; i < OS_FILES; ++i) {
		const struct os_file *file = &os->files[i];
		if (!file->path || file->resource != (fork == 1) || !(sensitive ? strcmp(file->path, path) == 0 : os_equal(file->path, path)))
			continue;
		if (++count == wanted) {
			os_put(call, 2, i + 1);
			os_put(call, 3, file->access);
			return 0;
		}
	}
	if (wanted)
		return OS_UNAVAILABLE;
	os_put(call, 2, count);
	return 0;
}

/* BeginSession, EndSession, SessionStatus and ResetCache. The cache is that of the host, and writes to the disk always wait in it. */
uint16_t os_session(struct os_call *call)
{
	if (call->operation == 0x1f)
		os_put(call, 1, call->os->session);
	else
		call->os->session = call->operation == 0x1d;
	return 0;
}
