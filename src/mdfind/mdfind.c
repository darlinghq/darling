/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 * mdfind: the one query of mdfind(1) that can be answered without a Spotlight
 * index, by walking directories for application bundles:
 *
 *   mdfind [-0] [-count] [-onlyin directory] 'kMDItemCFBundleIdentifier == "identifier"'
 *
 * Everything else is refused, so that no empty output is mistaken for an answer.
 * The host's files under /Volumes/SystemRoot are never walked.
 *
 * Exit status: 0 the query was answered; 1 it could not be answered completely,
 * or no bundle with the identifier was found; 2 the query is not supported.
 */

#include "platform.h"

#include <errno.h>
#include <fcntl.h>
#include <fts.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef MDFIND_APPLICATIONS
#define MDFIND_APPLICATIONS "/Applications", "/System/Applications"
#endif
#ifndef MDFIND_HOST_ROOT
#define MDFIND_HOST_ROOT "/Volumes/SystemRoot"
#endif

#define LARGEST_PLIST (16 * 1024 * 1024)

struct bundle {
	dev_t device;
	ino_t inode;
	char* path;
	int through_link;
};

static char wanted_identifier[1024];
static struct bundle* bundles;
static size_t bundle_count;
static int incomplete;

static void complain(const char* path, const char* why) {
	fprintf(stderr, "mdfind: %s: %s\n", path, why);
	incomplete = 1;
}

/* A bundle reached twice, also through a symbolic link, is one result. */
static void add_bundle(const char* path, const struct stat* status, int through_link) {
	struct bundle* bundle = NULL;
	for (size_t i = 0; i < bundle_count && !bundle; i++)
		if (bundles[i].device == status->st_dev && bundles[i].inode == status->st_ino)
			bundle = &bundles[i];
	if (bundle) {
		/* prefer the path of the bundle itself over that of a link to it */
		if (!bundle->through_link || through_link)
			return;
		free(bundle->path);
	} else {
		struct bundle* grown = realloc(bundles, (bundle_count + 1) * sizeof(*grown));
		if (!grown) {
			complain(path, "out of memory");
			return;
		}
		bundles = grown;
		bundle = &bundles[bundle_count++];
		bundle->device = status->st_dev;
		bundle->inode = status->st_ino;
	}
	bundle->through_link = through_link;
	bundle->path = strdup(path);
	if (!bundle->path) {
		complain(path, "out of memory");
		exit(1);
	}
}

/* 1: identifier filled in, 0: no file or no identifier in it, -1: cannot tell */
static int read_identifier(const char* info_plist, char* identifier, size_t size) {
	/* without O_NONBLOCK a named pipe in this place would block the open */
	int fd = open(info_plist, O_RDONLY | O_NONBLOCK);
	if (fd < 0)
		return errno == ENOENT || errno == ENOTDIR ? 0 : -1;

	struct stat status;
	char* bytes = NULL;
	size_t length = 0;
	int result = -1;
	if (fstat(fd, &status) == 0 && status.st_size <= LARGEST_PLIST &&
			(bytes = malloc(status.st_size + 1)) != NULL) {
		ssize_t got;
		while ((got = read(fd, bytes + length, status.st_size - length)) > 0)
			length += got;
		if (got == 0)
			result = plist_identifier(bytes, length, identifier, size);
	}
	free(bytes);
	close(fd);
	return result;
}

static void check_bundle(const char* path, const struct stat* status, int through_link) {
	char info_plist[PATH_MAX];
	if (snprintf(info_plist, sizeof(info_plist), "%s/Contents/Info.plist", path) >= (int)sizeof(info_plist)) {
		complain(path, "path too long");
		return;
	}
	char identifier[sizeof(wanted_identifier)];
	int found = read_identifier(info_plist, identifier, sizeof(identifier));
	if (found < 0)
		complain(info_plist, "cannot be read as a property list");
	else if (found && strcmp(identifier, wanted_identifier) == 0)
		add_bundle(path, status, through_link);
}

static int in_host_root(const char* path) {
	size_t length = strlen(MDFIND_HOST_ROOT);
	return strncmp(path, MDFIND_HOST_ROOT, length) == 0 && (path[length] == '\0' || path[length] == '/');
}

static void host_root_skipped(void) {
	fprintf(stderr, "mdfind: %s: the host's files are not searched\n", MDFIND_HOST_ROOT);
}

