/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <errno.h>
#include <limits.h>

static bool byte_stream_cancelled(AAByteStream stream)
{
	// QUIRK: On macOS 26.7.3, a file stream read after cancellation returns -1
	// without changing errno. Covered by tests/applearchive-file-streams.c.
	return __atomic_load_n(&stream->cancelled, __ATOMIC_RELAXED);
}

ssize_t AAByteStreamRead(AAByteStream stream, void *buffer, size_t count)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->read)
		return stream->ops->read(stream, buffer, count);
	errno = EBADF;
	return -1;
}

ssize_t AAByteStreamPRead(AAByteStream stream, void *buffer, size_t count, off_t offset)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->pread)
		return stream->ops->pread(stream, buffer, count, offset);
	errno = ESPIPE;
	return -1;
}

ssize_t AAByteStreamWrite(AAByteStream stream, const void *buffer, size_t count)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->write)
		return stream->ops->write(stream, buffer, count);
	errno = EBADF;
	return -1;
}

ssize_t AAByteStreamPWrite(AAByteStream stream, const void *buffer, size_t count, off_t offset)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->pwrite)
		return stream->ops->pwrite(stream, buffer, count, offset);
	errno = EBADF;
	return -1;
}

off_t AAByteStreamSeek(AAByteStream stream, off_t offset, int whence)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->seek)
		return stream->ops->seek(stream, offset, whence);
	errno = ESPIPE;
	return -1;
}

void AAByteStreamCancel(AAByteStream stream)
{
	__atomic_store_n(&stream->cancelled, true, __ATOMIC_RELAXED);
}

int AAByteStreamClose(AAByteStream stream)
{
	return stream ? stream->ops->close(stream) : 0;
}

/* Return 0 on EOF before a record, 1 on a complete record, or -1 on error. */
int aa_byte_stream_read_exact(AAByteStream input, uint8_t *buffer, size_t size)
{
	size_t done = 0;
	while (done < size) {
		errno = 0;
		size_t remaining = size - done;
		ssize_t n = AAByteStreamRead(input, buffer + done,
		    remaining > SSIZE_MAX ? SSIZE_MAX : remaining);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			if (errno == 0)
				errno = EIO;
			return -1;
		}
		if (n == 0) {
			if (done == 0)
				return 0;
			errno = EIO;
			return -1;
		}
		done += (size_t)n;
	}
	return 1;
}
