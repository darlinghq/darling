/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// lsregister: registers application bundles with LaunchServices from the command line.
//
//   lsregister [-f] [-R] [-v] [-trusted] PATH...   register each bundle (-R: and the bundles below PATH)
//   lsregister -u PATH                             unregister (not supported: always an error)
//   lsregister -dump                               print the database, one line per bundle
//
// Registration goes through LSRegisterURL. -dump prints "<path>\t<bundle identifier>\t<package type>"
// for every registered bundle, sorted by path, with "-" for an unset package type.
// Exit status: 0 on success, 1 if any operation failed, 2 for a usage error.

#include <CoreServices/CoreServices.h>
#include <errno.h>
#include <fts.h>
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

// The database file LaunchServices reads (see getDatabaseQueue in LSInfo.m).
#define LS_DATABASE_PATH "/private/var/db/launchservices.db"

enum { EXIT_USAGE = 2 };

static void usage(FILE *out)
{
	fprintf(out,
		"usage: lsregister [-f] [-R] [-v] [-trusted] PATH...\n"
		"       lsregister -u PATH\n"
		"       lsregister -dump\n"
		"  -f         pass the update flag to LSRegisterURL (launchservicesd re-registers a bundle only when it changed)\n"
		"  -R         also register the application bundles found below each PATH\n"
		"  -v         print each path that is registered\n"
		"  -trusted   accepted and ignored: the database has no trust levels\n"
		"  -u         unregister PATH (not supported: launchservicesd has no unregister request)\n"
		"  -dump      print the registered bundles as <path><TAB><bundle identifier><TAB><package type>\n");
}

static const char *describe_status(OSStatus status)
{
	switch (status)
	{
		case paramErr: return "invalid path";
		case fnfErr: return "there is nothing at this path";
		case kLSNotAnApplicationErr: return "is not an application";
		case kLSUnknownErr: return "launchservicesd could not register it (a bundle needs a readable Info.plist with a CFBundleIdentifier)";
		case kLSServerCommunicationErr: return "cannot reach launchservicesd";
		default: return "LaunchServices error";
	}
}

static int register_bundle(const char *path, Boolean update, Boolean verbose)
{
	char absolute[PATH_MAX];
	CFURLRef url;
	OSStatus status;

	if (path[0] == '/')
	{
		if (strlen(path) >= sizeof(absolute))
		{
			fprintf(stderr, "lsregister: %s: path too long\n", path);
			return 1;
		}
		strcpy(absolute, path);
	}
	else
	{
		size_t length;

		if (getcwd(absolute, sizeof(absolute)) == NULL)
		{
			perror("lsregister: getcwd");
			return 1;
		}
		length = strlen(absolute);
		if (length + 1 + strlen(path) >= sizeof(absolute))
		{
			fprintf(stderr, "lsregister: %s: path too long\n", path);
			return 1;
		}
		absolute[length] = '/';
		strcpy(absolute + length + 1, path);
	}

	url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *) absolute, strlen(absolute), true);
	if (url == NULL)
	{
		fprintf(stderr, "lsregister: %s: %s\n", path, describe_status(paramErr));
		return 1;
	}
	status = LSRegisterURL(url, update);
	CFRelease(url);
	if (status != noErr)
	{
		fprintf(stderr, "lsregister: %s: %s (%d)\n", path, describe_status(status), (int) status);
		return 1;
	}
	if (verbose)
		printf("registered %s\n", absolute);
	return 0;
}

static int has_suffix_app(const char *name)
{
	size_t length = strlen(name);

	return length > 4 && strcasecmp(name + length - 4, ".app") == 0;
}

