/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "archive_stream.h"
#include "header.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DIRECTORY_OPEN_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
#define STAGED_FILE "entry"

struct entry_attributes {
	mode_t mode;
	bool has_mtime;
	struct timespec mtime;
};

struct directory_entry {
	struct directory_entry *next;
	struct entry_attributes attributes;
	dev_t device;
	ino_t inode;
	char path[];
};

struct extract_stream {
	struct AAArchiveStream_impl base;
	AAFlagSet flags;
	int root;
	int staging;
	int file;
	int parent;
	char staging_name[sizeof(".darling-aa-") + 32];
	char *leaf;
	struct directory_entry *directories;
	struct entry_attributes attributes;
	uint64_t remaining;
	bool staged_file_exists;
};

static int open_parent(struct extract_stream *stream, char *path, char **leaf)
{
	if (!*path || *path == '/') {
		errno = EINVAL;
		return -1;
	}

	int parent = openat(stream->root, ".", DIRECTORY_OPEN_FLAGS);
	if (parent < 0)
		return -1;
	for (char *component = path; ; ) {
		char *slash = strchr(component, '/');
		size_t length = slash ? (size_t)(slash - component) : strlen(component);
		if (length == 0 || (length == 1 && component[0] == '.')
		    || (length == 2 && memcmp(component, "..", 2) == 0)
		    || (component == path && stream->staging_name[0]
		    && length == strlen(stream->staging_name)
		    && memcmp(component, stream->staging_name, length) == 0)) {
			close(parent);
			errno = EINVAL;
			return -1;
		}
		if (!slash) {
			*leaf = component;
			return parent;
		}

		*slash = '\0';
		int next = openat(parent, component, DIRECTORY_OPEN_FLAGS);
		int error = errno;
		*slash = '/';
		close(parent);
		if (next < 0) {
			errno = error;
			return -1;
		}
		parent = next;
		component = slash + 1;
	}
}

static int read_entry_attributes(AAHeader header, bool directory, struct entry_attributes *attributes,
    uint64_t *size)
{
	static const AAFieldKey unsupported[] = {
		{ .skey = "LNK" }, { .skey = "HLC" }, { .skey = "CLC" }, { .skey = "SLC" },
	};
	for (size_t i = 0; i < sizeof(unsupported) / sizeof(unsupported[0]); ++i) {
		if (AAHeaderGetKeyIndex(header, unsupported[i]) >= 0) {
			errno = ENOTSUP;
			return -1;
		}
	}
	bool has_data = false;
	for (uint32_t i = 0; i < header->data->field_count; ++i) {
		const struct aa_field *field = &header->data->fields[i];
		if (field->type != AA_FIELD_TYPE_BLOB)
			continue;
		if (directory || has_data || field->key.ikey != AA_FIELD_DAT.ikey) {
			errno = ENOTSUP;
			return -1;
		}
		*size = field->blob_size;
		has_data = true;
	}
	if (!directory && !has_data) {
		errno = ENOTSUP;
		return -1;
	}

	uint64_t mode = directory ? 0700 : 0600;
	int index = AAHeaderGetKeyIndex(header, AA_FIELD_C("MOD"));
	if (index >= 0 && AAHeaderGetFieldUInt(header, (uint32_t)index, &mode) < 0)
		return -1;
	uint64_t file_flags = 0;
	index = AAHeaderGetKeyIndex(header, AA_FIELD_C("FLG"));
	if (index >= 0 && AAHeaderGetFieldUInt(header, (uint32_t)index, &file_flags) < 0)
		return -1;
	if (mode > 0777 || file_flags) {
		errno = ENOTSUP;
		return -1;
	}
	attributes->mode = (mode_t)mode;

	index = AAHeaderGetKeyIndex(header, AA_FIELD_C("MTM"));
	attributes->has_mtime = index >= 0;
	if (index >= 0 && AAHeaderGetFieldTimespec(header, (uint32_t)index, &attributes->mtime) < 0)
		return -1;
	return 0;
}

static int apply_attributes(struct extract_stream *stream, int fd,
    const struct entry_attributes *attributes)
{
	bool ignore_eperm = (stream->flags & AA_FLAG_IGNORE_EPERM) != 0;
	if (attributes->has_mtime) {
		struct timespec times[2] = { { .tv_nsec = UTIME_OMIT }, attributes->mtime };
		if (futimens(fd, times) < 0 && !(ignore_eperm && errno == EPERM))
			return -1;
	}
	if (fchmod(fd, attributes->mode) < 0 && !(ignore_eperm && errno == EPERM))
		return -1;
	return 0;
}

