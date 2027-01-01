/* SPDX-License-Identifier: GPL-3.0-only */
#define _DEFAULT_SOURCE  /* mkstemp, under -std=c11 */
#include "cfm_resfork.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static int write_all(int fd, const uint8_t *b, size_t length)
{
	while (length > 0) {
		ssize_t n = write(fd, b, length);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return 0;
		b += n;
		length -= (size_t)n;
	}
	return 1;
}

/* The temporary files of the forks that are open: the Resource Manager describes an open resource file by its path, so the file has to be there
   while it is open (a program asks the File Manager about its own resource file, PBGetFCBInfo, and got fnfErr when the file was gone). They
   are removed when the process exits. */
enum { KEPT_MAX = 8 };
static char kept[KEPT_MAX][1024];
static unsigned kept_count;

void cfm_resfork_remove_temporaries(void)
{
	while (kept_count > 0)
		unlink(kept[--kept_count]);
}

static void keep_temporary(const char *path)
{
	static int registered;

	if (kept_count == KEPT_MAX || strlen(path) >= sizeof kept[0]) {
		unlink(path);  /* no room to remember it: it goes at once, as it did before */
		return;
	}
	strcpy(kept[kept_count++], path);
	if (!registered) {
		registered = 1;
		atexit(cfm_resfork_remove_temporaries);
	}
}

/* A resource file that the launcher opened from a copy (a temporary file, a sidecar) stands for the fork of the application's own file: the
   application asks PBGetFCBInfo on CurApRefNum for the name and folder of its file to open its data fork (an installer program does, to
   read what it carries there), and macOS gives it the application file, not a file the launcher made up. The open file is the current
   resource file. Does nothing for a host without the two routines of CarbonCore (an older one keeps describing the copy). */
static void stand_for_application(const char *path, const struct cfm_host *host)
{
	int16_t (*current)(void);
	int16_t (*stands_for)(int16_t, const char *);
	char real[PATH_MAX];

	if (host->find_routine == NULL)
		return;
	current = (int16_t (*)(void))host->find_routine(host->ctx, "CurResFile");
	stands_for = (int16_t (*)(int16_t, const char *))host->find_routine(host->ctx, "__ResourceFileStandsFor");
	if (current == NULL || stands_for == NULL)
		return;
	stands_for(current(), realpath(path, real) != NULL ? real : path);
}

/* A resource fork in memory, written to a temporary file that the host opens as a resource file kept in a data fork. what
   names the container of the fork in the message for a fork that is not a resource file. */
static enum cfm_resfork_status open_bytes(const uint8_t *fork, size_t length, const char *what, const struct cfm_host *host,
	char *err, size_t cap)
{
	const char *dir = getenv("TMPDIR");
	char tmp[1024];
	enum cfm_resfork_status status;
	int fd, wrote;

	if (dir == NULL || dir[0] == '\0')
		dir = "/tmp";
	if (snprintf(tmp, sizeof tmp, "%s/LaunchCFMApp-XXXXXX", dir) >= (int)sizeof tmp) {
		snprintf(err, cap, "the temporary directory name is too long");
		return CFM_RESFORK_FAILED;
	}
	fd = mkstemp(tmp);
	if (fd < 0) {
		snprintf(err, cap, "cannot make a temporary file for the resource fork: %s", strerror(errno));
		return CFM_RESFORK_FAILED;
	}
	errno = 0;
	wrote = write_all(fd, fork, length);
	if (close(fd) != 0)
		wrote = 0;
	if (!wrote) {
		snprintf(err, cap, "cannot write the resource fork to a temporary file: %s", errno != 0 ? strerror(errno) : "short write");
		unlink(tmp);
		return CFM_RESFORK_FAILED;
	}
	status = host->open_resource_file(host->ctx, tmp, 1, err, cap);
	if (status == CFM_RESFORK_OPENED)
		keep_temporary(tmp);  /* the open resource file is an access path to it (PBGetFCBInfo): it stays until the process ends */
	else
		unlink(tmp);
	if (status == CFM_RESFORK_NONE) {
		snprintf(err, cap, "the resource fork in %s is not a resource file", what);
		return CFM_RESFORK_FAILED;
	}
	return status;
}

static uint32_t be32(const uint8_t *b)
{
	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
}

