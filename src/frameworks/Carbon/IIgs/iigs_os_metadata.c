// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What ProDOS keeps of a file and the host has no place for. The type and the resource fork are where macOS and the File Manager have
// them, in the extended attributes com.apple.FinderInfo and com.apple.ResourceFork, so that every program that copies a file copies
// them. Whatever does not go there is in an AppleDouble file next to the file, "._name": attributes that the file system does not
// take, an access word other than the usual, a creation date other than the host's, a type of more than 8 or an auxiliary type of
// more than 16 bits, and that a file is an extended one although its resource fork is empty.
//
// AppleDouble: RFC 1740, appendix B, and Apple's "AppleSingle/AppleDouble Formats for Foreign Files", version 2.

#include "iigs_os_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FINDER_INFO "com.apple.FinderInfo"
#define RESOURCE_FORK "com.apple.ResourceFork"
#define FINDER_SIZE 32u

#define DOUBLE_MAGIC 0x00051607u
#define DOUBLE_VERSION 0x00020000u
#define DOUBLE_EPOCH 946684800 /* the year 2000 */
#define DOUBLE_UNKNOWN 0x80000000u
#define DOUBLE_FILLER 8u
#define DOUBLE_HEADER 26u
#define DOUBLE_ENTRY 12u
#define DOUBLE_ENTRIES 64u
#define DATES_SIZE 16u

enum { RESOURCE_ENTRY = 2, DATES_ENTRY = 8, FINDER_ENTRY = 9, PRODOS_ENTRY = 11 };

struct double_entry {
	uint32_t id, offset, size;
};

struct double_file {
	int fd; /* -1 if there is none */
	unsigned count;
	struct stat stat;
	char filler[16];
	struct double_entry entries[DOUBLE_ENTRIES];
};

static uint32_t big_read(const uint8_t *bytes, unsigned size)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < size; ++i)
		value = value << 8 | bytes[i];
	return value;
}

static void big_write(uint8_t *bytes, unsigned size, uint32_t value)
{
	for (unsigned i = size; i > 0; --i) {
		bytes[i - 1] = (uint8_t)value;
		value >>= 8;
	}
}

bool os_sidecar_name(const char *name, char companion[OS_NAME + 1])
{
	size_t length = strlen(name);
	if (length > OS_NAME - 2 || strcmp(name, ".") == 0)
		return false;
	companion[0] = '.';
	companion[1] = '_';
	memcpy(companion + 2, name, length + 1);
	return true;
}

static uint16_t write_all(int fd, const uint8_t *data, size_t size, uint64_t base)
{
	while (size) {
		ssize_t done = pwrite(fd, data, size, (off_t)base);
		if (done <= 0)
			return done == 0 ? OS_IO : os_errno(errno);
		data += (size_t)done;
		size -= (size_t)done;
		base += (uint64_t)done;
	}
	return 0;
}

static bool read_all(int fd, uint8_t *data, size_t size, uint64_t base)
{
	while (size) {
		ssize_t done = pread(fd, data, size, (off_t)base);
		if (done <= 0)
			return false;
		data += (size_t)done;
		size -= (size_t)done;
		base += (uint64_t)done;
	}
	return true;
}

static uint16_t copy(int to, uint64_t to_base, int from, uint64_t from_base, uint32_t size)
{
	uint8_t bytes[16384];
	while (size) {
		uint32_t portion = size < sizeof(bytes) ? size : (uint32_t)sizeof(bytes);
		if (!read_all(from, bytes, portion, from_base))
			return OS_IO;
		uint16_t error = write_all(to, bytes, portion, to_base);
		if (error)
			return error;
		size -= portion;
		from_base += portion;
		to_base += portion;
	}
	return 0;
}

static const struct double_entry *find_entry(const struct double_file *file, uint32_t id)
{
	for (unsigned i = 0; i < file->count; ++i) {
		if (file->entries[i].id == id)
			return &file->entries[i];
	}
	return NULL;
}

