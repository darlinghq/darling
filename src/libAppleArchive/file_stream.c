/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <AppleArchive/AppleArchive.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>

struct AAByteStream_impl {
	int fd;
	bool owns_fd;
	bool cancelled;
};

AAByteStream AAFileStreamOpenWithFD(int fd, int automatic_close)
{
	AAByteStream stream = malloc(sizeof(*stream));
	if (stream) {
		*stream = (struct AAByteStream_impl) {
			.fd = fd,
			.owns_fd = automatic_close != 0,
		};
	}
	return stream;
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

static bool byte_stream_cancelled(AAByteStream stream)
{
	// QUIRK: On macOS 26.7.3, a read after cancellation returns -1 without
	// changing errno. Covered by tests/applearchive-file-streams.c.
	return __atomic_load_n(&stream->cancelled, __ATOMIC_RELAXED);
}

ssize_t AAByteStreamRead(AAByteStream stream, void *buffer, size_t count)
{
	return byte_stream_cancelled(stream) ? -1 : read(stream->fd, buffer, count);
}

ssize_t AAByteStreamPRead(AAByteStream stream, void *buffer, size_t count, off_t offset)
{
	return byte_stream_cancelled(stream) ? -1 : pread(stream->fd, buffer, count, offset);
}

ssize_t AAByteStreamWrite(AAByteStream stream, const void *buffer, size_t count)
{
	return byte_stream_cancelled(stream) ? -1 : write(stream->fd, buffer, count);
}

ssize_t AAByteStreamPWrite(AAByteStream stream, const void *buffer, size_t count, off_t offset)
{
	return byte_stream_cancelled(stream) ? -1 : pwrite(stream->fd, buffer, count, offset);
}

off_t AAByteStreamSeek(AAByteStream stream, off_t offset, int whence)
{
	return byte_stream_cancelled(stream) ? -1 : lseek(stream->fd, offset, whence);
}

void AAByteStreamCancel(AAByteStream stream)
{
	__atomic_store_n(&stream->cancelled, true, __ATOMIC_RELAXED);
}

int AAByteStreamClose(AAByteStream stream)
{
	if (!stream)
		return 0;

	int fd = stream->fd;
	bool owns_fd = stream->owns_fd;
	free(stream);
	return owns_fd ? close(fd) : 0;
}
