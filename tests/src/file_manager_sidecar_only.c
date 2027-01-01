// Copyright (C) 2026 Lubos Dolezel
//
// A file that exists only as its AppleDouble sidecar "._name" (a file with a resource fork and no data fork, as an archive tool unpacks
// it) is a file with an empty data fork for the classic File Manager calls: FSMakeFSSpec, FSpGetFInfo and PBGetCatInfo find it without
// writing anything (the directory is unchanged), and opening a fork (FSpOpenDF, FSpOpenRF) makes the empty data file; its resource fork is the sidecar's. Every file has both forks and either may be empty (Inside Macintosh:
// Files). A sidecar that is not an AppleDouble file and a name without a sidecar stay fnfErr. Listing a directory by index (PBGetCatInfo,
// PBHGetFInfo) and its item count leave out the sidecar of an existing file, list a file that is only its sidecar under its own name,
// and keep a "._" file that is no AppleDouble file. 32-bit only (the FSSpec calls).
// Built with -fpascal-strings; build for i386.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int directoryEntries(const char* path)
{
	DIR* d = opendir(path);
	struct dirent* e;
	int n = 0;
	while (d && (e = readdir(d)))
		if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
			n++;
	if (d)
		closedir(d);
	return n;
}

// An AppleDouble file (RFC 1740) with a Finder Info entry (type and creator 'TEXT' 'ttxt') and a resource fork entry of "hello"
static int writeSidecar(const char* path)
{
	unsigned char data[87];
	const unsigned char head[26 + 24] = {
		0x00, 0x05, 0x16, 0x07, 0x00, 0x02, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2,
		0, 0, 0, 9, 0, 0, 0, 50, 0, 0, 0, 32,
		0, 0, 0, 2, 0, 0, 0, 82, 0, 0, 0, 5
	};
	int out = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	memset(data, 0, sizeof(data));
	memcpy(data, head, sizeof(head));
	memcpy(data + 50, "TEXTttxt", 8);
	memcpy(data + 82, "hello", 5);
	if (out < 0 || write(out, data, sizeof(data)) != (ssize_t) sizeof(data))
		return -1;
	close(out);
	return 0;
}