/* Returns 0 if the directory was not searched. */
static int search(const char* directory) {
	char resolved[PATH_MAX];
	struct stat status, host;
	if (!realpath(directory, resolved) || stat(resolved, &status) != 0) {
		if (errno != ENOENT)
			complain(directory, strerror(errno));
		return 0;
	}
	if (!S_ISDIR(status.st_mode)) {
		complain(directory, "not a directory");
		return 0;
	}
	if (in_host_root(resolved)) {
		host_root_skipped();
		return 0;
	}
	int have_host = stat(MDFIND_HOST_ROOT, &host) == 0;

	char* const roots[] = { resolved, NULL };
	FTS* tree = fts_open(roots, FTS_PHYSICAL | FTS_NOCHDIR, NULL);
	if (!tree) {
		complain(resolved, strerror(errno));
		return 0;
	}
	FTSENT* entry;
	while (errno = 0, (entry = fts_read(tree)) != NULL) {
		switch (entry->fts_info) {
		case FTS_D:
			/* compared by inode, however the walk spells the path */
			if (have_host && entry->fts_statp->st_dev == host.st_dev && entry->fts_statp->st_ino == host.st_ino) {
				host_root_skipped();
				fts_set(tree, entry, FTS_SKIP);
			} else {
				check_bundle(entry->fts_path, entry->fts_statp, 0);
			}
			break;
		case FTS_SL: {
			/* a bundle may be reached through a symbolic link */
			struct stat target;
			if (stat(entry->fts_path, &target) != 0) {
				/* a link to nothing or to itself is not a bundle */
				if (errno != ENOENT && errno != ELOOP)
					complain(entry->fts_path, strerror(errno));
			} else if (S_ISDIR(target.st_mode)) {
				check_bundle(entry->fts_path, &target, 1);
			}
			break;
		}
		case FTS_DNR:
		case FTS_ERR:
		case FTS_NS:
			complain(entry->fts_path, strerror(entry->fts_errno));
			break;
		}
	}
	if (errno != 0)
		complain(resolved, strerror(errno));
	fts_close(tree);
	return 1;
}

/* Accepts kMDItemCFBundleIdentifier == "identifier", also with = and with single quotes. */
static int parse_identifier_query(const char* query) {
	static const char attribute[] = "kMDItemCFBundleIdentifier";
	const char* p = query + strspn(query, " ");
	if (strncmp(p, attribute, sizeof(attribute) - 1) != 0)
		return 0;
	p += sizeof(attribute) - 1;
	p += strspn(p, " ");
	if (*p++ != '=')
		return 0;
	if (*p == '=')
		p++;
	p += strspn(p, " ");
	char quote = *p++;
	if (quote != '"' && quote != '\'')
		return 0;
	const char* end = strchr(p, quote);
	if (!end || end == p || (size_t)(end - p) >= sizeof(wanted_identifier) || end[1 + strspn(end + 1, " ")] != '\0')
		return 0;
	memcpy(wanted_identifier, p, end - p);
	wanted_identifier[end - p] = '\0';
	/* wildcards and escapes belong to the query language, which is not implemented */
	return strpbrk(wanted_identifier, "*?\\") == NULL;
}

static int unsupported(const char* what) {
	fprintf(stderr,
		"mdfind: not supported: %s\n"
		"Darling has no Spotlight index. Only this can be answered:\n"
		"  mdfind [-0] [-count] [-onlyin directory] 'kMDItemCFBundleIdentifier == \"identifier\"'\n",
		what);
	return 2;
}

int main(int argc, char** argv) {
	const char* only_in = NULL;
	const char* query = NULL;
	int print_count = 0;
	char terminator = '\n';

	for (int i = 1; i < argc; i++) {
		const char* argument = argv[i];
		if (strcmp(argument, "-0") == 0) {
			terminator = '\0';
		} else if (strcmp(argument, "-count") == 0) {
			print_count = 1;
		} else if (strcmp(argument, "-onlyin") == 0 && i + 1 < argc && !only_in) {
			only_in = argv[++i];
		} else if (argument[0] != '-' && !query) {
			query = argument;
		} else {
			return unsupported(argument);
		}
	}

	if (!query)
		return unsupported("no query");
	if (!parse_identifier_query(query))
		return unsupported(query);

	if (only_in) {
		if (!search(only_in))
			complain(only_in, "not searched");
	} else {
		const char* folders[] = { MDFIND_APPLICATIONS };
		int searched = 0;
		for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++)
			searched += search(folders[i]);
		const char* home = getenv("HOME");
		char own[PATH_MAX];
		if (home && snprintf(own, sizeof(own), "%s/Applications", home) < (int)sizeof(own))
			searched += search(own);
		if (!searched)
			complain("application folders", "none could be searched");
		fprintf(stderr, "mdfind: no Spotlight index: searched only the application folders\n");
	}

	if (!bundle_count)
		complain(wanted_identifier, "no bundle with a Contents/Info.plist carrying this identifier was found");
	if (print_count) {
		/* a number that may be too low is not an answer */
		if (!incomplete)
			printf("%zu\n", bundle_count);
	} else {
		for (size_t i = 0; i < bundle_count; i++)
			printf("%s%c", bundles[i].path, terminator);
	}
	if (fflush(stdout) != 0 || ferror(stdout))
		complain("standard output", "write failed");
	return incomplete ? 1 : 0;
}