#define APPLESINGLE_MAGIC 0x00051600u
#define APPLEDOUBLE_MAGIC 0x00051607u
#define APPLEDOUBLE_RESOURCE_FORK 2u

/* The resource fork entry of an AppleDouble header file (RFC 1740; an AppleSingle file, with its own magic number, has the
   same layout): a 26-byte header whose last two bytes count the entries, then a 12-byte descriptor per entry (ID, offset,
   length). Returns 1 with *fork and *length set, 0 if there is no resource fork entry or it is empty, -1 if the descriptors
   or the fork lie outside the file. The caller has checked the magic number. */
static int appledouble_resource_fork(const uint8_t *b, size_t size, const uint8_t **fork, size_t *length)
{
	size_t count, i;

	if (size < 26)
		return -1;
	count = ((size_t)b[24] << 8) | b[25];
	if (count > (size - 26) / 12)
		return -1;
	for (i = 0; i < count; i++) {
		const uint8_t *d = b + 26 + 12 * i;
		uint32_t offset = be32(d + 4), len = be32(d + 8);

		if (be32(d) != APPLEDOUBLE_RESOURCE_FORK)
			continue;
		if (offset > size || len > size - offset)
			return -1;
		if (len == 0)
			return 0;
		*fork = b + offset;
		*length = len;
		return 1;
	}
	return 0;
}

/* A .rsrc sidecar that is an AppleDouble or AppleSingle file: the fork is its resource fork entry. Sets *is_double to 0 and
   returns CFM_RESFORK_NONE if the file is neither, so that the caller opens it as a resource file; an AppleDouble file with
   no resource fork entry is no fork. */
