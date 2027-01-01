/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// HGetState() reports the resource bit (bit 5) for a handle that the Resource Manager keeps (Inside Macintosh: Memory,
// "HGetState"): a program uses it to choose between ReleaseResource() and DisposeHandle().

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(what, cond) \
	do { if (!(cond)) { printf("FAIL: %s (line %d)\n", what, __LINE__); failures++; } } while (0)

static int isResource(Handle h)
{
	return h && (HGetState(h) & 0x20) != 0;
}

int main(void)
{
	char file_name[32], path[48];
	UniChar name[32];
	int length, i;
	HFSUniStr255 fork;
	FSRef dir, ref;
	ResFileRefNum file = -1;
	Handle h;
	OSStatus err;

	// one file a process: the builds of the architectures run at the same time
	length = snprintf(file_name, sizeof(file_name), "rhstest-%d", (int) getpid());
	for (i = 0; i < length; i++)
		name[i] = file_name[i];
	snprintf(path, sizeof(path), "/tmp/%s", file_name);
	unlink(path);
	FSGetResourceForkName(&fork);
	FSPathMakeRef((const UInt8*) "/tmp", &dir, NULL);
	err = FSCreateResourceFile(&dir, length, name, kFSCatInfoNone, NULL, fork.length, fork.unicode, &ref, NULL);
	if (!err)
		err = FSOpenResourceFile(&ref, fork.length, fork.unicode, fsRdWrPerm, &file);
	if (err)
	{
		printf("FAIL: cannot make a resource file (%d)\n", (int) err);
		return 1;
	}

	h = NewHandle(8);
	memcpy(*h, "resource", 8);
	CHECK("a new handle is not a resource", !isResource(h));
	AddResource(h, 'TEST', 128, "\p");
	CHECK("an added handle is one", isResource(h));
	UpdateResFile(file);
	ReleaseResource(h);

	h = Get1Resource('TEST', 128);
	CHECK("a loaded resource", isResource(h));
	HLock(h);
	CHECK("locked, it still is", (HGetState(h) & 0xa0) == 0xa0);
	HUnlock(h);
	DetachResource(h);
	CHECK("detached, it is not", h && !isResource(h));
	DisposeHandle(h);

	SetResLoad(false);
	h = Get1Resource('TEST', 128);
	SetResLoad(true);
	LoadResource(h);
	CHECK("a resource loaded later", isResource(h));
	RemoveResource(h);
	CHECK("removed, it is not", h && !isResource(h));
	DisposeHandle(h);

	CloseResFile(file);
	unlink(path);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
