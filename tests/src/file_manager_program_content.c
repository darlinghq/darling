/* Copyright (C) 2026 Lubos Dolezel */
/* The program file of a process started from a MacBinary file has the content of an unpacked copy (_FSSetProgramContent, which
   LaunchCFMApp calls): forks, lengths and Finder information through every File and Resource Manager entry point, while its name, folder
   and node stay the file's own, and nothing is written to the file itself. */
#include <Carbon/Carbon.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

extern Boolean _FSSetProgramContent(const char *path, const char *content);

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL: line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static void put(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);

	if (fd < 0 || write(fd, text, strlen(text)) != (ssize_t)strlen(text))
		exit(2);
	close(fd);
}

static void read_fork(short ref, const char *expected)
{
	char buffer[64] = {0};
	long count = sizeof buffer - 1;

	FSRead(ref, &count, buffer);
	CHECK(strcmp(buffer, expected) == 0);
	CHECK(FSClose(ref) == noErr);
}

int main(void)
{
	static const char whole[] = "the MacBinary file as it is on the disk", data[] = "data fork", fork[] = "rsrc";
	char folder[] = "/tmp/content.XXXXXX", original[256], copy[256], link[256];
	unsigned char info[32] = "APPLTEST";
	const unsigned char *name = (const unsigned char *)"\010prog.bin";
	FSRef ref, linked;
	FSSpec spec;
	FSCatalogInfo cat;
	HFSUniStr255 leaf;
	CInfoPBRec pb;
	FInfo finder;
	Str255 named;
	short opened, resources;
	struct stat st;
	FSIORefNum refnum;
	UInt64 size;

	if (mkdtemp(folder) == NULL)
		return 2;
	snprintf(original, sizeof original, "%s/prog.bin", folder);
	snprintf(copy, sizeof copy, "%s/copy", folder);
	snprintf(link, sizeof link, "%s/alias", folder);
	put(original, whole);
	put(copy, data);
	setxattr(copy, "com.apple.ResourceFork", fork, strlen(fork), 0, 0);
	setxattr(copy, "com.apple.FinderInfo", info, sizeof info, 0, 0);
	symlink(original, link);
	CHECK(stat(original, &st) == 0);
	CHECK(_FSSetProgramContent(original, copy));

	CHECK(FSPathMakeRef((const UInt8 *)original, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoDataSizes | kFSCatInfoRsrcSizes | kFSCatInfoFinderInfo | kFSCatInfoNodeID, &cat, &leaf, &spec, NULL) == noErr);
	CHECK(cat.dataLogicalSize == strlen(data) && cat.rsrcLogicalSize == strlen(fork));
	CHECK(memcmp(cat.finderInfo, "LPPA", 4) == 0);
	CHECK(cat.nodeID != 0);
	CHECK(leaf.length == 8 && leaf.unicode[0] == 'p');

	memset(&pb, 0, sizeof pb);
	memcpy(named, name, name[0] + 1);
	pb.hFileInfo.ioNamePtr = named;
	pb.hFileInfo.ioVRefNum = spec.vRefNum;
	pb.hFileInfo.ioDirID = spec.parID;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(pb.hFileInfo.ioFlLgLen == (long)strlen(data) && pb.hFileInfo.ioFlRLgLen == (long)strlen(fork));
	CHECK(pb.hFileInfo.ioFlFndrInfo.fdType == 'APPL' && pb.hFileInfo.ioFlFndrInfo.fdCreator == 'TEST');

	CHECK(FSOpenFork(&ref, 0, NULL, fsRdPerm, &refnum) == noErr);
	CHECK(FSGetForkSize(refnum, &size) == noErr && size == strlen(data));
	read_fork(refnum, data);
	CHECK(FSPathMakeRef((const UInt8 *)link, &linked, NULL) == noErr);
	CHECK(FSOpenFork(&linked, 0, NULL, fsRdPerm, &refnum) == noErr);
	read_fork(refnum, data);

	CHECK(HOpenDF(spec.vRefNum, spec.parID, name, fsRdPerm, &opened) == noErr);
	read_fork(opened, data);
	CHECK(HOpenRF(spec.vRefNum, spec.parID, name, fsRdPerm, &opened) == noErr);
	read_fork(opened, fork);
	CHECK(FSpOpenDF(&spec, fsRdPerm, &opened) == noErr);
	read_fork(opened, data);
	CHECK(FSpOpenRF(&spec, fsRdPerm, &opened) == noErr);
	read_fork(opened, fork);

	CHECK(HGetFInfo(spec.vRefNum, spec.parID, name, &finder) == noErr && finder.fdType == 'APPL');
	CHECK(FSpGetFInfo(&spec, &finder) == noErr && finder.fdCreator == 'TEST');
	finder.fdCreator = 'NEW1';
	CHECK(HSetFInfo(spec.vRefNum, spec.parID, name, &finder) == noErr);
	CHECK(FSpGetFInfo(&spec, &finder) == noErr && finder.fdCreator == 'NEW1');
	finder.fdCreator = 'NEW2';
	CHECK(FSpSetFInfo(&spec, &finder) == noErr);
	CHECK(HGetFInfo(spec.vRefNum, spec.parID, name, &finder) == noErr && finder.fdCreator == 'NEW2');

	/* the resource fork, written and read again as a second start would */
	setxattr(copy, "com.apple.ResourceFork", "", 0, 0, 0);
	removexattr(copy, "com.apple.ResourceFork", 0);
	FSpCreateResFile(&spec, 'TEST', 'APPL', smSystemScript);
	CHECK(ResError() == noErr);
	resources = FSpOpenResFile(&spec, fsRdWrPerm);
	CHECK(resources != -1);
	if (resources != -1) {
		Handle h = NewHandle(4);

		memcpy(*h, "kept", 4);
		AddResource(h, 'TEST', 128, "\p");
		CHECK(ResError() == noErr);
		CloseResFile(resources);
		resources = FSpOpenResFile(&spec, fsRdPerm);
		h = Get1Resource('TEST', 128);
		CHECK(h != NULL && GetHandleSize(h) == 4 && memcmp(*h, "kept", 4) == 0);
		CloseResFile(resources);
	}

	/* nothing of this reached the file itself */
	CHECK(stat(original, &st) == 0 && st.st_size == (off_t)strlen(whole));
	CHECK(getxattr(original, "com.apple.ResourceFork", NULL, 0, 0, 0) < 0);
	CHECK(getxattr(original, "com.apple.FinderInfo", NULL, 0, 0, 0) < 0);

	unlink(link);
	unlink(copy);
	unlink(original);
	rmdir(folder);
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