static enum cfm_resfork_status open_appledouble(const char *sidecar, int *is_double, const struct cfm_host *host, char *err,
	size_t cap)
{
	FILE *f = fopen(sidecar, "rb");
	uint8_t magic[4], *b = NULL;
	const uint8_t *fork = NULL;
	size_t length = 0, size = 0;
	long end;
	enum cfm_resfork_status status;
	int found;

	*is_double = 0;
	if (f == NULL)
		return CFM_RESFORK_NONE;
	if (fread(magic, 1, 4, f) != 4 || (be32(magic) != APPLEDOUBLE_MAGIC && be32(magic) != APPLESINGLE_MAGIC)) {
		fclose(f);
		return CFM_RESFORK_NONE;
	}
	*is_double = 1;
	if (fseek(f, 0, SEEK_END) == 0 && (end = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0) {
		size = (size_t)end;
		b = malloc(size > 0 ? size : 1);
	}
	if (b == NULL || fread(b, 1, size, f) != size) {
		snprintf(err, cap, "cannot read the AppleDouble .rsrc sidecar file");
		free(b);
		fclose(f);
		return CFM_RESFORK_FAILED;
	}
	fclose(f);
	found = appledouble_resource_fork(b, size, &fork, &length);
	if (found < 0) {
		snprintf(err, cap, "the AppleDouble .rsrc sidecar file ends inside an entry");
		status = CFM_RESFORK_FAILED;
	} else if (found == 0)
		status = CFM_RESFORK_NONE;
	else
		status = open_bytes(fork, length, "the AppleDouble .rsrc sidecar file", host, err, cap);
	free(b);
	return status;
}

enum cfm_resfork_status cfm_resfork_open(const char *path, const struct cfm_file *file, const struct cfm_host *host,
	char *err, size_t cap)
{
	char sidecar[4096];
	struct stat st;
	enum cfm_resfork_status status;
	int n, is_double;

	if (host->open_resource_file == NULL)
		return CFM_RESFORK_NONE;
	if (file != NULL && file->unpacked) {
		/* opened as the file it stands for, so that what the program writes in it is kept */
		status = host->open_resource_file(host->ctx, path, 2, err, cap);
		if (status == CFM_RESFORK_OPENED)
			stand_for_application(path, host);
		return status;
	}
	if (file != NULL && file->fork != NULL) {
		status = open_bytes(file->fork, file->fork_length, "the file", host, err, cap);
		if (status == CFM_RESFORK_OPENED)
			stand_for_application(path, host);
		return status;
	}
	if (file != NULL && file->wrapped)
		return CFM_RESFORK_NONE;
	status = host->open_resource_file(host->ctx, path, 0, err, cap);
	if (status != CFM_RESFORK_NONE)
		return status;
	n = snprintf(sidecar, sizeof sidecar, "%s.rsrc", path);
	if (n < 0 || n >= (int)sizeof sidecar) {
		snprintf(err, cap, "the application path is too long for a .rsrc sidecar");
		return CFM_RESFORK_FAILED;
	}
	if (stat(sidecar, &st) != 0 || !S_ISREG(st.st_mode))
		return CFM_RESFORK_NONE;
	status = open_appledouble(sidecar, &is_double, host, err, cap);
	if (!is_double) {
		status = host->open_resource_file(host->ctx, sidecar, 1, err, cap);
		if (status == CFM_RESFORK_NONE) {
			snprintf(err, cap, "the .rsrc sidecar file is not a resource file");
			return CFM_RESFORK_FAILED;
		}
	}
	if (status == CFM_RESFORK_OPENED)
		stand_for_application(path, host);
	return status;
}

/* The whole of the file at path, malloc'd, NULL if it cannot be read */
static uint8_t *read_file(const char *path, size_t *length)
{
	FILE *f = fopen(path, "rb");
	uint8_t *b = NULL;
	long end;

	if (f == NULL)
		return NULL;
	if (fseek(f, 0, SEEK_END) == 0 && (end = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0) {
		b = malloc(end > 0 ? (size_t)end : 1);
		if (b != NULL && fread(b, 1, (size_t)end, f) != (size_t)end) {
			free(b);
			b = NULL;
		}
		*length = (size_t)end;
	}
	fclose(f);
	return b;
}

/* The extended attribute that carries a bare file's resource fork, malloc'd, NULL if there is none */
static uint8_t *read_fork_attribute(const char *path, size_t *length)
{
	static const char name[] = "com.apple.ResourceFork";
	uint8_t *b;
	ssize_t size, got;

#ifdef __APPLE__
	size = getxattr(path, name, NULL, 0, 0, 0);
#else
	size = getxattr(path, name, NULL, 0);
#endif
	if (size <= 0)
		return NULL;
	b = malloc((size_t)size);
	if (b == NULL)
		return NULL;
#ifdef __APPLE__
	got = getxattr(path, name, b, (size_t)size, 0, 0);
#else
	got = getxattr(path, name, b, (size_t)size);
#endif
	if (got != size) {
		free(b);
		return NULL;
	}
	*length = (size_t)size;
	return b;
}

uint8_t *cfm_resfork_read(const char *path, const struct cfm_file *file, size_t *length)
{
	char sidecar[4096];
	uint8_t *b, *copy;
	const uint8_t *fork;
	size_t size, fork_length;
	int n;

	if (file != NULL && file->fork != NULL) {
		copy = malloc(file->fork_length > 0 ? file->fork_length : 1);
		if (copy == NULL)
			return NULL;
		memcpy(copy, file->fork, file->fork_length);
		*length = file->fork_length;
		return copy;
	}
	if (file != NULL && file->wrapped)
		return NULL;
	if ((b = read_fork_attribute(path, length)) != NULL)
		return b;
	n = snprintf(sidecar, sizeof sidecar, "%s.rsrc", path);
	if (n < 0 || n >= (int)sizeof sidecar || (b = read_file(sidecar, &size)) == NULL)
		return NULL;
	if (size >= 4 && (be32(b) == APPLEDOUBLE_MAGIC || be32(b) == APPLESINGLE_MAGIC)) {
		if (appledouble_resource_fork(b, size, &fork, &fork_length) != 1) {
			free(b);
			return NULL;
		}
		memmove(b, fork, fork_length);
		size = fork_length;
	}
	*length = size;
	return b;
}

enum cfm_resfork_status cfm_system_resources_open(const char *path, const struct cfm_host *host, char *err, size_t cap)
{
	enum cfm_resfork_status status;

	if (host->open_system_resources == NULL)
		return CFM_RESFORK_NONE;
	status = host->open_system_resources(host->ctx, path, err, cap);
	if (status == CFM_RESFORK_NONE)
		snprintf(err, cap, "%s is not there, or is not a resource file", path);
	return status;
}
