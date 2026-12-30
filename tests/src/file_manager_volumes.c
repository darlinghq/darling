// Copyright (C) 2026 Lubos Dolezel
//
// The File Manager's volumes: every mounted volume, disk images attached through darling-dmg included, is a volume with a
// number, a name and attributes of its own. Run it as `file_manager_volumes <volume name>... ` with each named volume mounted below /Volumes
// (tests/file-manager-volumes.sh attaches an HFS+ image and a classic HFS image). The last volume is ejected at the end.
// What is checked, from Inside Macintosh: Files and Files.h (FSGetVolumeInfo, PBHGetVInfo, PBGetCatInfo, FSMakeFSSpec, HGetVol,
// FSEjectVolumeSync) and, where they are undocumented, from observation on macOS 10.14.4 and 26.7.3
// (vd-upstream/mac-probes/vols.c and vols2.c); the QUIRK comments in FileManager.cpp and FileManagerHFS.cpp name this test.
// Build for x86_64 and i386 (the parameter block and FSSpec parts exist in the 32-bit File Manager only).
#include <sys/attr.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSStatus e_ = (expr); if (e_ != (expected)) { printf("FAIL %d: %s returned %d, expected %d\n", __LINE__, #expr, (int) e_, (int) (expected)); g_failures++; } } while (0)

static void utf8Name(const HFSUniStr255* name, char* out, size_t size)
{
	CFStringRef s = CFStringCreateWithCharacters(NULL, name->unicode, name->length);
	if (!s || !CFStringGetCString(s, out, size, kCFStringEncodingUTF8))
		out[0] = 0;
	if (s)
		CFRelease(s);
}

// The vRefNum of the volume with the name, found by listing
static FSVolumeRefNum findVolume(const char* wanted, UInt16* flags)
{
	for (ItemCount i = 1; i < 64; i++)
	{
		FSVolumeRefNum actual;
		FSVolumeInfo info;
		HFSUniStr255 name;
		char utf8[600];
		if (FSGetVolumeInfo(0, i, &actual, kFSVolInfoFlags, &info, &name, NULL) != noErr)
			break;
		utf8Name(&name, utf8, sizeof(utf8));
		if (strcmp(utf8, wanted) == 0)
		{
			if (flags)
				*flags = info.flags;
			return actual;
		}
	}
	return 0;
}

static void pstr(StringPtr p, const char* s)
{
	size_t n = strlen(s);
	p[0] = (unsigned char) n;
	memcpy(p + 1, s, n);
}

static int pequals(ConstStr255Param p, const char* s)
{
	return p[0] == strlen(s) && memcmp(p + 1, s, p[0]) == 0;
}

// The volumes the system lists with getfsstat and macOS's Finder shows (not the hidden ones) are the File Manager's volumes, in the same order
static void testListMatchesMounts(void)
{
	int count = getfsstat(NULL, 0, MNT_NOWAIT);
	struct statfs* mounts = calloc(count + 2, sizeof(struct statfs));
	count = getfsstat(mounts, (count + 2) * sizeof(struct statfs), MNT_NOWAIT);
	CHECK(count >= 1);
	ItemCount index = 0;
	for (int i = 0; i < count; i++)
	{
		if ((mounts[i].f_flags & MNT_DONTBROWSE) && strcmp(mounts[i].f_mntonname, "/") != 0)
			continue;
		index++;
		FSVolumeRefNum actual = 0;
		FSRef root;
		char path[PATH_MAX];
		CHECK_ERR(FSGetVolumeInfo(0, index, &actual, kFSVolInfoNone, NULL, NULL, &root), noErr);
		CHECK_ERR(FSRefMakePath(&root, (UInt8*) path, sizeof(path)), noErr);
		if (strcmp(path, mounts[i].f_mntonname) != 0)
			printf("FAIL: volume %lu is at %s, getfsstat lists %s\n", (unsigned long) index, path, mounts[i].f_mntonname), g_failures++;
		CHECK((index == 1) == (actual == -100));
	}
	// no volume beyond them
	CHECK_ERR(FSGetVolumeInfo(0, index + 1, NULL, kFSVolInfoNone, NULL, NULL, NULL), nsvErr);
	free(mounts);
}