// Registers every application bundle at or below root; a root that is itself a bundle (it has
// Contents/Info.plist) is registered whatever its name. Fails if there is nothing to register.
static int register_tree(const char *given, Boolean update, Boolean verbose)
{
	char root[PATH_MAX], plist[PATH_MAX];
	char *roots[2] = { root, NULL };
	size_t length = strlen(given);
	struct stat st;
	FTS *fts;
	FTSENT *entry;
	int failed = 0, found = 0;

	if (length >= sizeof(root))
	{
		fprintf(stderr, "lsregister: %s: path too long\n", given);
		return 1;
	}
	memcpy(root, given, length + 1);
	while (length > 1 && root[length - 1] == '/')
		root[--length] = 0;
	if (stat(root, &st) != 0)
	{
		fprintf(stderr, "lsregister: %s: %s\n", given, strerror(errno));
		return 1;
	}
	if (snprintf(plist, sizeof(plist), "%s/Contents/Info.plist", root) < (int) sizeof(plist) && access(plist, F_OK) == 0 && !has_suffix_app(root))
	{
		found++;
		failed |= register_bundle(root, update, verbose);
	}
	fts = fts_open(roots, FTS_PHYSICAL | FTS_COMFOLLOW | FTS_NOCHDIR, NULL);
	if (fts == NULL)
	{
		perror("lsregister: fts_open");
		return 1;
	}
	while ((entry = fts_read(fts)) != NULL)
	{
		if (entry->fts_info == FTS_D && has_suffix_app(entry->fts_path))
		{
			found++;
			failed |= register_bundle(entry->fts_path, update, verbose);
		}
		else if (entry->fts_info == FTS_DNR || entry->fts_info == FTS_ERR)
		{
			fprintf(stderr, "lsregister: %s: skipped: %s\n", entry->fts_path, strerror(entry->fts_errno));
			failed = 1;
		}
	}
	fts_close(fts);
	if (found == 0)
	{
		fprintf(stderr, "lsregister: %s: no application bundles found\n", root);
		return 1;
	}
	return failed;
}

static int dump_database(void)
{
	sqlite3 *db = NULL;
	sqlite3_stmt *statement = NULL;
	int rc;

	rc = sqlite3_open_v2(LS_DATABASE_PATH, &db, SQLITE_OPEN_READONLY, NULL);
	if (rc == SQLITE_OK)
		sqlite3_busy_timeout(db, 2000);
	if (rc == SQLITE_OK)
		rc = sqlite3_prepare_v2(db, "select path, bundle_id, package_type from bundle order by path", -1, &statement, NULL);
	if (rc != SQLITE_OK)
	{
		fprintf(stderr, "lsregister: cannot read %s: %s\n", LS_DATABASE_PATH, sqlite3_errmsg(db));
		sqlite3_close(db);
		return 1;
	}
	while ((rc = sqlite3_step(statement)) == SQLITE_ROW)
	{
		const unsigned char *type = sqlite3_column_text(statement, 2);

		printf("%s\t%s\t%s\n", sqlite3_column_text(statement, 0), sqlite3_column_text(statement, 1),
			type != NULL ? (const char *) type : "-");
	}
	if (rc != SQLITE_DONE)
		fprintf(stderr, "lsregister: reading %s failed: %s\n", LS_DATABASE_PATH, sqlite3_errmsg(db));
	sqlite3_finalize(statement);
	sqlite3_close(db);
	return rc == SQLITE_DONE ? 0 : 1;
}

int main(int argc, char *argv[])
{
	Boolean update = false, recurse = false, verbose = false, dump = false;
	const char *unregister_path = NULL;
	const char **paths = calloc(argc + 1, sizeof(char *));
	int npaths = 0, status = 0;

	if (paths == NULL)
	{
		perror("lsregister");
		return 1;
	}
	for (int i = 1; i < argc; i++)
	{
		const char *arg = argv[i];

		if (strcmp(arg, "-f") == 0)
			update = true;
		else if (strcmp(arg, "-R") == 0)
			recurse = true;
		else if (strcmp(arg, "-v") == 0)
			verbose = true;
		else if (strcmp(arg, "-trusted") == 0)
			;
		else if (strcmp(arg, "-dump") == 0)
			dump = true;
		else if (strcmp(arg, "-h") == 0)
		{
			usage(stdout);
			return 0;
		}
		else if (strcmp(arg, "-u") == 0)
		{
			if (++i == argc)
			{
				fprintf(stderr, "lsregister: -u needs a path\n");
				usage(stderr);
				return EXIT_USAGE;
			}
			unregister_path = argv[i];
		}
		else if (arg[0] == '-' && arg[1] != 0)
		{
			fprintf(stderr, "lsregister: unknown option %s\n", arg);
			usage(stderr);
			return EXIT_USAGE;
		}
		else
			paths[npaths++] = arg;
	}

	if ((dump + (unregister_path != NULL) + (npaths > 0)) != 1)
	{
		usage(stderr);
		return EXIT_USAGE;
	}

	if (dump)
		return dump_database();
	if (unregister_path != NULL)
	{
		fprintf(stderr, "lsregister: -u %s: not supported: launchservicesd has no unregister request\n", unregister_path);
		return 1;
	}
	for (int i = 0; i < npaths; i++)
		status |= recurse ? register_tree(paths[i], update, verbose) : register_bundle(paths[i], update, verbose);
	free(paths);
	return status;
}
