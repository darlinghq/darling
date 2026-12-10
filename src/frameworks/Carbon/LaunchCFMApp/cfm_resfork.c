/* SPDX-License-Identifier: GPL-3.0-only */
#define _DEFAULT_SOURCE  /* mkstemp, under -std=c11 */
#include "cfm_resfork.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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

static enum cfm_resfork_status open_carried(const struct cfm_file *file, const struct cfm_host *host, char *err, size_t cap)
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
	wrote = write_all(fd, file->fork, file->fork_length);
	if (close(fd) != 0)
		wrote = 0;
	if (!wrote) {
		snprintf(err, cap, "cannot write the resource fork to a temporary file: %s", errno != 0 ? strerror(errno) : "short write");
		unlink(tmp);
		return CFM_RESFORK_FAILED;
	}
	status = host->open_resource_file(host->ctx, tmp, 1, err, cap);
	unlink(tmp);
	if (status == CFM_RESFORK_NONE) {
		snprintf(err, cap, "the resource fork in the file is not a resource file");
		return CFM_RESFORK_FAILED;
	}
	return status;
}

enum cfm_resfork_status cfm_resfork_open(const char *path, const struct cfm_file *file, const struct cfm_host *host,
	char *err, size_t cap)
{
	char sidecar[4096];
	struct stat st;
	enum cfm_resfork_status status;
	int n;

	if (host->open_resource_file == NULL)
		return CFM_RESFORK_NONE;
	if (file != NULL && file->fork != NULL)
		return open_carried(file, host, err, cap);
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
	status = host->open_resource_file(host->ctx, sidecar, 1, err, cap);
	if (status == CFM_RESFORK_NONE) {
		snprintf(err, cap, "the .rsrc sidecar file is not a resource file");
		return CFM_RESFORK_FAILED;
	}
	return status;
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
