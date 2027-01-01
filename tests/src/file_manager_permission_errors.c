// Copyright (C) 2026 Lubos Dolezel
//
// What the File Manager calls answer when the file system refuses the access: afpAccessDenied (-5000), the value macOS
// gives (observed on 10.14.4, i386 and x86_64, and on 26.7.3 x86_64) for opening a file that may not be written with
// write permission, or one that may not be read at all, and for changing the contents of a directory that may not be
// written. Run as an ordinary user: the superuser is refused nothing. Build for x86_64 and i386 (the FSSpec and
// parameter block calls are i386 only).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK_ERR(call, want) do { long got_ = (long) (call); if (got_ != (long) (want)) { \
	printf("FAIL %d: %s is %ld, not %ld\n", __LINE__, #call, got_, (long) (want)); g_failures++; } } while (0)

static FSRef ref_of(const char* path)
{
	FSRef ref;

	memset(&ref, 0, sizeof ref);
	CHECK_ERR(FSPathMakeRef((const UInt8*) path, &ref, NULL), noErr);
	return ref;
}

static void make_file(const char* path, mode_t mode)
{
	FILE* f = fopen(path, "w");
	fputs("x", f);
	fclose(f);
	chmod(path, mode);
}

static OSErr open_fork(const char* path, SInt8 permission, int resourceFork)
{
	FSRef ref = ref_of(path);
	HFSUniStr255 name;
	FSIORefNum refNum = 0;

	name.length = 0;
	if (resourceFork)
		FSGetResourceForkName(&name);
	OSErr err = FSOpenFork(&ref, name.length, name.unicode, permission, &refNum);
	if (err == noErr)
		FSCloseFork(refNum);
	return err;
}

#ifndef __LP64__
static FSSpec spec_of(const char* path)
{
	FSRef ref = ref_of(path);
	FSSpec spec;

	memset(&spec, 0, sizeof spec);
	CHECK_ERR(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL), noErr);
	return spec;
}

static OSErr spec_open(const FSSpec* spec, SInt8 permission)
{
	short refNum = 0;
	OSErr err = FSpOpenDF(spec, permission, &refNum);
	if (err == noErr)
		FSClose(refNum);
	return err;
}

typedef OSErr (*OpenCall)(HParmBlkPtr);

static OSErr block_open(OpenCall call, FSSpec* spec, SInt8 permission)
{
	HParamBlockRec pb;

	memset(&pb, 0, sizeof pb);
	pb.fileParam.ioNamePtr = spec->name;
	pb.fileParam.ioVRefNum = spec->vRefNum;
	pb.fileParam.ioDirID = spec->parID;
	pb.ioParam.ioPermssn = permission;
	OSErr err = call(&pb);
	CHECK_ERR(pb.ioParam.ioResult, err);
	if (err == noErr)
		FSClose(pb.ioParam.ioRefNum);
	return err;
}
#endif

