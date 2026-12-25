// Copyright (C) 2026 Lubos Dolezel
//
// The directory IDs of the File Manager. The catalog node IDs below 16 are reserved (the parent of the root, the root and the
// files of the volume's structures: Apple Technical Note TN1150, "Reserved CNIDs"), so a directory that has a small inode
// number (the root of a file system mounted below /, which is 2 on ext4 and 1 on procfs, sysfs and tmpfs) must not get a
// directory ID that is reserved or is the root's, and a walk up from a directory by its directory ID (PBGetCatInfoSync
// with ioFDirIndex -1 gives the name and ioDrParID, the way a program works out the path of a directory) must name each of
// its parents and end at the root, which is "Macintosh HD" here.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP file_manager_node_ids (32-bit only)\n");
	return 0;
}
#else
// The path of the directory at `path`, built from the names of its parents that PBGetCatInfoSync gives by directory ID
static int walkUp(const char* path, char* out, size_t cap, SInt32* firstID)
{
	FSRef ref;
	FSCatalogInfo cat;
	if (FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr ||
		FSGetCatalogInfo(&ref, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) != noErr)
		return 0;
	SInt32 id = (SInt32) cat.nodeID;
	*firstID = id;
	char names[64][256];
	int count = 0;
	for (; count < 64; count++) {
		Str255 name;
		CInfoPBRec pb;
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioNamePtr = name;
		pb.dirInfo.ioVRefNum = cat.volume;
		pb.dirInfo.ioDrDirID = id;
		pb.dirInfo.ioFDirIndex = -1;
		if (PBGetCatInfoSync(&pb) != noErr)
			return 0;
		memcpy(names[count], name + 1, name[0]);
		names[count][name[0]] = 0;
		if (id == fsRtDirID)
			break;
		id = pb.dirInfo.ioDrParID;
	}
	if (count == 64 || strcmp(names[count], "Macintosh HD") != 0)
		return 0;
	out[0] = 0;
	for (int i = count - 1; i >= 0; i--) {
		strncat(out, "/", cap - strlen(out) - 1);
		strncat(out, names[i], cap - strlen(out) - 1);
	}
	if (count == 0)
		strncat(out, "/", cap - strlen(out) - 1);
	return 1;
}

// The walk up from `path` gives a path of the same directory. The spelling may differ from realpath()'s: a
// directory of the host that the container links to from the top level ("/dev") keeps the name of the link.
static int walkMatches(const char* path, SInt32* firstID)
{
	char walked[2048], real[PATH_MAX];
	struct stat wanted, got;
	return realpath(path, real) != NULL && walkUp(real, walked, sizeof(walked), firstID) && stat(real, &wanted) == 0
		&& stat(walked, &got) == 0 && wanted.st_dev == got.st_dev && wanted.st_ino == got.st_ino;
}

int main(void)
{
	setbuf(stdout, NULL);
	SInt32 id;
	char dir[] = "/tmp/file_manager_node_ids.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	// the control: an ordinary directory, whose ID is its inode number
	CHECK(walkMatches(dir, &id));
	CHECK(id >= 16);
	rmdir(dir);
	CHECK(walkMatches("/", &id) && id == fsRtDirID);

	// directories with a small inode number: the roots of other file systems, wherever the system has them
	static const char* const candidates[] = { "/proc", "/sys", "/dev", "/dev/shm", "/tmp", "/run", "/Volumes/SystemRoot" };
	int found = 0;
	for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
		struct stat st;
		if (stat(candidates[i], &st) != 0 || !S_ISDIR(st.st_mode) || st.st_ino >= 16)
			continue;
		found++;
		const int ok = walkMatches(candidates[i], &id);
		printf("%s: inode %lu, directory ID %d, the walk up %s\n", candidates[i], (unsigned long) st.st_ino, (int) id,
			ok ? "gives the path" : "does not give the path");
		CHECK(ok);
		CHECK(id >= 16);
		CHECK(id != fsRtDirID);
	}
	if (found == 0)
		printf("SKIP the directories with small inode numbers: this system has none of the candidates\n");
	printf(g_failures == 0 ? "PASS\n" : "FAIL\n");
	return g_failures != 0;
}
#endif
