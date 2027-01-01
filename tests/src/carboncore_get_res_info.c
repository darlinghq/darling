// Copyright (C) 2026 Lubos Dolezel
//
// GetResInfo: the ID, the type and the name of a resource, and resNotFound for a handle that is not one (Resource Manager Reference).
// Not documented, observed black-box on macOS 10.14.4 (i386): each of the three results may be NULL, and for a handle that is not a
// resource (or a NULL handle) the ID is -1, the type 0 and the name empty.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// A resource file with one resource: 'TEST' 128 "Alpha"
static const unsigned char kFile[] = {
	0,0,0,16, 0,0,0,24, 0,0,0,8, 0,0,0,56,
	0,0,0,4, 'D','A','T','A',
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,28, 0,50,
	0,0, 'T','E','S','T', 0,0, 0,10,
	0,128, 0,0, 0, 0,0,0, 0,0,0,0,
	5, 'A','l','p','h','a'
};

int main(void)
{
	char path[] = "/tmp/getresinfoXXXXXX";
	FSRef file;
	ResFileRefNum ref = kResFileNotOpened;
	int fd = mkstemp(path);

	if (fd < 0 || write(fd, kFile, sizeof kFile) != sizeof kFile)
		return 2;
	close(fd);
	CHECK(FSPathMakeRef((const UInt8 *) path, &file, NULL) == noErr);
	CHECK(FSOpenResourceFile(&file, 0, NULL, fsRdPerm, &ref) == noErr);
	UseResFile(ref);

	Handle resource = Get1Resource('TEST', 128);
	CHECK(resource != NULL);
	for (int which = 0; which < 8; which++) {
		ResID id = 77;
		ResType type = 1;
		Str255 name = { 1, '?' };

		GetResInfo(resource, which & 1 ? &id : NULL, which & 2 ? &type : NULL, which & 4 ? name : NULL);
		CHECK(ResError() == noErr);
		CHECK(id == (which & 1 ? 128 : 77));
		CHECK(type == (which & 2 ? 'TEST' : 1));
		CHECK(which & 4 ? name[0] == 5 && memcmp(name + 1, "Alpha", 5) == 0 : name[0] == 1 && name[1] == '?');
	}

	Handle other[] = { NewHandle(4), NULL };
	for (int i = 0; i < 2; i++) {
		ResID id = 77;
		ResType type = 1;
		Str255 name = { 1, '?' };

		GetResInfo(other[i], &id, &type, name);
		CHECK(ResError() == resNotFound);
		CHECK(id == -1 && type == 0 && name[0] == 0);
	}
	DisposeHandle(other[0]);
	CloseResFile(ref);
	unlink(path);
	if (g_failures == 0)
		printf("PASS carboncore_get_res_info\n");
	return g_failures != 0;
}