static void testVolume(const char* volumeName, int classic)
{
	char fullName[300], rootPath[600];
	UInt16 flags = 0;
	FSVolumeRefNum vRef = findVolume(volumeName, &flags);

	printf("== %s (vRefNum %d)\n", volumeName, (int) vRef);
	CHECK(vRef < -100);
	CHECK(vRef != 0);
	if (vRef == 0)
		return;
	snprintf(fullName, sizeof(fullName), "%s:", volumeName);
	snprintf(rootPath, sizeof(rootPath), "/Volumes/%s", volumeName);

	// the number is stable while the volume is mounted, and the volume answers by its number
	CHECK(findVolume(volumeName, NULL) == vRef);
	FSVolumeInfo info;
	memset(&info, 0, sizeof(info));
	FSVolumeRefNum actual = 0;
	HFSUniStr255 name;
	FSRef root;
	CHECK_ERR(FSGetVolumeInfo(vRef, 0, &actual, kFSVolInfoGettableInfo, &info, &name, &root), noErr);
	CHECK(actual == vRef);
	char utf8[600];
	utf8Name(&name, utf8, sizeof(utf8));
	CHECK(strcmp(utf8, volumeName) == 0);
	// a disk image is read-only: its volume is software locked
	CHECK((info.flags & kFSVolFlagSoftwareLockedMask) != 0);
	CHECK((flags & kFSVolFlagSoftwareLockedMask) != 0);
	CHECK((info.flags & kFSVolFlagDefaultVolumeMask) == 0);
	CHECK(info.totalBytes > 0 && info.freeBytes <= info.totalBytes);
	CHECK(info.blockSize > 0);
	CHECK_ERR(FSRefMakePath(&root, (UInt8*) utf8, sizeof(utf8)), noErr);
	CHECK(strcmp(utf8, rootPath) == 0);
	// the startup volume is another one
	FSVolumeInfo startup;
	CHECK_ERR(FSGetVolumeInfo(-100, 0, NULL, kFSVolInfoFlags, &startup, NULL, NULL), noErr);
	CHECK((startup.flags & kFSVolFlagDefaultVolumeMask) != 0);
	CHECK((startup.flags & kFSVolFlagSoftwareLockedMask) == 0);

	// the root directory of the volume, through the FSRef calls
	FSCatalogInfo cat;
	CHECK_ERR(FSGetCatalogInfo(&root, kFSCatInfoVolume | kFSCatInfoNodeID | kFSCatInfoParentDirID | kFSCatInfoNodeFlags, &cat, &name, NULL, NULL), noErr);
	CHECK(cat.volume == vRef);
	CHECK(cat.nodeID == fsRtDirID);
	CHECK(cat.parentDirID == fsRtParID);
	CHECK((cat.nodeFlags & kFSNodeIsDirectoryMask) != 0);
	// an item of the volume has the volume's number and the root as its parent
	FSIterator it;
	CHECK_ERR(FSOpenIterator(&root, kFSIterateFlat, &it), noErr);
	FSRef items[8];
	ItemCount got = 0;
	FSCatalogInfo itemInfo[8];
	HFSUniStr255 itemNames[8];
	OSErr err = FSGetCatalogInfoBulk(it, 8, &got, NULL, kFSCatInfoVolume | kFSCatInfoParentDirID | kFSCatInfoNodeFlags, itemInfo, items, NULL, itemNames);
	CHECK(err == noErr || err == errFSNoMoreItems);
	CHECK(got > 0);
	for (ItemCount i = 0; i < got; i++)
	{
		CHECK(itemInfo[i].volume == vRef);
		CHECK(itemInfo[i].parentDirID == fsRtDirID);
	}
	FSCloseIterator(it);
	// what the volume records about itself: the numbers of files and folders of its header, and its creation date (observed on macOS
	// 10.14.4 on an HFS and on an HFS+ disk image: f_files - f_ffree of statfs is the number of files and folders)
	{
		struct __attribute__((packed))
		{
			uint32_t length;
			struct timespec created;
			uint32_t files, folders;
		} own;
		struct attrlist request;
		struct statfs sf;
		FSVolumeInfo counted;
		memset(&request, 0, sizeof(request));
		request.bitmapcount = ATTR_BIT_MAP_COUNT;
		request.commonattr = ATTR_CMN_CRTIME;
		request.volattr = ATTR_VOL_INFO | ATTR_VOL_FILECOUNT | ATTR_VOL_DIRCOUNT;
		CHECK(getattrlist(rootPath, &request, &own, sizeof(own), 0) == 0);
		CHECK(statfs(rootPath, &sf) == 0);
		CHECK(sf.f_files - sf.f_ffree == (uint64_t) own.files + own.folders);
		CHECK(own.files > 0);
		CHECK_ERR(FSGetVolumeInfo(vRef, 0, NULL, kFSVolInfoCreateDate | kFSVolInfoFileCount | kFSVolInfoDirCount, &counted, NULL, NULL), noErr);
		CHECK(counted.fileCount == own.files && counted.folderCount == own.folders);
		CHECK(counted.createDate.lowSeconds == (uint32_t) (own.created.tv_sec + 2082844800));
		if (classic)
			CHECK(own.files == 12 && own.folders == 1);
#ifndef __LP64__
		HParamBlockRec pb;
		memset(&pb, 0, sizeof(pb));
		pb.volumeParam.ioVRefNum = vRef;
		CHECK_ERR(PBHGetVInfoSync(&pb), noErr);
		CHECK(pb.volumeParam.ioVFilCnt == own.files && pb.volumeParam.ioVDirCnt == own.folders);
#endif
	}

	// the volume parameters (the HFS+ ones, observed on macOS 10.14.4 and 26.7.3)
	GetVolParmsInfoBuffer parms;
	memset(&parms, 0, sizeof(parms));
	CHECK_ERR(FSGetVolumeParms(vRef, &parms, sizeof(parms)), noErr);
	CHECK(parms.vMVersion == 5);
	CHECK(parms.vMAttrib == 0x000004c8);
	CHECK(parms.vMExtendedAttributes == 0x128c243f);

#ifndef __LP64__
	// file_manager_quirk_volume_size_below_2gb: whatever the size of the volume, the blocks and the free blocks times the block size
	// are below 2^31 (a larger volume is reported as just under 2 GB), and the free blocks are not more than the blocks
	for (short i = 1; i < 64; i++)
	{
		HParamBlockRec pb;
		Str255 pn;
		memset(&pb, 0, sizeof(pb));
		pb.volumeParam.ioNamePtr = pn;
		pb.volumeParam.ioVolIndex = i;
		if (PBHGetVInfoSync(&pb) != noErr)
			break;
		if (pb.volumeParam.ioVNmAlBlks == 0)
			continue;
		CHECK((uint64_t) pb.volumeParam.ioVNmAlBlks * pb.volumeParam.ioVAlBlkSiz <= 0x7FFFFFFFull);
		CHECK((uint64_t) pb.volumeParam.ioVFrBlk * pb.volumeParam.ioVAlBlkSiz <= 0x7FFFFFFFull);
		CHECK(pb.volumeParam.ioVFrBlk <= pb.volumeParam.ioVNmAlBlks);
	}

	// volume information by index and by number
	for (short i = 1; i < 64; i++)
	{
		HParamBlockRec pb;
		Str255 pn;
		memset(&pb, 0, sizeof(pb));
		pb.volumeParam.ioNamePtr = pn;
		pb.volumeParam.ioVolIndex = i;
		if (PBHGetVInfoSync(&pb) != noErr)
			break;
		if (pb.volumeParam.ioVRefNum != vRef)
			continue;
		CHECK(pequals(pn, volumeName));
		CHECK((pb.volumeParam.ioVAtrb & 0x8000) != 0);
		// QUIRK: the signature of the volume parameter blocks is 'BD' for every volume
		CHECK(pb.volumeParam.ioVSigWord == 0x4244);
		// QUIRK: the number of files in the root directory is 0 whatever the volume holds (nmfls)
		CHECK(pb.volumeParam.ioVNmFls == 0);
		CHECK(pb.volumeParam.ioVNmAlBlks > 0 && pb.volumeParam.ioVAlBlkSiz >= 512);
		CHECK(pb.volumeParam.ioVFrBlk <= pb.volumeParam.ioVNmAlBlks);
	}
	{
		HParamBlockRec pb;
		Str255 pn;
		memset(&pb, 0, sizeof(pb));
		pn[0] = 0;
		pb.volumeParam.ioNamePtr = pn;
		pb.volumeParam.ioVRefNum = vRef;
		CHECK_ERR(PBHGetVInfoSync(&pb), noErr);
		CHECK(pb.volumeParam.ioVRefNum == vRef);
		CHECK(pequals(pn, volumeName));
		// by name (a path that starts with the volume's name and a colon)
		memset(&pb, 0, sizeof(pb));
		pstr(pn, fullName);
		pb.volumeParam.ioNamePtr = pn;
		pb.volumeParam.ioVolIndex = -1;
		CHECK_ERR(PBHGetVInfoSync(&pb), noErr);
		CHECK(pb.volumeParam.ioVRefNum == vRef);
		// QUIRK: the bare name of a volume is not looked for (macOS 10.14.4): the number decides, 0 is the default volume
		memset(&pb, 0, sizeof(pb));
		pstr(pn, volumeName);
		pb.volumeParam.ioNamePtr = pn;
		pb.volumeParam.ioVolIndex = -1;
		CHECK_ERR(PBHGetVInfoSync(&pb), noErr);
		CHECK(pb.volumeParam.ioVRefNum == -100);
		// a number that names no volume
		memset(&pb, 0, sizeof(pb));
		pb.volumeParam.ioVRefNum = (short) (vRef - 1000);
		CHECK_ERR(PBHGetVInfoSync(&pb), nsvErr);
	}

	// the catalog of the volume's root directory. By the volume's number and the root's ID:
	{
		CInfoPBRec pb;
		Str255 pn;
		memset(&pb, 0, sizeof(pb));
		memcpy(pn, "\x05XXXXX", 6);
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = vRef;
		pb.dirInfo.ioDrDirID = fsRtDirID;
		pb.dirInfo.ioFDirIndex = -1;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.dirInfo.ioVRefNum == vRef);
		CHECK(pequals(pn, volumeName));
		CHECK((pb.dirInfo.ioFlAttrib & 0x10) != 0);
		CHECK(pb.dirInfo.ioDrDirID == fsRtDirID);
		CHECK(pb.dirInfo.ioDrParID == fsRtParID);
		CHECK(pb.dirInfo.ioDrNmFls > 0);
		const UInt16 count = pb.dirInfo.ioDrNmFls;

		// QUIRK: the root directory's parent, by the volume's number, has no directory information of its own (fnfErr) and
		// the items of the root, by index
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = vRef;
		pb.dirInfo.ioDrDirID = fsRtParID;
		pb.dirInfo.ioFDirIndex = -1;
		CHECK_ERR(PBGetCatInfoSync(&pb), fnfErr);
		// QUIRK: by index under fsRtParID the name is the items, the rest is the root directorys own information
		{
			Str255 itemName, under;
			memset(&pb, 0, sizeof(pb));
			memcpy(itemName, "\x05XXXXX", 6);
			pb.dirInfo.ioNamePtr = itemName;
			pb.dirInfo.ioVRefNum = vRef;
			pb.dirInfo.ioDrDirID = fsRtDirID;
			pb.dirInfo.ioFDirIndex = 1;
			CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
			memset(&pb, 0, sizeof(pb));
			memcpy(under, "\x05XXXXX", 6);
			pb.dirInfo.ioNamePtr = under;
			pb.dirInfo.ioVRefNum = vRef;
			pb.dirInfo.ioDrDirID = fsRtParID;
			pb.dirInfo.ioFDirIndex = 1;
			CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
			CHECK(under[0] == itemName[0] && memcmp(under, itemName, under[0] + 1) == 0);
			CHECK((pb.dirInfo.ioFlAttrib & 0x10) != 0);
			CHECK(pb.dirInfo.ioDrDirID == fsRtDirID && pb.dirInfo.ioDrParID == fsRtParID);
			CHECK(pb.dirInfo.ioDrNmFls == count);
		}
		for (short i = 1; i <= count + 1; i++)
		{
			memset(&pb, 0, sizeof(pb));
			pb.dirInfo.ioNamePtr = pn;
			pb.dirInfo.ioVRefNum = vRef;
			pb.dirInfo.ioDrDirID = fsRtParID;
			pb.dirInfo.ioFDirIndex = i;
			OSErr e = PBGetCatInfoSync(&pb);
			CHECK_ERR(e, i <= count ? noErr : fnfErr);
		}
		// with no volume number, nsvErr
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioDrDirID = fsRtParID;
		pb.dirInfo.ioFDirIndex = 1;
		CHECK_ERR(PBGetCatInfoSync(&pb), nsvErr);
		// the volume by its name under fsRtParID, with the number of the volume
		memset(&pb, 0, sizeof(pb));
		pstr(pn, volumeName);
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = vRef;
		pb.dirInfo.ioDrDirID = fsRtParID;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.dirInfo.ioDrDirID == fsRtDirID);
		CHECK(pb.dirInfo.ioVRefNum == vRef);
		// a full path decides the volume whatever the number is
		memset(&pb, 0, sizeof(pb));
		pstr(pn, fullName);
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = -100;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.dirInfo.ioVRefNum == vRef);
		CHECK(pb.dirInfo.ioDrDirID == fsRtDirID);
		// a volume that does not exist
		memset(&pb, 0, sizeof(pb));
		pstr(pn, "No Such Volume:");
		pb.dirInfo.ioNamePtr = pn;
		OSErr e = PBGetCatInfoSync(&pb);
		CHECK(e == nsvErr || e == fnfErr);
		// a number that names no volume
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = (short) (vRef - 1000);
		pb.dirInfo.ioDrDirID = fsRtDirID;
		pb.dirInfo.ioFDirIndex = -1;
		CHECK_ERR(PBGetCatInfoSync(&pb), nsvErr);
		// the items of the root directory by the root's ID: the first file or folder, by its name, has the root as parent
		memset(&pb, 0, sizeof(pb));
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioVRefNum = vRef;
		pb.dirInfo.ioDrDirID = fsRtDirID;
		pb.dirInfo.ioFDirIndex = 1;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.hFileInfo.ioVRefNum == vRef);
		CHECK(pb.hFileInfo.ioFlParID == fsRtDirID);
		// QUIRK: the files of a read-only volume are not locked for being on it
		if (!(pb.hFileInfo.ioFlAttrib & 0x10))
			CHECK((pb.hFileInfo.ioFlAttrib & 0x01) == 0);
		Str255 first;
		memcpy(first, pn, 1 + pn[0]);
		// that item by the full path
		char path[600];
		snprintf(path, sizeof(path), "%s%.*s", fullName, first[0], first + 1);
		memset(&pb, 0, sizeof(pb));
		pstr(pn, path);
		pb.dirInfo.ioNamePtr = pn;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.hFileInfo.ioVRefNum == vRef);
		CHECK(pb.hFileInfo.ioFlParID == fsRtDirID);
		if (classic)
		{
			// a file of the classic HFS image (darling-dmg's fixture): in a folder, by a full path, not locked, with its data fork's size
			memset(&pb, 0, sizeof(pb));
			snprintf(path, sizeof(path), "%sNested:Cafe", fullName);
			pstr(pn, path);
			pb.hFileInfo.ioNamePtr = pn;
			CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
			CHECK(pb.hFileInfo.ioVRefNum == vRef);
			CHECK((pb.hFileInfo.ioFlAttrib & 0x11) == 0);
			CHECK(pb.hFileInfo.ioFlLgLen == 15);
		}
	}

	// FSSpecs: the volume's root is its name under fsRtParID, and an item is named by its parent's ID
	{
		FSSpec spec, other;
		Str255 pn;
		pstr(pn, fullName);
		CHECK_ERR(FSMakeFSSpec(0, 0, pn, &spec), noErr);
		CHECK(spec.vRefNum == vRef);
		CHECK(spec.parID == fsRtParID);
		CHECK(pequals(spec.name, volumeName));
		memcpy(pn, "\x00", 1);
		CHECK_ERR(FSMakeFSSpec(vRef, fsRtDirID, pn, &other), noErr);
		CHECK(other.vRefNum == vRef && other.parID == fsRtParID && memcmp(other.name, spec.name, 1 + spec.name[0]) == 0);
		pstr(pn, volumeName);
		CHECK_ERR(FSMakeFSSpec(vRef, fsRtParID, pn, &other), noErr);
		CHECK(other.vRefNum == vRef && other.parID == fsRtParID);
		CHECK_ERR(FSMakeFSSpec((short) (vRef - 1000), fsRtDirID, (ConstStr255Param) "\x00", &other), nsvErr);
		FSRef ref;
		char back[600];
		CHECK_ERR(FSpMakeFSRef(&spec, &ref), noErr);
		CHECK_ERR(FSRefMakePath(&ref, (UInt8*) back, sizeof(back)), noErr);
		CHECK(strcmp(back, rootPath) == 0);
	}

	// the default volume and directory: the volume's root can be made the default one, and is given back
	{
		FSVolumeRefNum oldVol, newVol;
		SInt32 oldDir, newDir;
		Str255 oldName, newName;
		CHECK_ERR(HGetVol(oldName, &oldVol, &oldDir), noErr);
		CHECK_ERR(HSetVol(NULL, vRef, fsRtDirID), noErr);
		CHECK_ERR(HGetVol(newName, &newVol, &newDir), noErr);
		CHECK(newVol == vRef);
		CHECK(newDir == fsRtDirID);
		CHECK(pequals(newName, volumeName));
		// a call with number 0 and ID 0 then names the root of this volume
		CInfoPBRec pb;
		Str255 pn;
		memset(&pb, 0, sizeof(pb));
		pn[0] = 0;
		pb.dirInfo.ioNamePtr = pn;
		pb.dirInfo.ioFDirIndex = 1;
		CHECK_ERR(PBGetCatInfoSync(&pb), noErr);
		CHECK(pb.hFileInfo.ioVRefNum == vRef);
		CHECK_ERR(HSetVol(NULL, oldVol, oldDir), noErr);
		CHECK_ERR(HGetVol(newName, &newVol, &newDir), noErr);
		CHECK(newVol == oldVol && newDir == oldDir);
	}
