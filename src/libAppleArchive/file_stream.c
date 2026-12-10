/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

struct file_stream {
	struct AAByteStream_impl base;
	int fd;
	bool owns_fd;
};

static ssize_t file_read(AAByteStream stream, void *buffer, size_t count)
{
	return read(((struct file_stream *)stream)->fd, buffer, count);
}

static ssize_t file_pread(AAByteStream stream, void *buffer, size_t count, off_t offset)
{
	return pread(((struct file_stream *)stream)->fd, buffer, count, offset);
}

static ssize_t file_write(AAByteStream stream, const void *buffer, size_t count)
{
	return write(((struct file_stream *)stream)->fd, buffer, count);
}

static ssize_t file_pwrite(AAByteStream stream, const void *buffer, size_t count, off_t offset)
{
	return pwrite(((struct file_stream *)stream)->fd, buffer, count, offset);
}

static off_t file_seek(AAByteStream stream, off_t offset, int whence)
{
	return lseek(((struct file_stream *)stream)->fd, offset, whence);
}

static int file_close(AAByteStream stream)
{
	struct file_stream *file = (struct file_stream *)stream;
	int fd = file->fd;
	bool owns_fd = file->owns_fd;
	free(file);
	return owns_fd ? close(fd) : 0;
}

static const struct aa_byte_stream_ops file_ops = {
	.read = file_read,
	.pread = file_pread,
	.write = file_write,
	.pwrite = file_pwrite,
	.seek = file_seek,
	.close = file_close,
};

AAByteStream AAFileStreamOpenWithFD(int fd, int automatic_close)
{
	struct file_stream *file = malloc(sizeof(*file));
	if (!file)
		return NULL;

	*file = (struct file_stream) {
		.base = { .ops = &file_ops },
		.fd = fd,
		.owns_fd = automatic_close != 0,
	};
	return &file->base;
}

AAByteStream AAFileStreamOpenWithPath(const char *path, int open_flags, mode_t open_mode)
{
	int fd = open(path, open_flags, open_mode);
	if (fd < 0)
		return NULL;

	AAByteStream stream = AAFileStreamOpenWithFD(fd, 1);
	if (!stream) {
		int error = errno;
		close(fd);
		errno = error;
	}
	return stream;
}
