// Copyright (C) 2026 Lubos Dolezel
//
// The Resource Manager reports the result of each call in ResError(): a successful AddResource leaves noErr there, also
// after a call that failed (a Get1NamedResource that found nothing leaves resNotFound), and an AddResource that fails (the handle
// is a resource's already) reports addResFailed. (Resource Manager Reference: AddResource, ResError.)
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	char dir[] = "/tmp/resource_manager_add_error.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	FSRef parent;
	FSCatalogInfo cat;
	CHECK(FSPathMakeRef((const UInt8*) dir, &parent, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&parent, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) == noErr);
	Str255 fileName = { 4, 'r', 's', 'r', 'c' };
	HCreateResFile(cat.volume, (SInt32) cat.nodeID, fileName);
	CHECK(ResError() == noErr);
	ResFileRefNum refNum = HOpenResFile(cat.volume, (SInt32) cat.nodeID, fileName, fsRdWrPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);

	Str255 nothing = { 7, 'n', 'o', 't', 'h', 'i', 'n', 'g' };
	CHECK(Get1NamedResource('TEST', nothing) == NULL);
	CHECK(ResError() == resNotFound);

	Handle data = NewHandle(4);
	CHECK(data != NULL);
	memcpy(*data, "abcd", 4);
	Str255 noName = { 0 };
	AddResource(data, 'TEST', 128, noName);
	CHECK(ResError() == noErr);
	Handle found = Get1Resource('TEST', 128);
	CHECK(found != NULL && ResError() == noErr);

	AddResource(data, 'TEST', 129, noName);
	CHECK(ResError() == addResFailed);

	CloseResFile(refNum);
	char path[600];
	snprintf(path, sizeof(path), "%s/rsrc", dir);
	unlink(path);
	rmdir(dir);
	printf(g_failures == 0 ? "PASS\n" : "FAIL\n");
	return g_failures != 0;
}