#endif
}

// The last volume is ejected: it is unmounted, it leaves the list, and its number names no volume
static void testEject(const char* volumeName)
{
	FSVolumeRefNum vRef = findVolume(volumeName, NULL);
	pid_t dissenter = -1;

	CHECK(vRef != 0);
	// QUIRK: the startup volume cannot be ejected (fBsyErr), and numbers that name no volume are nsvErr
	CHECK_ERR(FSEjectVolumeSync(-100, 0, &dissenter), fBsyErr);
	CHECK_ERR(FSEjectVolumeSync(0, 0, &dissenter), nsvErr);
	CHECK_ERR(FSEjectVolumeSync(-5000, 0, &dissenter), nsvErr);
	CHECK_ERR(FSEjectVolumeSync(vRef, 0, &dissenter), noErr);
	CHECK_ERR(FSGetVolumeInfo(vRef, 0, NULL, kFSVolInfoNone, NULL, NULL, NULL), nsvErr);
	CHECK(findVolume(volumeName, NULL) == 0);
	CHECK_ERR(FSEjectVolumeSync(vRef, 0, &dissenter), nsvErr);
#ifndef __LP64__
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.volumeParam.ioVRefNum = vRef;
	CHECK_ERR(PBHGetVInfoSync(&pb), nsvErr);
#endif
}

