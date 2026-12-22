// Copyright (C) 2026 Lubos Dolezel
//
// Opening a folder as a file with the old File Manager calls (FSpOpenDF, FSpOpenRF, PBHOpenDFSync, PBHOpenRFSync, PBHOpenSync):
// a folder has no fork, and the answer is fnfErr (observed on macOS 10.14.4, i386). Build for i386.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSErr spec_of(const char* path, FSSpec* spec)
{
	FSRef ref;
	Boolean isDir;

	OSStatus err = FSPathMakeRef((const UInt8*) path, &ref, &isDir);
	if (err != noErr)
		return (OSErr) err;
	return (OSErr) FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, spec, NULL);
}

int main(void)
{
	char root[] = "/tmp/fm-open-dir-XXXXXX";
	char sub[128], file[128];

	if (!mkdtemp(root)) {
		printf("FAIL: mkdtemp\n");
		return 1;
	}
	snprintf(sub, sizeof sub, "%s/sub", root);
	snprintf(file, sizeof file, "%s/file", root);
	mkdir(sub, 0755);
	FILE* f = fopen(file, "w");
	fputs("x", f);
	fclose(f);

	FSSpec dir, plain;
	CHECK(spec_of(sub, &dir) == noErr);
	CHECK(spec_of(file, &plain) == noErr);

	short ref = 0;
	CHECK(FSpOpenDF(&plain, fsRdPerm, &ref) == noErr);
	if (ref)
		FSClose(ref);

	// the folder: fnfErr from each open call
	CHECK(FSpOpenDF(&dir, fsRdPerm, &ref) == fnfErr);
	CHECK(FSpOpenRF(&dir, fsRdPerm, &ref) == fnfErr);

	HParamBlockRec pb;
	memset(&pb, 0, sizeof pb);
	pb.fileParam.ioNamePtr = dir.name;
	pb.fileParam.ioVRefNum = dir.vRefNum;
	pb.fileParam.ioDirID = dir.parID;
	pb.ioParam.ioPermssn = fsRdPerm;
	CHECK(PBHOpenDFSync(&pb) == fnfErr);
	CHECK(pb.fileParam.ioResult == fnfErr);
	memset(&pb, 0, sizeof pb);
	pb.fileParam.ioNamePtr = dir.name;
	pb.fileParam.ioVRefNum = dir.vRefNum;
	pb.fileParam.ioDirID = dir.parID;
	pb.ioParam.ioPermssn = fsRdPerm;
	CHECK(PBHOpenRFSync(&pb) == fnfErr);
	memset(&pb, 0, sizeof pb);
	pb.fileParam.ioNamePtr = dir.name;
	pb.fileParam.ioVRefNum = dir.vRefNum;
	pb.fileParam.ioDirID = dir.parID;
	pb.ioParam.ioPermssn = fsRdPerm;
	CHECK(PBHOpenSync(&pb) == fnfErr);

	rmdir(sub);
	unlink(file);
	rmdir(root);
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
