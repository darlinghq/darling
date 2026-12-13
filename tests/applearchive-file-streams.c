/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <AppleArchive/AppleArchive.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
		return 1; \
	} \
} while (0)

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	CHECK(AAByteStreamClose(NULL) == 0);

	int fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0600);
	CHECK(fd != -1);
	AAByteStream stream = AAFileStreamOpenWithFD(fd, 0);
	CHECK(stream);
	CHECK(AAByteStreamWrite(stream, "abcd", 4) == 4);
	CHECK(AAByteStreamPWrite(stream, "XY", 2, 1) == 2);
	CHECK(AAByteStreamSeek(stream, 0, SEEK_CUR) == 4);

	char data[8] = {0};
	CHECK(AAByteStreamPRead(stream, data, sizeof(data), 0) == 4);
	CHECK(memcmp(data, "aXYd", 4) == 0);
	CHECK(AAByteStreamRead(stream, data, sizeof(data)) == 0);
	CHECK(AAByteStreamSeek(stream, -2, SEEK_END) == 2);
	CHECK(AAByteStreamRead(stream, data, sizeof(data)) == 2);
	CHECK(memcmp(data, "Yd", 2) == 0);

	AAByteStreamCancel(stream);
	errno = 0;
	CHECK(AAByteStreamRead(stream, data, 1) == -1);
	CHECK(errno == 0);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(fcntl(fd, F_GETFD) != -1);

	stream = AAFileStreamOpenWithFD(fd, 1);
	CHECK(stream);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(fcntl(fd, F_GETFD) == -1 && errno == EBADF);

	stream = AAFileStreamOpenWithPath(argv[1], O_RDONLY, 0);
	CHECK(stream);
	CHECK(AAByteStreamRead(stream, data, sizeof(data)) == 4);
	CHECK(memcmp(data, "aXYd", 4) == 0);
	CHECK(AAByteStreamWrite(stream, "z", 1) == -1 && errno == EBADF);
	CHECK(AAByteStreamClose(stream) == 0);
	puts("PASS: Apple Archive file streams");
	return 0;
}