#ifndef __LP64__
// file_manager_quirk_pbgetvinfo_param_err: the volume call without the H (PBGetVInfoSync) answers paramErr for every volume, by number,
// by name and by index, and writes nothing into its parameter block or the name buffer, where PBHGetVInfoSync answers noErr
static void testPlainVolumeInfoCall(void)
{
	static const struct { short vRef; short index; const char* name; } cases[] = {
		{ 0, 0, NULL }, { -100, 0, NULL }, { 0, 1, NULL }, { -100, 1, NULL }, { 0, -1, "System" }, { -100, -1, "System" },
	};
	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		unsigned char block[300], before[300];
		Str255 nameBuffer;
		memset(block, 0xAA, sizeof(block));
		memset(nameBuffer, 0xAA, sizeof(nameBuffer));
		ParamBlockRec* pb = (ParamBlockRec*) block;
		pb->volumeParam.ioNamePtr = nameBuffer;
		pb->volumeParam.ioVRefNum = cases[i].vRef;
		pb->volumeParam.ioVolIndex = cases[i].index;
		if (cases[i].name)
			pstr(nameBuffer, cases[i].name);
		memcpy(before, block, sizeof(block));
		Str255 nameBefore;
		memcpy(nameBefore, nameBuffer, sizeof(nameBuffer));
		CHECK_ERR(PBGetVInfoSync(pb), paramErr);
		CHECK(memcmp(block, before, sizeof(block)) == 0);
		CHECK(memcmp(nameBuffer, nameBefore, sizeof(nameBuffer)) == 0);
	}
	CHECK_ERR(PBGetVInfoSync(NULL), paramErr);
	HParamBlockRec h;
	Str255 hn;
	memset(&h, 0, sizeof(h));
	h.volumeParam.ioNamePtr = hn;
	CHECK_ERR(PBHGetVInfoSync(&h), noErr);
}
#endif

int main(int argc, char** argv)
{
#ifndef __LP64__
	testPlainVolumeInfoCall();
#endif
	CHECK_ERR(FSGetVolumeInfo(-100, 0, NULL, kFSVolInfoNone, NULL, NULL, NULL), noErr);
	CHECK_ERR(FSGetVolumeInfo(0, 0, NULL, kFSVolInfoNone, NULL, NULL, NULL), nsvErr);
	testListMatchesMounts();
	for (int i = 1; i < argc; i++)
		testVolume(argv[i], i > 1);
	// two mounted volumes have two numbers
	if (argc > 2)
		CHECK(findVolume(argv[1], NULL) != findVolume(argv[2], NULL));
	if (argc > 1)
		testEject(argv[argc - 1]);
	testListMatchesMounts();
	printf(g_failures ? "FAILED: %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
