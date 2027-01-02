// CFLAGS: -framework CoreServices
// Copyright (C) 2026 Lubos Dolezel
//
// FSCreateResourceFile, FSCreateResourceFork and DetermineIfPathIsEnclosedByFolder. The results are those of macOS
// 26.7.3 (black-box observation), except that macOS 26.7.3 reports some paths that are not enclosed with an error;
// here they are reported as not enclosed, as documented. Prints OK, or the failures with a non-zero status.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <fcntl.h>
#include <unistd.h>

static int failures;

static void expect(long got, long want, const char* what)
{
	if (got != want)
	{
		printf("FAIL: %s: %ld, expected %ld\n", what, got, want);
		failures++;
	}
}

static long dataSize(const char* path)
{
	struct stat st;
	return stat(path, &st) == 0 ? (long) st.st_size : -1;
}

static long resourceSize(const char* path)
{
	return (long) getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0);
}

int main(void)
{
	char dir[] = "/tmp/create_resource_file.XXXXXX";
	char path[1024], inner[1024], missing[1024];
	FSRef dirRef, ref;
	HFSUniStr255 rsrc;
	UniChar a = 'a', b = 'b', bad[] = {'f', 'o', 'o'};
	ResFileRefNum refNum = -1;

	if (!mkdtemp(dir) || FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) != noErr)
		return 2;
	FSGetResourceForkName(&rsrc);

	// the resource fork
	expect(FSCreateResourceFile(&dirRef, 1, &a, kFSCatInfoNone, NULL, rsrc.length, rsrc.unicode, &ref, NULL), noErr,
		"create with a resource fork");
	snprintf(path, sizeof(path), "%s/a", dir);
	expect(dataSize(path), 0, "data fork left empty");
	expect(resourceSize(path), 286, "resource map in the resource fork");
	expect(FSOpenResourceFile(&ref, rsrc.length, rsrc.unicode, fsRdWrPerm, &refNum), noErr, "open it");
	if (refNum > 0)
		CloseResFile(refNum);
	expect(FSCreateResourceFile(&dirRef, 1, &a, kFSCatInfoNone, NULL, rsrc.length, rsrc.unicode, NULL, NULL), dupFNErr,
		"create again");
	expect(FSCreateResourceFork(&ref, rsrc.length, rsrc.unicode, 0), errFSForkExists, "fork exists");

	// the data fork
	expect(FSCreateResourceFile(&dirRef, 1, &b, kFSCatInfoNone, NULL, 0, NULL, &ref, NULL), noErr,
		"create with a data fork map");
	snprintf(path, sizeof(path), "%s/b", dir);
	expect(dataSize(path), 286, "resource map in the data fork");
	expect(resourceSize(path), -1, "no resource fork");
	expect(FSCreateResourceFork(&ref, 0, NULL, 0), errFSForkExists, "data fork exists");
	expect(FSCreateResourceFork(&ref, rsrc.length, rsrc.unicode, 0), noErr, "add the resource fork");
	expect(resourceSize(path), 286, "added resource fork");

	expect(FSCreateResourceFork(&ref, 3, bad, 0), errFSBadForkName, "unknown fork name");
	expect(FSCreateResourceFork(&dirRef, rsrc.length, rsrc.unicode, 0), errFSBadForkName, "a directory");
	expect(FSCreateResourceFile(&dirRef, 0, &b, kFSCatInfoNone, NULL, 0, NULL, NULL, NULL), errFSMissingName,
		"no name");

	// enclosing folders
	Boolean inside = false;
	const char* home = getenv("HOME");
	snprintf(path, sizeof(path), "%s/Library", home);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/Library/Preferences", home);
	mkdir(path, 0755);
	snprintf(inner, sizeof(inner), "%s/enclosed_test", path);
	snprintf(missing, sizeof(missing), "%s/enclosed_test_missing", path);
	close(open(inner, O_CREAT | O_WRONLY, 0600));
	unlink(missing);

	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) inner, false, &inside),
		noErr, "file in the folder");
	expect(inside, true, "file is enclosed");
	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) path, false, &inside),
		noErr, "the folder itself");
	expect(inside, false, "the folder is not enclosed by itself");
	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) dir, false, &inside),
		noErr, "a path elsewhere");
	expect(inside, false, "elsewhere is not enclosed");
	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) missing, false, &inside),
		fnfErr, "missing leaf");
	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) missing, true, &inside),
		noErr, "missing leaf allowed");
	expect(inside, true, "missing leaf is enclosed");
	expect(DetermineIfPathIsEnclosedByFolder(kUserDomain, kPreferencesFolderType, (const UInt8*) "Library", false,
		&inside), fnfErr, "relative path");
	unlink(inner);

	snprintf(path, sizeof(path), "rm -rf %s", dir);
	system(path);
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
