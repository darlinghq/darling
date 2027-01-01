// Copyright (C) 2026 Lubos Dolezel
//
// The Pascal names of the HFS calls and FSSpecs are Mac OS Roman, while the file system's names are UTF-8 (Inside Macintosh: Files; the same
// bytes come back from and are accepted by the File Manager of macOS 10.14.4 i386, black-box observation). A name with a character that Mac OS
// Roman lacks is passed through as its UTF-8 bytes.
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS file_manager_roman_names (no 64-bit API)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// "Bj\xc3\xb8rn" on disk, and in Mac OS Roman (0xbf is the o with a stroke)
static const char kHost[] = "Bj\303\270rn";
static const unsigned char kRoman[] = "\005Bj\277rn";
static const unsigned char kUtf8[] = "\006Bj\303\270rn";

static int same(const unsigned char* a, const unsigned char* b)
{
	return memcmp(a, b, 1u + b[0]) == 0;
}

int main(void)
{
	char dir[] = "/tmp/romanXXXXXX";
	char path[256];
	FSRef ref, made;
	FSCatalogInfo info;
	FSSpec spec;
	Str255 name;
	CInfoPBRec pb;

	if (!mkdtemp(dir))
		return 2;
	snprintf(path, sizeof(path), "%s/%s", dir, kHost);
	close(open(path, O_CREAT | O_WRONLY, 0644));
	CHECK(FSPathMakeRef((const UInt8*) dir, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) == noErr);

	// by name
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, kRoman, &spec) == noErr);
	CHECK(same(spec.name, kRoman));
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, kUtf8, &spec) == fnfErr);

	// the FSSpec opens the file
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, kRoman, &spec) == noErr);
	CHECK(FSpMakeFSRef(&spec, &made) == noErr);

	// listed by index
	memset(&pb, 0, sizeof(pb));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = info.volume;
	pb.hFileInfo.ioDirID = (SInt32) info.nodeID;
	pb.hFileInfo.ioFDirIndex = 1;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(same(name, kRoman));

	// the FSSpec of a path
	CHECK(FSPathMakeRef((const UInt8*) path, &made, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&made, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr);
	CHECK(same(spec.name, kRoman));

	// a name that Mac OS Roman cannot spell is passed through, and the name that is listed opens the file
	snprintf(path, sizeof(path), "%s/%s", dir, kHost);
	unlink(path);
	snprintf(path, sizeof(path), "%s/\346\227\245", dir);
	close(open(path, O_CREAT | O_WRONLY, 0644));
	memset(&pb, 0, sizeof(pb));
	pb.hFileInfo.ioNamePtr = name;
	pb.hFileInfo.ioVRefNum = info.volume;
	pb.hFileInfo.ioDirID = (SInt32) info.nodeID;
	pb.hFileInfo.ioFDirIndex = 1;
	CHECK(PBGetCatInfoSync(&pb) == noErr);
	CHECK(name[0] == 3);
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, name, &spec) == noErr);
	unlink(path);

	// a byte order mark at the start of such a name is part of it
	snprintf(path, sizeof(path), "%s/\357\273\277\346\227\245", dir);
	close(open(path, O_CREAT | O_WRONLY, 0644));
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, (const unsigned char*) "\006\357\273\277\346\227\245", &spec) == noErr);
	unlink(path);

	// the copyright sign as the only byte above ASCII, which CFString's UTF-8 decoder lets through
	snprintf(path, sizeof(path), "%s/\302\251", dir);
	close(open(path, O_CREAT | O_WRONLY, 0644));
	CHECK(FSMakeFSSpec(info.volume, (SInt32) info.nodeID, (const unsigned char*) "\001\251", &spec) == noErr);
	unlink(path);

	// a created name lands on disk in UTF-8
	CHECK(HCreate(info.volume, (SInt32) info.nodeID, (const unsigned char*) "\005caf\216!", 'ttxt', 'TEXT') == noErr);
	snprintf(path, sizeof(path), "%s/caf\303\251!", dir);
	{
		struct stat st;

		CHECK(stat(path, &st) == 0);
		unlink(path);
	}

	rmdir(dir);
	printf("%s file_manager_roman_names\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
