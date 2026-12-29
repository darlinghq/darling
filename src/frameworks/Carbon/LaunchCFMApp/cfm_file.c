/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_file.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <pef/macbinary.h>

/* The most a region of the host can be: a length is a uint32_t that is a whole number of pages */
#define MAX_FILE ((uint64_t)UINT32_MAX - CFM_PAGE_SIZE + 1)

static int read_all(int fd, uint8_t *b, size_t length)
{
	size_t done = 0;

	while (done < length) {
		ssize_t n = read(fd, b + done, length - done);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return 0;
		done += (size_t)n;
	}
	return 1;
}

/* A file that is only its AppleDouble sidecar "._name" (what an archive tool leaves of an application with a resource fork and no data fork)
   is a file with an empty data fork: every file has both forks and either may be empty (Inside Macintosh: Files). Darling's File Manager
   makes the empty data file when a program opens one of the file's forks (FileManagerHFS.cpp, fsMakeFileOfSidecar); a launch opens the
   application's resource fork, so it makes the file the same way, here where the launcher first looks at the path. Only a sidecar that
   starts with the AppleDouble magic number (RFC 1740) counts, and the name of a sidecar itself has none. 1 when the data file was made. */
static int make_file_of_sidecar(const char *path)
{
	char sidecar[4096];
	unsigned char magic[4];
	const char *slash = strrchr(path, '/');
	const char *name = slash != NULL ? slash + 1 : path;
	int fd, n, ok;

	if (*name == '\0' || strncmp(name, "._", 2) == 0)
		return 0;
	n = snprintf(sidecar, sizeof sidecar, "%.*s._%s", (int)(name - path), path, name);
	if (n < 0 || (size_t)n >= sizeof sidecar)
		return 0;
	fd = open(sidecar, O_RDONLY | O_NONBLOCK);
	if (fd < 0)
		return 0;
	ok = read(fd, magic, sizeof magic) == (ssize_t)sizeof magic && magic[0] == 0x00 && magic[1] == 0x05 && magic[2] == 0x16 && magic[3] == 0x07;
	close(fd);
	if (!ok)
		return 0;
	fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fd < 0)
		return 0;
	close(fd);
	return 1;
}

static int read_file(const char *path, const struct cfm_host *host, struct cfm_file *out, char *err, size_t cap, int allow_raw)
{
	struct stat st;
	uint64_t size;
	uint32_t length, address;
	uint8_t *region;
	const uint8_t *data;
	size_t data_length;
	int fd;

	memset(out, 0, sizeof *out);
	fd = open(path, O_RDONLY | O_NONBLOCK);  /* a FIFO is refused below, not waited for */
	if (fd < 0 && errno == ENOENT && make_file_of_sidecar(path))
		fd = open(path, O_RDONLY | O_NONBLOCK);

	if (fd < 0) {
		snprintf(err, cap, "cannot open: %s", strerror(errno));
		return 0;
	}
	if (fstat(fd, &st) != 0) {
		snprintf(err, cap, "cannot stat: %s", strerror(errno));
		goto fail;
	}
	if (!S_ISREG(st.st_mode)) {
		snprintf(err, cap, "not a regular file");
		goto fail;
	}
	size = (uint64_t)st.st_size;
	if (size == 0) {
		out->regular = 1;
		snprintf(err, cap, "empty file");
		goto fail;
	}
	if (size > MAX_FILE) {
		snprintf(err, cap, "%llu bytes do not fit the 32-bit guest", (unsigned long long)size);
		goto fail;
	}
	length = (uint32_t)((size + CFM_PAGE_SIZE - 1) / CFM_PAGE_SIZE * CFM_PAGE_SIZE);
	if (!host->map(host->ctx, length, &region, &address)) {
		snprintf(err, cap, "cannot map %u bytes for the file", length);
		goto fail;
	}
	errno = 0;
	if (!read_all(fd, region, (size_t)size)) {
		snprintf(err, cap, "cannot read: %s", errno != 0 ? strerror(errno) : "the file is shorter than it was");
		if (host->unmap != NULL)
			host->unmap(host->ctx, region, length);
		goto fail;
	}
	close(fd);
	data = region;
	data_length = (size_t)size;
	if (!macbinary_unwrap(&data, &data_length) && !allow_raw) {
		out->regular = 1;
		snprintf(err, cap, "neither a PEF container nor a MacBinary file");
		if (host->unmap != NULL)
			host->unmap(host->ctx, region, length);
		return 0;
	}
	out->fork = NULL;
	out->fork_length = 0;
	out->wrapped = data != region;
	if (macbinary_resource_fork(region, (size_t)size, &out->fork, &out->fork_length) < 0) {
		snprintf(err, cap, "the MacBinary file ends inside its resource fork");
		if (host->unmap != NULL)
			host->unmap(host->ctx, region, length);
		return 0;
	}
	out->regular = 1;
	out->data = data;
	out->length = data_length;
	out->address = address + (uint32_t)(data - region);
	return 1;
fail:
	close(fd);
	return 0;
}

int cfm_file_load(const char *path, const struct cfm_host *host, struct cfm_file *out, char *err, size_t cap)
{
	return read_file(path, host, out, err, cap, 0);
}

int cfm_file_load_application(const char *path, const struct cfm_host *host, struct cfm_file *out, char *err, size_t cap)
{
	return read_file(path, host, out, err, cap, 1);
}
