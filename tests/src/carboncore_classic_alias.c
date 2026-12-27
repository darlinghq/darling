/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#include <Carbon/Carbon.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		fprintf(stderr, "FAIL: %s\n", message); \
		failures++; \
	} \
} while (0)

static void put16(unsigned char *bytes, size_t offset, unsigned value)
{
	bytes[offset] = (unsigned char)(value >> 8);
	bytes[offset + 1] = (unsigned char)value;
}

static int resolvesTo(AliasHandle alias, const FSSpec *from, const FSRef *targetRef)
{
	FSSpec spec;
	FSRef ref;
	Boolean changed;
	const int ok = alias && ResolveAlias(from, alias, &spec, &changed) == noErr
		&& FSpMakeFSRef(&spec, &ref) == noErr && FSCompareFSRefs(&ref, targetRef) == noErr;
	if (alias)
		DisposeHandle((Handle)alias);
	return ok;
}

static int resolveFails(AliasHandle alias, const FSSpec *from)
{
	FSSpec spec;
	Boolean changed;
	const int failed = alias && ResolveAlias(from, alias, &spec, &changed) != noErr;
	if (alias)
		DisposeHandle((Handle)alias);
	return failed;
}

static AliasHandle makeClassicAliasOfLength(const char *targetName, const char *carbonPath, size_t carbonLength, int levelsFrom, int levelsTo)
{
	const size_t carbonPadded = (carbonLength + 1) & ~(size_t)1;
	const size_t size = 150 + 4 + carbonPadded + 4;
	AliasHandle alias = (AliasHandle)NewHandleClear((Size)size);
	if (!alias || !*alias)
		return NULL;
	unsigned char *bytes = (unsigned char *)*alias;
	put16(bytes, 4, (unsigned)size);
	put16(bytes, 6, 2);
	bytes[50] = (unsigned char)strlen(targetName);
	memcpy(bytes + 51, targetName, bytes[50]);
	put16(bytes, 130, (unsigned)levelsFrom);
	put16(bytes, 132, (unsigned)levelsTo);
	put16(bytes, 150, 2);
	put16(bytes, 152, (unsigned)carbonLength);
	memcpy(bytes + 154, carbonPath, carbonLength);
	put16(bytes, 154 + carbonPadded, 0xffff);
	return alias;
}

static AliasHandle makeClassicAlias(const char *targetName, const char *carbonPath, int levelsFrom, int levelsTo)
{
	return makeClassicAliasOfLength(targetName, carbonPath, strlen(carbonPath), levelsFrom, levelsTo);
}