static int record_directory(struct extract_stream *stream, int parent, const char *path,
    const char *leaf, const struct entry_attributes *attributes)
{
	struct directory_entry *entry = malloc(sizeof(*entry) + strlen(path) + 1);
	if (!entry)
		return -1;

	struct stat created;
	if (mkdirat(parent, leaf, 0700) < 0 || fstatat(parent, leaf, &created, AT_SYMLINK_NOFOLLOW) < 0) {
		int error = errno;
		free(entry);
		errno = error;
		return -1;
	}
	if (!S_ISDIR(created.st_mode)) {
		free(entry);
		errno = ENOTDIR;
		return -1;
	}
	entry->device = created.st_dev;
	entry->inode = created.st_ino;
	entry->attributes = *attributes;
	strcpy(entry->path, path);
	entry->next = stream->directories;
	stream->directories = entry;
	return 0;
}

static int open_staging(struct extract_stream *stream)
{
	if (stream->staging >= 0)
		return 0;

	for (unsigned attempt = 0; attempt < 8; ++attempt) {
		uint64_t random[2];
		arc4random_buf(random, sizeof(random));
		char name[sizeof(stream->staging_name)];
		snprintf(name, sizeof(name), ".darling-aa-%016" PRIx64 "%016" PRIx64,
		    random[0], random[1]);
		if (mkdirat(stream->root, name, 0700) == 0) {
			strcpy(stream->staging_name, name);
			stream->staging = openat(stream->root, name, DIRECTORY_OPEN_FLAGS);
			return stream->staging < 0 ? -1 : 0;
		}
		if (errno != EEXIST)
			return -1;
	}
	return -1;
}

static int begin_file(struct extract_stream *stream, int parent, const char *leaf, uint64_t size,
    const struct entry_attributes *attributes)
{
	struct stat existing;
	if (fstatat(parent, leaf, &existing, AT_SYMLINK_NOFOLLOW) == 0) {
		errno = EEXIST;
		return -1;
	}
	if (errno != ENOENT || open_staging(stream) < 0)
		return -1;

	stream->leaf = strdup(leaf);
	if (!stream->leaf)
		return -1;
	stream->file = openat(stream->staging, STAGED_FILE,
	    O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (stream->file < 0)
		return -1;
	stream->staged_file_exists = true;
	stream->parent = parent;
	stream->remaining = size;
	stream->attributes = *attributes;
	return 0;
}

static int extract_write_header(AAArchiveStream base, AAHeader header)
{
	struct extract_stream *stream = (struct extract_stream *)base;
	if (stream->staged_file_exists) {
		errno = EINVAL;
		return -1;
	}

	int index = AAHeaderGetKeyIndex(header, AA_FIELD_TYP);
	uint64_t type;
	if (index < 0) {
		errno = EBADMSG;
		return -1;
	}
	if (AAHeaderGetFieldUInt(header, (uint32_t)index, &type) < 0)
		return -1;
	if (type != 'D' && type != 'F') {
		errno = ENOTSUP;
		return -1;
	}
	bool directory = type == 'D';
	struct entry_attributes attributes = {0};
	uint64_t size = 0;
	if (read_entry_attributes(header, directory, &attributes, &size) < 0)
		return -1;

	char *path = aa_archive_entry_path(header);
	if (!path)
		return -1;
	if (directory && (!*path || strcmp(path, ".") == 0)) {
		free(path);
		return 0;
	}

	char *leaf;
	int parent = open_parent(stream, path, &leaf);
	if (parent < 0) {
		free(path);
		return -1;
	}

	int result = directory ? record_directory(stream, parent, path, leaf, &attributes)
		: begin_file(stream, parent, leaf, size, &attributes);
	int error = errno;
	if (directory || result < 0)
		close(parent);
	free(path);
	if (result < 0) {
		stream->base.error = error;
		errno = error;
	}
	return result;
}

static int finish_file(struct extract_stream *stream)
{
	if (apply_attributes(stream, stream->file, &stream->attributes) < 0)
		return -1;
	int file = stream->file;
	stream->file = -1;
	if (close(file) < 0)
		return -1;

	/* linkat publishes the completed staged file without replacing anything. */
	if (linkat(stream->staging, STAGED_FILE, stream->parent, stream->leaf, 0) < 0
	    || unlinkat(stream->staging, STAGED_FILE, 0) < 0)
		return -1;
	stream->staged_file_exists = false;
	free(stream->leaf);
	stream->leaf = NULL;

	int parent = stream->parent;
	stream->parent = -1;
	return close(parent);
}

static int extract_write_blob(AAArchiveStream base, AAFieldKey key, const void *buffer, size_t count)
{
	struct extract_stream *stream = (struct extract_stream *)base;
	if (stream->file < 0 || key.ikey != AA_FIELD_DAT.ikey) {
		errno = EINVAL;
		return -1;
	}
	if (count > stream->remaining) {
		errno = ERANGE;
		return -1;
	}

	const uint8_t *bytes = buffer;
	while (count) {
		ssize_t n = write(stream->file, bytes, count > SSIZE_MAX ? SSIZE_MAX : count);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0) {
			if (n == 0)
				errno = EIO;
			goto failure;
		}
		bytes += n;
		count -= (size_t)n;
		stream->remaining -= (size_t)n;
	}
	if (!stream->remaining && finish_file(stream) < 0)
		goto failure;
	return 0;

failure:
	base->error = errno;
	return -1;
}

