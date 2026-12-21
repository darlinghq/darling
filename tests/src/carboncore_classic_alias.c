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

static AliasHandle makeClassicAlias(const char *targetName)
{
	const char carbonPath[] = "Old Disk:Moved Folder:target.3df";
	const size_t carbonLength = sizeof(carbonPath) - 1;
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
	put16(bytes, 130, 1);
	put16(bytes, 132, 1);
	put16(bytes, 150, 2);
	put16(bytes, 152, (unsigned)carbonLength);
	memcpy(bytes + 154, carbonPath, carbonLength);
	put16(bytes, 154 + carbonPadded, 0xffff);
	return alias;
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

	AliasHandle alias = makeClassicAlias("target.3df");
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

	unlink(originPath);
	unlink(targetPath);
	rmdir(directory);
	return failures;
}