int main(void)
{
	char directory[] = "/tmp/darling-classic-alias-XXXXXX";
	char originPath[256], targetPath[256];
	CHECK(mkdtemp(directory) != NULL, "temporary directory is created");
	if (failures)
		return failures;
	snprintf(originPath, sizeof(originPath), "%s/origin.skeleton", directory);
	snprintf(targetPath, sizeof(targetPath), "%s/target.3df", directory);
	int originFD = open(originPath, O_CREAT | O_WRONLY, 0600);
	int targetFD = open(targetPath, O_CREAT | O_WRONLY, 0600);
	CHECK(originFD >= 0 && targetFD >= 0, "test files are created");
	if (originFD >= 0)
		close(originFD);
	if (targetFD >= 0)
		close(targetFD);

	FSRef originRef, targetRef, resolvedRef;
	FSSpec originSpec, resolvedSpec;
	CHECK(FSPathMakeRef((const UInt8 *)originPath, &originRef, NULL) == noErr,
		"origin has an FSRef");
	CHECK(FSPathMakeRef((const UInt8 *)targetPath, &targetRef, NULL) == noErr,
		"target has an FSRef");
	CHECK(FSGetCatalogInfo(&originRef, kFSCatInfoNone, NULL, NULL, &originSpec, NULL) == noErr,
		"origin has an FSSpec");

	AliasHandle alias = makeClassicAlias("target.3df", "Old Disk:Moved Folder:target.3df", 1, 1);
	CHECK(alias != NULL, "classic alias record is allocated");
	Boolean changed = true;
	const Boolean resolved = alias && ResolveAlias(&originSpec, alias, &resolvedSpec, &changed) == noErr;
	CHECK(resolved,
		"ResolveAlias resolves a moved classic alias relative to its source");
	CHECK(!changed, "resolving the classic alias does not rewrite it");
	CHECK(resolved && FSpMakeFSRef(&resolvedSpec, &resolvedRef) == noErr
		&& FSCompareFSRefs(&resolvedRef, &targetRef) == noErr,
		"resolved classic alias names the target");
	if (alias)
		DisposeHandle((Handle)alias);

	// The names of an HFS path may hold a slash, which the BSD names store as a colon. An alias record holds them in Mac OS Roman
	// (byte 8E is e with an acute accent), except that macOS writes a non-ASCII path in UTF-8 and other writers the name too.
	const struct { const char *label, *hfsFolder, *bsdFolder, *hfsFile, *bsdFile, *targetName; } names[] = {
		{ "plain", "Plain Folder", "Plain Folder", "plain.3df", "plain.3df", "plain.3df" },
		{ "slashes", "In/Out", "In:Out", "tar/get.3df", "tar:get.3df", "tar/get.3df" },
		{ "Mac OS Roman", "Caf\x8e", "Caf\xc3\xa9", "r\x8esum\x8e.3df", "r\xc3\xa9sum\xc3\xa9.3df", "r\x8esum\x8e.3df" },
		{ "UTF-8 path", "Th\xc3\xa9", "Th\xc3\xa9", "\xc3\xa9t\xc3\xa9.3df", "\xc3\xa9t\xc3\xa9.3df", "\x8et\x8e.3df" },
		{ "copyright sign", "Disk\xa9", "Disk\xc2\xa9", "\xa9.3df", "\xc2\xa9.3df", "\xa9.3df" },
		{ "UTF-8", "Na\xc3\xafve", "Na\xc3\xafve", "Caf\xc3\xa9.3df", "Caf\xc3\xa9.3df", "Caf\xc3\xa9.3df" },
	};
	HFSUniStr255 volumeName;
	char volume[256] = "";
	CHECK(FSGetVolumeInfo(-100, 0, NULL, kFSVolInfoNone, NULL, &volumeName, NULL) == noErr, "startup volume has a name");
	for (int i = 0; i < volumeName.length && i < 255; i++)
		volume[i] = (char)volumeName.unicode[i];
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		char folder[300], file[400], relative[300], absolute[600], message[100];
#define CHECK_NAMES(condition, what) do { \
	snprintf(message, sizeof(message), "%s (%s names)", what, names[i].label); \
	CHECK(condition, message); \
} while (0)
		snprintf(folder, sizeof(folder), "%s/%s", directory, names[i].bsdFolder);
		snprintf(file, sizeof(file), "%s/%s", folder, names[i].bsdFile);
		CHECK(mkdir(folder, 0700) == 0, "folder is created");
		const int fd = open(file, O_CREAT | O_WRONLY, 0600);
		CHECK(fd >= 0, "file in the folder is created");
		if (fd >= 0)
			close(fd);
		FSRef ref;
		CHECK(FSPathMakeRef((const UInt8 *)file, &ref, NULL) == noErr, "file in the folder has an FSRef");

		snprintf(relative, sizeof(relative), "Old Disk:%s:%s", names[i].hfsFolder, names[i].hfsFile);
		CHECK_NAMES(resolvesTo(makeClassicAlias(names[i].targetName, relative, 1, 2), &originSpec, &ref),
			"relative classic alias resolves");

		// no HFS path: the target's name is all there is, next to the source file
		FSSpec fileSpec;
		CHECK(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &fileSpec, NULL) == noErr, "file in the folder has an FSSpec");
		CHECK_NAMES(resolvesTo(makeClassicAlias(names[i].targetName, "", 1, 1), &fileSpec, &ref),
			"classic alias with a target name only resolves");

		// no relative levels: only the absolute HFS path can find the file
		snprintf(absolute, sizeof(absolute), "%s%s:%s:%s", volume, directory, names[i].hfsFolder, names[i].hfsFile);
		for (char *c = absolute; *c; c++)
			if (*c == '/' && c < absolute + strlen(volume) + strlen(directory))
				*c = ':';
		CHECK_NAMES(resolvesTo(makeClassicAlias(names[i].targetName, absolute, -1, -1), NULL, &ref),
			"absolute classic alias resolves");

		AliasHandle minimal = NULL;
		CHECK_NAMES(NewAliasMinimalFromFullPath((short)strlen(absolute), absolute, NULL, NULL, &minimal) == noErr
			&& resolvesTo(minimal, NULL, &ref),
			"alias from a full path resolves");
