// Copyright (C) 2026 Lubos Dolezel
//
// A native program sees the sizes of the startup volume as they are. A program written for the classic Mac OS (LaunchCFMApp calls
// _FSSetClassicProgram for it) sees a volume of more than 2 GB as one of 65535 blocks of 32 KB, in every volume call: our own
// compatibility choice. Needs a startup volume larger than 2 GB.
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static const UInt64 kLimit = 0xFFFFull * 0x8000;

static OSErr volume(FSVolumeInfo* info, FSVolumeRefNum* ref)
{
	return FSGetVolumeInfo(0, 1, ref, kFSVolInfoSizes | kFSVolInfoBlocks, info, NULL, NULL);
}

int main(void)
{
	FSVolumeInfo info;
	FSVolumeRefNum ref;
	struct statfs sf;

	if (statfs("/", &sf) != 0 || (UInt64) sf.f_blocks * sf.f_bsize <= kLimit)
	{
		printf("SKIP file_manager_classic_volume_sizes (the startup volume is not larger than 2 GB)\n");
		return 0;
	}
	CHECK(volume(&info, &ref) == noErr);
	CHECK(info.totalBytes == (UInt64) sf.f_blocks * sf.f_bsize);
	CHECK(info.blockSize == sf.f_bsize);

	void (*classic)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_FSSetClassicProgram");
	CHECK(classic != NULL);
	if (!classic)
		return 1;
	classic(1);

	CHECK(volume(&info, &ref) == noErr);
	CHECK(info.totalBytes == kLimit);
	CHECK(info.blockSize == 0x8000);
	CHECK(info.totalBlocks == 0xFFFF);
	CHECK(info.freeBlocks <= info.totalBlocks);
	CHECK(info.freeBytes == (UInt64) info.freeBlocks * info.blockSize);
	// free space below the limit is still told (to within what other programs write meanwhile)
	if (statfs("/", &sf) == 0 && (UInt64) sf.f_bfree * sf.f_bsize < kLimit - (64 << 20))
		CHECK(info.freeBytes + (64 << 20) > (UInt64) sf.f_bfree * sf.f_bsize && info.freeBytes < (UInt64) sf.f_bfree * sf.f_bsize + (64 << 20));

#ifndef __LP64__
	HParamBlockRec pb;
	Str255 name;
	memset(&pb, 0, sizeof(pb));
	pb.volumeParam.ioNamePtr = name;
	pb.volumeParam.ioVRefNum = ref;
	CHECK(PBHGetVInfoSync(&pb) == noErr);
	CHECK((UInt16) pb.volumeParam.ioVNmAlBlks == 0xFFFF);
	CHECK(pb.volumeParam.ioVAlBlkSiz == 0x8000);
	CHECK((UInt16) pb.volumeParam.ioVFrBlk <= 0xFFFF);
	CHECK((SInt32) ((UInt16) pb.volumeParam.ioVNmAlBlks * pb.volumeParam.ioVAlBlkSiz) > 0);

	XVolumeParam x;
	memset(&x, 0, sizeof(x));
	x.ioNamePtr = name;
	x.ioVRefNum = ref;
	CHECK(PBXGetVolInfoSync(&x) == noErr);
	CHECK(x.ioVTotalBytes == kLimit);
	CHECK(x.ioVFreeBytes <= kLimit);
	CHECK(x.ioVAlBlkSiz == 0x8000);
#endif
	if (failures)
		return 1;
	printf("PASS file_manager_classic_volume_sizes\n");
	return 0;
}
