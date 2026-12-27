// Copyright (C) 2026 Lubos Dolezel
//
// What ResError() holds after a Resource Manager lookup that finds nothing. GetResource and Get1Resource give NULL and leave
// noErr there, also after an earlier failure, so a program has to check the handle (Inside Macintosh: More Macintosh
// Toolbox, "Resource Manager"). The lookups by name and by index report resNotFound. Observed on macOS 10.14.4 and 27.3,
// with SetResLoad(true) and SetResLoad(false) alike.
//
// Classic programs, which LaunchCFMApp switches on with _ResourceManagerSetClassicLookupErrors, get the classic rule instead:
// resNotFound from GetResource and Get1Resource when the type is there without the ID, noErr only when no file searched has
// the type (Inside Macintosh volume I, p. I-119; More Macintosh Toolbox, pp. 1-73 and 1-74).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _ResourceManagerSetClassicLookupErrors(Boolean classic);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const unsigned char kName[] = "\003one";
static const unsigned char kOtherName[] = "\003two";

// leaves resNotFound standing
static void earlierFailure(void)
{
	Get1NamedResource('Zq9!', kOtherName);
}

#define LOOKUP(call, error) do { earlierFailure(); CHECK((call) == NULL); CHECK(ResError() == (error)); } while (0)

static void lookups(OSErr missingID)
{
	// a type no open file has, then a type that is there without the ID, name or index
	LOOKUP(GetResource('Zq8?', 1), noErr);
	LOOKUP(GetResource('Zq9!', 500), missingID);
	LOOKUP(Get1Resource('Zq8?', 1), noErr);
	LOOKUP(Get1Resource('Zq9!', 500), missingID);
	LOOKUP(GetNamedResource('Zq8?', kName), resNotFound);
	LOOKUP(GetNamedResource('Zq9!', kOtherName), resNotFound);
	LOOKUP(Get1NamedResource('Zq8?', kName), resNotFound);
	LOOKUP(Get1NamedResource('Zq9!', kOtherName), resNotFound);
	LOOKUP(GetIndResource('Zq8?', 1), resNotFound);
	LOOKUP(GetIndResource('Zq9!', 2), resNotFound);
	LOOKUP(GetIndResource('Zq9!', 0), resNotFound);
	LOOKUP(Get1IndResource('Zq8?', 1), resNotFound);
	LOOKUP(Get1IndResource('Zq9!', 2), resNotFound);
	LOOKUP(Get1IndResource('Zq9!', 0), resNotFound);
	earlierFailure();
	CHECK(GetResource('Zq9!', 129) != NULL);
	CHECK(ResError() == noErr);
	earlierFailure();
	CHECK(GetIndResource('Zq9!', 1) != NULL);
	CHECK(ResError() == noErr);
}

int main(void)
{
	char path[] = "/tmp/resource_manager_lookup.XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);

	FSRef ref;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSCreateResourceFork(&ref, 0, NULL, 0) == noErr);
	ResFileRefNum refNum = -1;
	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &refNum) == noErr);

	Handle data = NewHandle(4);
	memcpy(*data, "abcd", 4);
	AddResource(data, 'Zq9!', 129, kName);
	CHECK(ResError() == noErr);
	WriteResource(data);

	lookups(noErr);
	SetResLoad(false);
	lookups(noErr);
	SetResLoad(true);
	_ResourceManagerSetClassicLookupErrors(true);
	lookups(resNotFound);
	SetResLoad(false);
	lookups(resNotFound);
	SetResLoad(true);

	CloseResFile(refNum);
	unlink(path);
	printf(g_failures == 0 ? "PASS resource_manager_lookup_errors\n" : "FAIL resource_manager_lookup_errors\n");
	return g_failures != 0;
}
