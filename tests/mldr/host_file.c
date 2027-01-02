/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The host FILEs that stand for the guest's (src/startup/mldr/elfcalls/host_file.c). The guest's C library is the host's
 * here: what matters is that each operation reaches the other FILE, at once and with nothing read ahead.
 */

#define _GNU_SOURCE
#include "host_file.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); ++failures; } } while (0)

static int write_through;

static int transfer(void* file, int operation, void* data, int size)
{
	switch (operation) {
	case ELF_FILE_READ: {
		const size_t count = fread(data, 1, (size_t)size, file);
		return count == 0 && ferror((FILE*)file) ? -1 : (int)count;
	}
	case ELF_FILE_WRITE_THROUGH:
		++write_through;
		// fall through
	case ELF_FILE_WRITE:
		return (int)fwrite(data, 1, (size_t)size, file);
	default: {
		int64_t* position = data;
		if (fseeko(file, *position, operation == ELF_FILE_SEEK_SET ? SEEK_SET : operation == ELF_FILE_SEEK_CUR ? SEEK_CUR : SEEK_END) != 0)
			return -1;
		*position = ftello(file);
		return 0;
	}
	}
}

int main(void)
{
	FILE* guest = tmpfile();
	char text[64] = "";

	// a call: both sides write in turn, and neither buffers for itself
	fputs("one ", guest);
	FILE* host = __mldr_host_file(guest, transfer, 0, -1);
	CHECK(host != NULL && host != guest);
	fprintf(host, "%s %d ", "two", 3);
	fputs("four", guest);
	fputc('!', host);
	CHECK(ftell(host) == ftell(guest) && ftell(guest) == 15);
	CHECK(fseek(host, 4, SEEK_SET) == 0 && ftell(guest) == 4);
	CHECK(fgetc(host) == 't' && fread(text, 1, 2, host) == 2 && !strcmp(text, "wo"));
	CHECK(ftell(guest) == 7 && fgets(text, sizeof(text), guest) && !strcmp(text, " 3 four!"));
	CHECK(fgetc(host) == EOF && feof(host) && !ferror(host));
	__mldr_host_file_close(host);
	CHECK(write_through == 0);
	CHECK(fseek(guest, 0, SEEK_SET) == 0 && fgets(text, sizeof(text), guest) && !strcmp(text, "one two 3 four!"));

	// one that is kept: the same again for the same FILE, without the error of its last use
	FILE* kept = __mldr_host_file(guest, transfer, 1, -1);
	CHECK(kept && __mldr_guest_file(kept) == guest && __mldr_guest_file(guest) == guest && !__mldr_guest_file(NULL));
	fputs(" five", kept);
	CHECK(write_through > 0);
	// what it reads follows the guest's FILE beyond an end it has seen
	rewind(guest);
	CHECK(fread(text, 1, sizeof(text), kept) == 20 && !memcmp(text, "one two 3 four! five", 20));
	rewind(guest);
	CHECK(fread(text, 1, sizeof(text), kept) == 20);
	FILE* unreadable = fopen("/dev/null", "w");
	FILE* failing = __mldr_host_file(unreadable, transfer, 1, -1);
	CHECK(failing && failing != kept);
	CHECK(fread(text, 1, 4, failing) == 0 && ferror(failing));
	CHECK(__mldr_host_file(guest, transfer, 1, -1) == kept);
	CHECK(__mldr_host_file(unreadable, transfer, 1, -1) == failing && !ferror(failing));
	fclose(unreadable);

	// the descriptor: a duplicate of it
	fflush(guest);
	host = __mldr_host_file(guest, transfer, 0, fileno(guest));
	CHECK(host && fileno(host) >= 0 && fileno(host) != fileno(guest));
	const int copy = host ? fileno(host) : -1;
	if (host)
		__mldr_host_file_close(host);
	CHECK(lseek(copy, 0, SEEK_CUR) == -1 && lseek(fileno(guest), 0, SEEK_CUR) >= 0);
	CHECK(__mldr_host_file(guest, transfer, 0, 9999) == NULL);
	fclose(guest);

	if (!failures)
		printf("ALL PASS\n");
	return failures != 0;
}