#undef CHECK_NAMES

		unlink(file);
		rmdir(folder);
	}

	// The mac_alias library puts a zero byte after the colons between the names. One inside a name must not cut the path there.
	char folder[300], file[400], path[600];
	snprintf(folder, sizeof(folder), "%s/Folder", directory);
	snprintf(file, sizeof(file), "%s/file.3df", folder);
	CHECK(mkdir(folder, 0700) == 0, "folder is created");
	const int fd = open(file, O_CREAT | O_WRONLY, 0600);
	CHECK(fd >= 0, "file in the folder is created");
	if (fd >= 0)
		close(fd);
	FSRef ref;
	CHECK(FSPathMakeRef((const UInt8 *)file, &ref, NULL) == noErr, "file in the folder has an FSRef");

	size_t length = (size_t)snprintf(path, sizeof(path), "Old Disk:Folder:%cfile.3df", 0);
	CHECK(resolvesTo(makeClassicAliasOfLength("file.3df", path, length, 1, 2), &originSpec, &ref),
		"relative classic alias with a zero byte after a colon resolves");
	length = (size_t)snprintf(path, sizeof(path), "Old Disk:Folder%cx:file.3df", 0);
	CHECK(resolveFails(makeClassicAliasOfLength("file.3df", path, length, 1, 2), &originSpec),
		"relative classic alias with a zero byte inside a name does not resolve");

	// a writer may store the C terminator with the path, in the HFS path (tag 2) or the POSIX one (tag 18)
	static const char ended[] = "Old Disk:Folder:file.3df";
	CHECK(resolvesTo(makeClassicAliasOfLength("file.3df", ended, sizeof(ended), 1, 2), &originSpec, &ref),
		"relative classic alias with a path ending in a zero byte resolves");
	AliasHandle posix = makeClassicAliasOfLength("file.3df", file, strlen(file) + 1, -1, -1);
	if (posix)
		put16((unsigned char *)*posix, 150, 18);
	CHECK(resolvesTo(posix, &originSpec, &ref), "classic alias with a POSIX path ending in a zero byte resolves");

	const size_t prefix = strlen(volume) + strlen(directory);
	FSRef rootRef;
	CHECK(FSPathMakeRef((const UInt8 *)"/", &rootRef, NULL) == noErr, "startup volume has an FSRef");
	length = (size_t)snprintf(path, sizeof(path), "%s:%c", volume, 0);
	CHECK(resolvesTo(makeClassicAliasOfLength("", path, length, -1, -1), NULL, &rootRef),
		"classic alias to a volume with a path ending in a zero byte resolves");

	length = (size_t)snprintf(path, sizeof(path), "%s%s:Folder:%cfile.3df", volume, directory, 0);
	for (char *c = path; c < path + prefix; c++)
		if (*c == '/')
			*c = ':';
	AliasHandle cut = NULL;
	CHECK(NewAliasMinimalFromFullPath((short)length, path, NULL, NULL, &cut) != noErr && !cut,
		"alias from a full path with a zero byte inside is not made");
	if (cut)
		DisposeHandle((Handle)cut);
	for (int inside = 0; inside < 2; inside++) {
		length = (size_t)(inside ? snprintf(path, sizeof(path), "%s%s:Folder%cx:file.3df", volume, directory, 0)
			: snprintf(path, sizeof(path), "%s%s:%cFolder:%cfile.3df", volume, directory, 0, 0));
		for (char *c = path; c < path + prefix; c++)
			if (*c == '/')
				*c = ':';
		AliasHandle absolute = makeClassicAliasOfLength("file.3df", path, length, -1, -1);
		if (inside)
			CHECK(resolveFails(absolute, NULL), "absolute classic alias with a zero byte inside a name does not resolve");
		else
			CHECK(resolvesTo(absolute, NULL, &ref), "absolute classic alias with a zero byte after a colon resolves");
	}
	unlink(file);
	rmdir(folder);

	unlink(originPath);
	unlink(targetPath);
	rmdir(directory);
	return failures;
}