static bool double_index(struct double_file *file)
{
	uint8_t header[DOUBLE_HEADER];
	if (file->stat.st_size > UINT32_MAX || !read_all(file->fd, header, sizeof(header), 0) ||
		big_read(header, 4) != DOUBLE_MAGIC || big_read(header + 4, 4) != DOUBLE_VERSION)
		return false;
	memcpy(file->filler, header + DOUBLE_FILLER, sizeof(file->filler));
	unsigned count = big_read(header + 24, 2);
	if (count > DOUBLE_ENTRIES)
		return false;
	unsigned end = DOUBLE_HEADER + count * DOUBLE_ENTRY;
	for (unsigned i = 0; i < count; ++i) {
		uint8_t bytes[DOUBLE_ENTRY];
		if (!read_all(file->fd, bytes, sizeof(bytes), DOUBLE_HEADER + i * DOUBLE_ENTRY))
			return false;
		struct double_entry entry = {big_read(bytes, 4), big_read(bytes + 4, 4), big_read(bytes + 8, 4)};
		if (entry.offset < end || (uint64_t)entry.offset + entry.size > (uint64_t)file->stat.st_size || find_entry(file, entry.id))
			return false;
		for (unsigned j = 0; j < file->count; ++j) {
			const struct double_entry *other = &file->entries[j];
			if (entry.offset < (uint64_t)other->offset + other->size && other->offset < (uint64_t)entry.offset + entry.size)
				return false;
		}
		file->entries[file->count++] = entry;
	}
	return true;
}

static void double_close(struct double_file *file)
{
	if (file->fd >= 0)
		close(file->fd);
	file->fd = -1;
}

