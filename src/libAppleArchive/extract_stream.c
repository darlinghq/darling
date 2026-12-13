/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "archive_stream.h"
#include "header.h"
#include "xat.h"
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
/* XAT values are applied from memory after the complete blob is validated. */
#define MAX_XAT_SIZE (UINT64_C(64) * 1024 * 1024)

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

struct extract_blob {
	AAFieldKey key;
	uint64_t size;
};

struct extract_stream {
	struct AAArchiveStream_impl base;
	AAFlagSet flags;
	int root;
	int staging;
	int file;
	int parent;
	int xat_directory;
	char staging_name[sizeof(".darling-aa-") + 32];
	char *leaf;
	struct directory_entry *directories;
	struct entry_attributes attributes;
	struct extract_blob blobs[2];
	size_t blob_count;
	size_t next_blob;
	uint64_t remaining;
	uint8_t *xat;
	size_t xat_capacity;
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
    struct extract_blob *blobs, size_t *blob_count)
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
	bool has_xat = false;
	for (uint32_t i = 0; i < header->data->field_count; ++i) {
		const struct aa_field *field = &header->data->fields[i];
		if (field->type != AA_FIELD_TYPE_BLOB)
			continue;
		if (!directory && !has_data && field->key.ikey == AA_FIELD_DAT.ikey) {
			has_data = true;
		} else if (!has_xat && field->key.ikey == AA_FIELD_XAT.ikey) {
			if (field->blob_size > MAX_XAT_SIZE) {
				errno = EFBIG;
				return -1;
			}
			has_xat = true;
		} else {
			errno = ENOTSUP;
			return -1;
		}
		blobs[(*blob_count)++] = (struct extract_blob){ field->key, field->blob_size };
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
    const char *leaf, const struct entry_attributes *attributes, bool has_xat)
{
	struct directory_entry *entry = malloc(sizeof(*entry) + strlen(path) + 1);
	if (!entry)
		return -1;

	int fd = -1;
	int error;
	struct stat created;
	if (mkdirat(parent, leaf, 0700) < 0)
		goto failure;
	if (has_xat) {
		fd = openat(parent, leaf, DIRECTORY_OPEN_FLAGS);
		if (fd < 0 || fstat(fd, &created) < 0)
			goto failure;
	} else if (fstatat(parent, leaf, &created, AT_SYMLINK_NOFOLLOW) < 0) {
		goto failure;
	}
	if (!S_ISDIR(created.st_mode)) {
		errno = ENOTDIR;
		goto failure;
	}
	stream->xat_directory = fd;
	entry->device = created.st_dev;
	entry->inode = created.st_ino;
	entry->attributes = *attributes;
	strcpy(entry->path, path);
	entry->next = stream->directories;
	stream->directories = entry;
	return 0;

failure:
	error = errno;
	if (fd >= 0)
		close(fd);
	free(entry);
	errno = error;
	return -1;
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

static int begin_file(struct extract_stream *stream, int parent, const char *leaf,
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
	stream->attributes = *attributes;
	return 0;
}

static int extract_write_header(AAArchiveStream base, AAHeader header)
{
	struct extract_stream *stream = (struct extract_stream *)base;
	if (stream->next_blob < stream->blob_count) {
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
	struct extract_blob blobs[2];
	size_t blob_count = 0;
	if (read_entry_attributes(header, directory, &attributes, blobs, &blob_count) < 0)
		return -1;

	char *path = aa_archive_entry_path(header);
	if (!path)
		return -1;
	/* The root marker borrows the destination and leaves its metadata alone. */
	if (!directory || (*path && strcmp(path, ".") != 0)) {
		char *leaf;
		int parent = open_parent(stream, path, &leaf);
		if (parent < 0) {
			int error = errno;
			free(path);
			errno = error;
			return -1;
		}

		int result = directory ? record_directory(stream, parent, path, leaf, &attributes,
		    blob_count != 0) : begin_file(stream, parent, leaf, &attributes);
		int error = errno;
		if (directory || result < 0)
			close(parent);
		if (result < 0) {
			free(path);
			stream->base.error = error;
			errno = error;
			return -1;
		}
	}
	free(path);

	memcpy(stream->blobs, blobs, blob_count * sizeof(blobs[0]));
	stream->blob_count = blob_count;
	stream->next_blob = 0;
	stream->remaining = blob_count ? blobs[0].size : 0;
	return 0;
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

static int write_file_data(int fd, const uint8_t *bytes, size_t count)
{
	while (count) {
		ssize_t n = write(fd, bytes, count > SSIZE_MAX ? SSIZE_MAX : count);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0) {
			if (n == 0)
				errno = EIO;
			return -1;
		}
		bytes += n;
		count -= (size_t)n;
	}
	return 0;
}

static int buffer_xat(struct extract_stream *stream, const void *bytes, size_t count)
{
	if (!count)
		return 0;

	size_t size = (size_t)stream->blobs[stream->next_blob].size;
	size_t offset = size - (size_t)stream->remaining;
	size_t end = offset + count;
	if (end > stream->xat_capacity) {
		size_t capacity = stream->xat_capacity ? 2 * stream->xat_capacity : 4096;
		if (capacity < end)
			capacity = end;
		if (capacity > size)
			capacity = size;
		uint8_t *buffer = realloc(stream->xat, capacity);
		if (!buffer)
			return -1;
		stream->xat = buffer;
		stream->xat_capacity = capacity;
	}
	memcpy(stream->xat + offset, bytes, count);
	return 0;
}

static int finish_xat(struct extract_stream *stream, size_t size)
{
	int fd = stream->file >= 0 ? stream->file : stream->xat_directory;
	if (aa_apply_xat(fd, stream->xat, size, stream->flags) < 0)
		return -1;
	free(stream->xat);
	stream->xat = NULL;
	stream->xat_capacity = 0;
	if (stream->xat_directory >= 0) {
		int directory = stream->xat_directory;
		stream->xat_directory = -1;
		return close(directory);
	}
	return 0;
}

static int extract_write_blob(AAArchiveStream base, AAFieldKey key, const void *buffer, size_t count)
{
	struct extract_stream *stream = (struct extract_stream *)base;
	if (stream->next_blob >= stream->blob_count
	    || key.ikey != stream->blobs[stream->next_blob].key.ikey) {
		errno = EINVAL;
		return -1;
	}
	if (count > stream->remaining) {
		errno = ERANGE;
		return -1;
	}

	bool xat = key.ikey == AA_FIELD_XAT.ikey;
	int result = xat ? buffer_xat(stream, buffer, count) : write_file_data(stream->file, buffer, count);
	if (result < 0)
		goto failure;

	stream->remaining -= count;
	if (stream->remaining)
		return 0;
	if (xat && finish_xat(stream, (size_t)stream->blobs[stream->next_blob].size) < 0)
		goto failure;

	++stream->next_blob;
	if (stream->next_blob < stream->blob_count)
		stream->remaining = stream->blobs[stream->next_blob].size;
	else if (stream->file >= 0 && finish_file(stream) < 0)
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
	if (!error && stream->next_blob < stream->blob_count)
		error = EIO;

	if (stream->file >= 0 && close(stream->file) < 0 && !error)
		error = errno;
	if (stream->staged_file_exists && unlinkat(stream->staging, STAGED_FILE, 0) < 0 && !error)
		error = errno;
	if (stream->xat_directory >= 0 && close(stream->xat_directory) < 0 && !error)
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
	free(stream->xat);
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
	stream->xat_directory = -1;
	return &stream->base;
}
