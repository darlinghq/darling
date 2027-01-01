// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static OSErr callbackError;
static void recordError(OSErr error) { callbackError = error; }

int main(void)
{
	ResErrUPP callback = NewResErrUPP(recordError);
	InvokeResErrUPP(resNotFound, callback);
	DisposeResErrUPP(callback);
	CHECK(callbackError == resNotFound);
	MacLoadResource(NULL);
	CHECK(ResError() == resNotFound);

	char directory[] = "/tmp/carbon-res.XXXXXX";
	CHECK(mkdtemp(directory));
	char filename[256];
	snprintf(filename, sizeof(filename), "%s/r", directory);
	FSRef folder;
	HFSUniStr255 ignored;
	CHECK(FSPathMakeRef((const UInt8*) directory, &folder, NULL) == noErr);
	FSSpec spec;
	short volume;
	SInt32 dirID;
	FSCatalogInfo catalog;
	CHECK(FSGetCatalogInfo(&folder, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, &ignored, NULL, NULL) == noErr);
	volume = catalog.volume;
	dirID = catalog.nodeID;
	CHECK(FSMakeFSSpec(volume, dirID, (ConstStringPtr) "\001r", &spec) == fnfErr);
	FSpCreateResFile(&spec, 0, 0, smSystemScript);
	CHECK(ResError() == noErr);

	SInt16 before = CurResFile(), refNum, found;
	Boolean inChain = true;
	CHECK(!FSpResourceFileAlreadyOpen(&spec, &inChain, &found));
	CHECK(FSpOpenOrphanResFile(&spec, fsRdPerm, &refNum) == noErr);
	CHECK(CurResFile() == before);
	CHECK(FSpResourceFileAlreadyOpen(&spec, &inChain, &found) && !inChain && found == refNum);
	CloseResFile(refNum);
	CHECK(!FSpResourceFileAlreadyOpen(&spec, &inChain, &found));
	CHECK(unlink(filename) == 0);
	CHECK(rmdir(directory) == 0);
	return 0;
}