static uint16_t double_open(const struct os_location *location, struct double_file *file)
{
	/* The mark by which Darling's kernel knows the AppleDouble files that it renames and removes together with their files. One that
	 * is there keeps what it has. */
	*file = (struct double_file){.fd = -1, .filler = "Darling overflow"};
	char companion[OS_NAME + 1];
	if (!os_sidecar_name(location->leaf, companion))
		return 0;
	file->fd = openat(location->parent, companion, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
	if (file->fd < 0)
		return errno == ENOENT ? 0 : os_errno(errno);
	uint16_t error = 0;
	if (fstat(file->fd, &file->stat) < 0)
		error = os_errno(errno);
	else if (!S_ISREG(file->stat.st_mode) || file->stat.st_nlink != 1)
		error = OS_ACCESS;
	else if (!double_index(file))
		error = OS_FORMAT;
	if (error)
		double_close(file);
	return error;
}

/* An AppleDouble file with an attribute but no resource fork has an empty fork with this text in it where macOS wrote it. */
static bool blank_fork(const struct double_file *file, const struct double_entry *entry)
{
	static const char text[] = "This resource fork intentionally left blank   ";
	uint8_t bytes[sizeof(text)];
	return entry->size == 286 && read_all(file->fd, bytes, sizeof(bytes), entry->offset + 16u) && !memcmp(bytes, text, sizeof(text));
}

static const struct double_entry *resource_entry(const struct double_file *file)
{
	const struct double_entry *entry = find_entry(file, RESOURCE_ENTRY);
	return entry && !blank_fork(file, entry) ? entry : NULL;
}

/* The Finder information of a file: the attribute, or else what the AppleDouble file has. False, and zeroes, if there is none. */
static bool finder_info(int fd, const struct double_file *file, uint8_t info[FINDER_SIZE])
{
	if (fd >= 0 && os_host_attribute(fd, FINDER_INFO, info, FINDER_SIZE) == FINDER_SIZE)
		return true;
	const struct double_entry *entry = find_entry(file, FINDER_ENTRY);
	if (entry && entry->size >= FINDER_SIZE && read_all(file->fd, info, FINDER_SIZE, entry->offset))
		return true;
	memset(info, 0, FINDER_SIZE);
	return false;
}

static time_t decode_date(uint32_t value, time_t fallback)
{
	if (value == DOUBLE_UNKNOWN)
		return fallback;
	int64_t seconds = value & 0x80000000u ? (int64_t)value - (INT64_C(1) << 32) : value;
	return (time_t)(seconds + DOUBLE_EPOCH);
}

static uint32_t encode_date(time_t when)
{
	/* time_t may be as short as the field. */
	int64_t seconds = (int64_t)when - DOUBLE_EPOCH;
	return seconds <= INT32_MIN || seconds > INT32_MAX ? DOUBLE_UNKNOWN : (uint32_t)seconds;
}

/* What a file without an AppleDouble file is said to have */
static struct os_metadata usual(const struct os_location *location)
{
	/* The usual access of a new file (GS/OS Reference, Create). The host keeps no record of ProDOS backups. */
	struct os_metadata metadata = {
		.access = OS_DESTROY | OS_RENAME | OS_BACKUP | OS_WRITE | OS_READ,
		.created = location->stat.st_mtime, .modified = location->stat.st_mtime,
	};
	/* GUESS: where the host does not know when a file was created, it is when it was changed. */
	(void)os_host_birth(location->parent, location->leaf, &metadata.created);
	if (S_ISDIR(location->stat.st_mode))
		metadata.type.type = IIGS_TYPE_DIRECTORY;
	return metadata;
}

/* The whole fork from the attribute, in a file without a name */
static uint16_t attribute_fork(int fd, uint32_t size, struct os_fork *fork)
{
	uint8_t *bytes = malloc(size);
	if (!bytes)
		return OS_MEMORY;
	uint16_t error = os_host_attribute(fd, RESOURCE_FORK, bytes, size) == (ssize_t)size ? 0 : OS_IO;
	int target = error ? -1 : os_host_unnamed();
	if (!error)
		error = target < 0 ? os_errno(errno) : write_all(target, bytes, size, 0);
	free(bytes);
	if (error) {
		if (target >= 0)
			close(target);
		return error;
	}
	*fork = (struct os_fork){.fd = target, .size = size};
	return 0;
}

uint16_t os_metadata_read(const struct os_location *location, struct os_metadata *metadata, struct os_fork *fork)
{
	*metadata = usual(location);
	if (fork)
		*fork = (struct os_fork){.fd = -1};
	struct double_file file;
	uint16_t error = double_open(location, &file);
	if (error)
		return error;
	/* A file that cannot be read has no attributes for us. */
	int fd = os_open_subject(location, O_RDONLY);
	const struct double_entry *prodos = find_entry(&file, PRODOS_ENTRY), *dates = find_entry(&file, DATES_ENTRY);
	uint8_t bytes[IIGS_PRODOS_INFO_SIZE];
	error = OS_FORMAT;
	if (dates) {
		/* The date of the last change is the host's, which every program that writes to the file keeps. */
		if (dates->size != DATES_SIZE || !read_all(file.fd, bytes, 4, dates->offset))
			goto out;
		metadata->created = decode_date(big_read(bytes, 4), metadata->created);
	}
	if (prodos) {
		if (prodos->size != sizeof(bytes) || !read_all(file.fd, bytes, sizeof(bytes), prodos->offset))
			goto out;
		metadata->access = (uint16_t)big_read(bytes, 2);
	}
	if (prodos || !S_ISDIR(location->stat.st_mode)) {
		uint8_t finder[FINDER_SIZE];
		bool known = finder_info(fd, &file, finder);
		(void)iigs_file_type(location->leaf, prodos ? bytes : NULL, known ? finder : NULL, &metadata->type);
	}
	error = 0;
	if (S_ISDIR(location->stat.st_mode))
		goto out;
	ssize_t size = fd >= 0 ? os_host_attribute(fd, RESOURCE_FORK, NULL, 0) : -1;
	const struct double_entry *resource = resource_entry(&file);
	if (size > 0) {
		metadata->resource = true;
		metadata->resource_eof = (uint32_t)size;
		if ((uint64_t)size > OS_MAX_FILE)
			error = OS_RANGE;
		else if (fork)
			error = attribute_fork(fd, (uint32_t)size, fork);
	} else if (resource) {
		metadata->resource = true;
		metadata->resource_eof = resource->size;
		if (fork) {
			*fork = (struct os_fork){.fd = file.fd, .base = resource->offset, .size = resource->size};
			file.fd = -1;
		}
	}
out:
	if (fd >= 0)
		close(fd);
	double_close(&file);
	return error;
}

/* An entry of the AppleDouble file to write: bytes, or a piece of a file */
struct piece {
	uint32_t id, size;
	const uint8_t *bytes;
	int fd;
	uint32_t base;
};

static uint16_t write_pieces(int fd, const char filler[16], const struct piece *pieces, unsigned count)
{
	uint8_t header[DOUBLE_HEADER + (DOUBLE_ENTRIES + 4) * DOUBLE_ENTRY] = {0};
	unsigned header_size = DOUBLE_HEADER + count * DOUBLE_ENTRY;
	big_write(header, 4, DOUBLE_MAGIC);
	big_write(header + 4, 4, DOUBLE_VERSION);
	memcpy(header + DOUBLE_FILLER, filler, 16);
	big_write(header + 24, 2, count);
	uint64_t offset = header_size;
	uint16_t error = 0;
	for (unsigned i = 0; !error && i < count; ++i) {
		const struct piece *piece = &pieces[i];
		uint8_t *entry = header + DOUBLE_HEADER + i * DOUBLE_ENTRY;
		if (offset + piece->size > UINT32_MAX)
			return OS_RANGE;
		big_write(entry, 4, piece->id);
		big_write(entry + 4, 4, (uint32_t)offset);
		big_write(entry + 8, 4, piece->size);
		error = piece->bytes ? write_all(fd, piece->bytes, piece->size, offset) :
			copy(fd, offset, piece->fd, piece->base, piece->size);
		offset += piece->size;
	}
	return error ? error : write_all(fd, header, header_size, 0);
}

/* Put a new AppleDouble file in the place of the old one, so that nobody sees half of one. */
static uint16_t replace_double(const struct os_location *location, const struct double_file *old,
	const struct piece *pieces, unsigned count)
{
	char companion[OS_NAME + 1], temporary[64];
	if (!os_sidecar_name(location->leaf, companion))
		return OS_SYNTAX;
	int fd = -1;
	for (unsigned i = 0; fd < 0 && i < 128; ++i) {
		(void)snprintf(temporary, sizeof(temporary), "._iigs-%ld-%u", (long)getpid(), i);
		fd = openat(location->parent, temporary, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL | O_NOFOLLOW,
			location->stat.st_mode & 0666);
		if (fd < 0 && errno != EEXIST)
			break;
	}
	if (fd < 0)
		return os_errno(errno);
	uint16_t error = write_pieces(fd, old->filler, pieces, count);
	if (close(fd) < 0 && !error)
		error = os_errno(errno);
	if (!error && old->fd >= 0) {
		struct stat st;
		if (fstatat(location->parent, companion, &st, AT_SYMLINK_NOFOLLOW) < 0 || st.st_dev != old->stat.st_dev ||
			st.st_ino != old->stat.st_ino || st.st_nlink != 1)
			error = OS_ACCESS;
	}
	if (!error && (old->fd < 0 ? os_host_rename_new(location->parent, temporary, location->parent, companion) :
		renameat(location->parent, temporary, location->parent, companion)) < 0)
		error = os_errno(errno);
	if (error)
		(void)unlinkat(location->parent, temporary, 0);
	return error;
}

/* True if the fork is now in the attribute. False if it has to go to the AppleDouble file; the attribute is then gone, or else that
 * is the error.
 */
static bool set_attribute_fork(int fd, const struct os_fork *fork, uint16_t *error)
{
	*error = 0;
	if (fd < 0)
		return false;
	uint8_t *bytes = fork->size ? malloc(fork->size) : NULL;
	bool done = false;
	if (fork->size && !bytes)
		*error = OS_MEMORY;
	else if (fork->size && !read_all(fork->fd, bytes, fork->size, fork->base))
		*error = OS_IO;
	else
		done = fork->size && os_host_set_attribute(fd, RESOURCE_FORK, bytes, fork->size) == 0;
	free(bytes);
	if (!*error && !done && os_host_remove_attribute(fd, RESOURCE_FORK) < 0)
		*error = os_errno(errno);
	return done;
}

uint16_t os_metadata_write(const struct os_location *location, const struct os_metadata *metadata, const struct os_fork *fork)
{
	bool directory = S_ISDIR(location->stat.st_mode);
	/* On Darwin the system may keep attributes in the same AppleDouble file, so they come before it is opened. */
	int fd = os_open_subject(location, O_RDONLY);
	uint16_t error = 0;
	bool fork_apart = fork && !set_attribute_fork(fd, fork, &error);
	struct double_file old = {.fd = -1};
	if (!error)
		error = double_open(location, &old);
	uint8_t finder[FINDER_SIZE];
	bool known = !error && finder_info(fd, &old, finder), finder_apart = false;
	const struct double_entry *entry = find_entry(&old, PRODOS_ENTRY);
	uint8_t prodos[IIGS_PRODOS_INFO_SIZE];
	if (!error && entry && (entry->size != sizeof(prodos) || !read_all(old.fd, prodos, sizeof(prodos), entry->offset)))
		error = OS_FORMAT;
	/* A type that is not new leaves the Finder information as it is, whoever has made it; a type that nothing says yet is written. */
	struct iigs_file_type type;
	if (!error && !directory && (iigs_file_type(location->leaf, entry ? prodos : NULL, known ? finder : NULL, &type) < IIGS_TYPE_FINDER ||
		type.type != metadata->type.type || type.aux != metadata->type.aux) && iigs_file_type_to_finder(&metadata->type, finder)) {
		finder_apart = fd < 0 || os_host_set_attribute(fd, FINDER_INFO, finder, sizeof(finder)) < 0;
		known = true;
		/* The system may just have written it. */
		double_close(&old);
		error = double_open(location, &old);
	}
	if (!error && metadata->modified != location->stat.st_mtime) {
		struct timespec times[2] = {{.tv_nsec = UTIME_OMIT}, {.tv_sec = metadata->modified}};
		if (utimensat(location->parent, location->leaf, times, AT_SYMLINK_NOFOLLOW) < 0)
			error = os_errno(errno);
	}
	if (fd >= 0)
		close(fd);
	if (error)
		goto out;

	/* What a reader would find without the AppleDouble entries of ProDOS */
	struct os_location now = *location;
	now.stat.st_mtime = metadata->modified;
	struct os_metadata found = usual(&now);
	if (!directory)
		(void)iigs_file_type(location->leaf, NULL, known ? finder : NULL, &found.type);
	bool more = metadata->access != found.access || metadata->created != found.created ||
		metadata->type.type != found.type.type || metadata->type.aux != found.type.aux;
	if (!more && !fork_apart && !finder_apart && !find_entry(&old, PRODOS_ENTRY) && !find_entry(&old, DATES_ENTRY))
		goto out;

	uint8_t dates[DATES_SIZE];
	big_write(prodos, 2, metadata->access);
	big_write(prodos + 2, 2, metadata->type.type);
	big_write(prodos + 4, 4, metadata->type.aux);
	big_write(dates, 4, encode_date(metadata->created));
	big_write(dates + 4, 4, encode_date(metadata->modified));
	big_write(dates + 8, 4, DOUBLE_UNKNOWN);
	big_write(dates + 12, 4, DOUBLE_UNKNOWN);
	entry = find_entry(&old, DATES_ENTRY);
	if (entry && (entry->size != DATES_SIZE || !read_all(old.fd, dates + 8, 8, entry->offset + 8u))) {
		error = OS_FORMAT;
		goto out;
	}
	/* The Finder information first and the resource fork last, as macOS has them */
	struct piece pieces[DOUBLE_ENTRIES + 4];
	unsigned count = 0;
	entry = find_entry(&old, FINDER_ENTRY);
	if (entry && entry->size > FINDER_SIZE) {
		/* macOS keeps the other attributes behind the Finder information, in a layout with two entries only: with one more they
		 * would be lost. */
		uint8_t attributes[70];
		if (entry->size >= sizeof(attributes) && (!read_all(old.fd, attributes, sizeof(attributes), entry->offset) ||
			big_read(attributes + 68, 2))) {
			error = OS_FORMAT;
			goto out;
		}
	}
	if (entry || finder_apart)
		pieces[count++] = (struct piece){.id = FINDER_ENTRY, .size = FINDER_SIZE, .bytes = finder};
	pieces[count++] = (struct piece){.id = PRODOS_ENTRY, .size = sizeof(prodos), .bytes = prodos};
	pieces[count++] = (struct piece){.id = DATES_ENTRY, .size = sizeof(dates), .bytes = dates};
	for (unsigned i = 0; i < old.count; ++i) {
		uint32_t id = old.entries[i].id;
		if (id != RESOURCE_ENTRY && id != DATES_ENTRY && id != FINDER_ENTRY && id != PRODOS_ENTRY)
			pieces[count++] = (struct piece){.id = id, .size = old.entries[i].size, .fd = old.fd, .base = old.entries[i].offset};
	}
	entry = resource_entry(&old);
	if (fork_apart)
		pieces[count++] = (struct piece){.id = RESOURCE_ENTRY, .size = fork->size, .fd = fork->fd, .base = fork->base};
	else if (entry)
		pieces[count++] = (struct piece){.id = RESOURCE_ENTRY, .size = entry->size, .fd = old.fd, .base = entry->offset};
	error = replace_double(location, &old, pieces, count);
out:
	double_close(&old);
	return error;
}