int main(void)
{
	char root[] = "/tmp/fm-permission-XXXXXX";
	char ro[128], none[128], dir[128], inside[128], other[128], newSpecPath[128];

	if (geteuid() == 0) {
		printf("SKIP: run as an ordinary user\n");
		return 0;
	}
	if (!mkdtemp(root)) {
		printf("FAIL: mkdtemp\n");
		return 1;
	}
	snprintf(ro, sizeof ro, "%s/ro", root);
	snprintf(none, sizeof none, "%s/none", root);
	snprintf(dir, sizeof dir, "%s/locked", root);
	snprintf(inside, sizeof inside, "%s/locked/file", root);
	snprintf(other, sizeof other, "%s/other", root);
	snprintf(newSpecPath, sizeof newSpecPath, "%s/locked/new", root);
	make_file(ro, 0444);
	make_file(none, 0);
	make_file(other, 0644);
	mkdir(dir, 0755);
	make_file(inside, 0644);
	chmod(dir, 0555);

	// reading a read-only file is allowed
	CHECK_ERR(open_fork(ro, fsRdPerm, 0), noErr);
	CHECK_ERR(open_fork(ro, fsCurPerm, 0), noErr);
	CHECK_ERR(open_fork(ro, fsRdPerm, 1), eofErr);
	// writing it is not
	CHECK_ERR(open_fork(ro, fsWrPerm, 0), afpAccessDenied);
	CHECK_ERR(open_fork(ro, fsRdWrPerm, 0), afpAccessDenied);
	CHECK_ERR(open_fork(ro, fsRdWrShPerm, 0), afpAccessDenied);
	CHECK_ERR(open_fork(ro, fsWrPerm, 1), afpAccessDenied);
	CHECK_ERR(open_fork(ro, fsRdWrPerm, 1), afpAccessDenied);
	// a file that may not be read
	CHECK_ERR(open_fork(none, fsRdPerm, 0), afpAccessDenied);
	CHECK_ERR(open_fork(none, fsRdWrPerm, 0), afpAccessDenied);
	// fsRdWrShPerm opens for writing
	{
		FSRef ref = ref_of(other);
		FSIORefNum refNum = 0;
		ByteCount wrote = 0;
		CHECK_ERR(FSOpenFork(&ref, 0, NULL, fsRdWrShPerm, &refNum), noErr);
		CHECK_ERR(FSWriteFork(refNum, fsFromStart, 0, 1, "y", &wrote), noErr);
		FSCloseFork(refNum);
	}

	// a directory that may not be written
	{
		FSRef locked = ref_of(dir), file = ref_of(inside), moved = ref_of(other), top = ref_of(root), out;
		UniChar n = 'n';

		CHECK_ERR(FSCreateFileUnicode(&locked, 1, &n, kFSCatInfoNone, NULL, &out, NULL), afpAccessDenied);
		CHECK_ERR(FSCreateDirectoryUnicode(&locked, 1, &n, kFSCatInfoNone, NULL, &out, NULL, NULL), afpAccessDenied);
		CHECK_ERR(FSRenameUnicode(&file, 1, &n, kTextEncodingUnknown, &out), afpAccessDenied);
		CHECK_ERR(FSMoveObject(&moved, &locked, &out), afpAccessDenied);
		CHECK_ERR(FSMoveObject(&file, &top, &out), afpAccessDenied);
		CHECK_ERR(FSDeleteObject(&file), afpAccessDenied);
	}

#ifndef __LP64__
	{
		FSSpec readOnly = spec_of(ro), denied = spec_of(none), locked = spec_of(inside), added;

		CHECK_ERR(spec_open(&readOnly, fsRdPerm), noErr);
		CHECK_ERR(spec_open(&readOnly, fsCurPerm), noErr);
		CHECK_ERR(spec_open(&readOnly, fsWrPerm), afpAccessDenied);
		CHECK_ERR(spec_open(&readOnly, fsRdWrPerm), afpAccessDenied);
		CHECK_ERR(spec_open(&denied, fsCurPerm), afpAccessDenied);
		CHECK_ERR(block_open((OpenCall) PBHOpenSync, &readOnly, fsRdPerm), noErr);
		CHECK_ERR(block_open((OpenCall) PBHOpenSync, &readOnly, fsRdWrPerm), afpAccessDenied);
		CHECK_ERR(block_open((OpenCall) PBHOpenDFSync, &readOnly, fsWrPerm), afpAccessDenied);
		CHECK_ERR(block_open((OpenCall) PBHOpenRFSync, &readOnly, fsRdWrPerm), afpAccessDenied);
		CHECK_ERR(block_open((OpenCall) PBHOpenSync, &denied, fsRdPerm), afpAccessDenied);

		CHECK_ERR(FSMakeFSSpec(locked.vRefNum, locked.parID, (ConstStr255Param) "\003new", &added), fnfErr);
		CHECK_ERR(FSpCreate(&added, 'test', 'TEXT', smSystemScript), afpAccessDenied);
		SInt32 dirID = 0;
		CHECK_ERR(FSpDirCreate(&added, smSystemScript, &dirID), afpAccessDenied);
		FSpCreateResFile(&added, 'test', 'TEXT', smSystemScript);
		CHECK_ERR(ResError(), afpAccessDenied);
		CHECK_ERR(FSpDelete(&locked), afpAccessDenied);
		CHECK_ERR(FSpRename(&locked, (ConstStr255Param) "\005file2"), afpAccessDenied);
		FSpOpenResFile(&readOnly, fsRdWrPerm);
		CHECK_ERR(ResError(), afpAccessDenied);
	}
#endif

	chmod(dir, 0755);
	chmod(ro, 0644);
	chmod(none, 0644);
	unlink(newSpecPath);
	unlink(inside);
	rmdir(dir);
	unlink(ro);
	unlink(none);
	unlink(other);
	rmdir(root);
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