int main(void)
{
#ifdef __LP64__
	printf("SKIP file_manager_sidecar_only (32-bit only)\n");
	return 0;
#else
	char dir[] = "/tmp/fm_sidecar_only.XXXXXX";
	char b[300], side[300];
	int fd;
	FSRef dirRef;
	FSCatalogInfo catalog;
	FSSpec spec;
	FInfo finfo;
	short ref;
	long count;
	char buf[16];
	Boolean isDirectory;
	struct stat st;

	CHECK(mkdtemp(dir) != NULL);
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, &isDirectory) == noErr && isDirectory);
	CHECK(FSGetCatalogInfo(&dirRef, kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// the sidecar of a file that is not there: what an unpacker leaves of a file with a resource fork and no data fork
	snprintf(b, sizeof(b), "%s/second", dir);
	snprintf(side, sizeof(side), "%s/._second", dir);
	CHECK(writeSidecar(side) == 0);
	CHECK(stat(b, &st) != 0);

	// the lookups find it and write nothing: FSMakeFSSpec, the Finder information and the catalog information (which says both fork sizes)
	CHECK(FSMakeFSSpec(-100, catalog.nodeID, "\psecond", &spec) == noErr);
	CHECK(spec.name[0] == 6 && memcmp(spec.name + 1, "second", 6) == 0);
	CHECK(FSpGetFInfo(&spec, &finfo) == noErr);
	CHECK(finfo.fdType == 'TEXT' && finfo.fdCreator == 'ttxt');
	CInfoPBRec pb;
	Str255 name = "\psecond";
	memset(&pb, 0, sizeof(pb));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = -100;
	pb.hFileInfo.ioDirID = catalog.nodeID;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK((pb.hFileInfo.ioFlAttrib & 0x10) == 0);
	CHECK(pb.hFileInfo.ioFlLgLen == 0 && pb.hFileInfo.ioFlRLgLen == 5);
	CHECK(stat(b, &st) != 0);
	CHECK(directoryEntries(dir) == 1);

	// a spec filled in by hand, with the name only, is found too
	{
		FSSpec hand;
		memset(&hand, 0, sizeof(hand));
		hand.vRefNum = -100;
		hand.parID = catalog.nodeID;
		hand.name[0] = 6;
		memcpy(hand.name + 1, "second", 6);
		CHECK(FSpGetFInfo(&hand, &finfo) == noErr);
	}
	CHECK(directoryEntries(dir) == 1);

	// opening a fork makes the empty data file: the data fork is empty, the resource fork is the sidecar's
	CHECK(FSpOpenDF(&spec, fsRdPerm, &ref) == noErr);
	count = sizeof(buf);
	CHECK(FSRead(ref, &count, buf) == eofErr && count == 0);
	CHECK(FSClose(ref) == noErr);
	CHECK(stat(b, &st) == 0 && st.st_size == 0);
	CHECK(FSpOpenRF(&spec, fsRdPerm, &ref) == noErr);
	count = sizeof(buf);
	CHECK(FSRead(ref, &count, buf) == eofErr && count == 5 && memcmp(buf, "hello", 5) == 0);
	CHECK(FSClose(ref) == noErr);

	// a sidecar that is not an AppleDouble file is no file, and no data file is made
	snprintf(side, sizeof(side), "%s/._third", dir);
	fd = open(side, O_WRONLY | O_CREAT, 0644);
	CHECK(fd >= 0 && write(fd, "not appledouble", 15) == 15);
	close(fd);
	CHECK(FSMakeFSSpec(-100, catalog.nodeID, "\pthird", &spec) == fnfErr);
	snprintf(b, sizeof(b), "%s/third", dir);
	CHECK(stat(b, &st) != 0);

	// a name with no sidecar is fnfErr
	CHECK(FSMakeFSSpec(-100, catalog.nodeID, "\pfourth", &spec) == fnfErr);

	// the sidecar of a sidecar is not looked for
	CHECK(FSMakeFSSpec(-100, catalog.nodeID, "\p._second", &spec) == noErr);
	snprintf(b, sizeof(b), "%s/._._second", dir);
	CHECK(stat(b, &st) != 0);

	// listing by index: "alpha" with its sidecar, "beta" that is only its sidecar, "._gamma" that is no AppleDouble file
	{
		char list[300], path[400];
		FSRef listRef;
		FSCatalogInfo listInfo;
		int seen = 0, alpha = 0, beta = 0, gamma = 0, files = 0;

		snprintf(list, sizeof(list), "%s/list", dir);
		CHECK(mkdir(list, 0755) == 0);
		snprintf(path, sizeof(path), "%s/alpha", list);
		fd = open(path, O_WRONLY | O_CREAT, 0644);
		CHECK(fd >= 0);
		close(fd);
		snprintf(path, sizeof(path), "%s/._alpha", list);
		CHECK(writeSidecar(path) == 0);
		snprintf(path, sizeof(path), "%s/._beta", list);
		CHECK(writeSidecar(path) == 0);
		snprintf(path, sizeof(path), "%s/._gamma", list);
		fd = open(path, O_WRONLY | O_CREAT, 0644);
		CHECK(fd >= 0 && write(fd, "not appledouble", 15) == 15);
		close(fd);
		CHECK(FSPathMakeRef((const UInt8*) list, &listRef, &isDirectory) == noErr && isDirectory);
		CHECK(FSGetCatalogInfo(&listRef, kFSCatInfoNodeID, &listInfo, NULL, NULL, NULL) == noErr);

		for (short index = 1; index <= 8; index++)
		{
			Str255 itemName;
			memset(&pb, 0, sizeof(pb));
			pb.hFileInfo.ioNamePtr = itemName;
			pb.hFileInfo.ioVRefNum = -100;
			pb.hFileInfo.ioDirID = listInfo.nodeID;
			pb.hFileInfo.ioFDirIndex = index;
			if (PBGetCatInfoSync(&pb) != noErr)
			{
				CHECK(index == 4 && pb.hFileInfo.ioResult == fnfErr);
				break;
			}
			seen++;
			if (itemName[0] == 5 && memcmp(itemName + 1, "alpha", 5) == 0)
				alpha++;
			else if (itemName[0] == 4 && memcmp(itemName + 1, "beta", 4) == 0)
			{
				beta++;
				CHECK(pb.hFileInfo.ioFlLgLen == 0 && pb.hFileInfo.ioFlRLgLen == 5);
			}
			else if (itemName[0] == 7 && memcmp(itemName + 1, "._gamma", 7) == 0)
				gamma++;
			else
				CHECK(!"an item that is not in the directory");
		}
		CHECK(seen == 3 && alpha == 1 && beta == 1 && gamma == 1);

		// the Finder information calls count the files the same way
		for (short index = 1; index <= 8; index++)
		{
			HParamBlockRec hpb;
			Str255 itemName;
			memset(&hpb, 0, sizeof(hpb));
			hpb.fileParam.ioNamePtr = itemName;
			hpb.fileParam.ioVRefNum = -100;
			hpb.fileParam.ioDirID = listInfo.nodeID;
			hpb.fileParam.ioFDirIndex = index;
			if (PBHGetFInfoSync(&hpb) != noErr)
				break;
			files++;
		}
		CHECK(files == 3);

		// the directory's item count
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioVRefNum = -100;
		pb.dirInfo.ioDrDirID = listInfo.nodeID;
		pb.dirInfo.ioFDirIndex = -1;
		CHECK(PBGetCatInfoSync(&pb) == noErr && pb.dirInfo.ioDrNmFls == 3);
	}

	if (g_failures == 0)
		printf("PASS file_manager_sidecar_only\n");
	return g_failures != 0;
#endif
}