static int finish_directory(struct extract_stream *stream, struct directory_entry *entry)
{
	char *leaf;
	int parent = open_parent(stream, entry->path, &leaf);
	if (parent < 0)
		return -1;
	int fd = openat(parent, leaf, DIRECTORY_OPEN_FLAGS);
	int error = errno;
	close(parent);
	if (fd < 0) {
		errno = error;
		return -1;
	}

	struct stat current;
	int result = fstat(fd, &current);
	if (result == 0) {
		if (entry->device != current.st_dev || entry->inode != current.st_ino) {
			errno = ESTALE;
			result = -1;
		} else {
			result = apply_attributes(stream, fd, &entry->attributes);
		}
	}
	error = errno;
	int close_result = close(fd);
	if (result < 0) {
		errno = error;
		return -1;
	}
	return close_result;
}

static int extract_close(AAArchiveStream base)
{
	struct extract_stream *stream = (struct extract_stream *)base;
	int error = aa_archive_stream_check(base) < 0 ? errno : 0;
	if (!error && stream->staged_file_exists)
		error = EIO;

	if (stream->file >= 0 && close(stream->file) < 0 && !error)
		error = errno;
	if (stream->staged_file_exists && unlinkat(stream->staging, STAGED_FILE, 0) < 0 && !error)
		error = errno;
	if (stream->parent >= 0 && close(stream->parent) < 0 && !error)
		error = errno;
	if (stream->staging >= 0 && close(stream->staging) < 0 && !error)
		error = errno;
	if (stream->staging_name[0] && unlinkat(stream->root, stream->staging_name, AT_REMOVEDIR) < 0
	    && !error)
		error = errno;

	while (stream->directories) {
		struct directory_entry *entry = stream->directories;
		stream->directories = entry->next;
		if (!error && finish_directory(stream, entry) < 0)
			error = errno;
		free(entry);
	}
	if (close(stream->root) < 0 && !error)
		error = errno;
	free(stream->leaf);
	free(stream);
	if (error) {
		errno = error;
		return -1;
	}
	return 0;
}

static const struct aa_archive_stream_ops extraction_ops = {
	.write_header = extract_write_header,
	.write_blob = extract_write_blob,
	.close = extract_close,
};

AAArchiveStream AAExtractArchiveOutputStreamOpen(const char *dir, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads)
{
	(void)msg_data;
	if (!dir || n_threads < 0) {
		errno = EINVAL;
		return NULL;
	}
	if (msg_proc || (flags & ~AA_FLAG_IGNORE_EPERM) || n_threads > 1) {
		errno = ENOTSUP;
		return NULL;
	}

	struct extract_stream *stream = calloc(1, sizeof(*stream));
	if (!stream)
		return NULL;
	stream->root = open(dir, DIRECTORY_OPEN_FLAGS);
	if (stream->root < 0) {
		int error = errno;
		free(stream);
		errno = error;
		return NULL;
	}
	stream->base.ops = &extraction_ops;
	stream->flags = flags;
	stream->staging = -1;
	stream->file = -1;
	stream->parent = -1;
	return &stream->base;
}
