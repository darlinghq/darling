// Copyright (C) 2026 Lubos Dolezel
//
// AddResource and SetResInfo with a NULL name. The reference asks for an empty string when a resource has no name; macOS 26.7.3 takes
// NULL from AddResource as no name and from SetResInfo as "keep the name" (black-box observation).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (ResError %d)\n", __LINE__, #cond, (int) ResError()); failures++; } } while (0)

int main(void)
{
	char path[] = "/tmp/resource_null_name_XXXXXX";
	close(mkstemp(path));
	FSRef ref;
	HFSUniStr255 fork;
	ResFileRefNum file = -1;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	FSGetResourceForkName(&fork);
	CHECK(FSCreateResourceFork(&ref, fork.length, fork.unicode, 0) == noErr);
	CHECK(FSOpenResourceFile(&ref, fork.length, fork.unicode, fsRdWrPerm, &file) == noErr);

	Handle resource = NewHandle(4);
	AddResource(resource, 'TEST', 128, NULL);
	CHECK(ResError() == noErr);

	ResID id = 0;
	ResType type = 0;
	Str255 name;
	name[0] = 9;
	GetResInfo(resource, &id, &type, name);
	CHECK(ResError() == noErr && id == 128 && type == 'TEST' && name[0] == 0);

	static const unsigned char abc[] = { 3, 'a', 'b', 'c' };
	SetResInfo(resource, 128, abc);
	CHECK(ResError() == noErr);
	SetResInfo(resource, 129, NULL);
	CHECK(ResError() == noErr);
	GetResInfo(resource, &id, &type, name);
	CHECK(id == 129 && name[0] == 3 && memcmp(name, abc, 4) == 0);

	CloseResFile(file);
	unlink(path);
	if (failures)
		return 1;
	printf("PASS resource_manager_null_name\n");
	return 0;
}
