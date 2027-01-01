/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
// What a classic program sees of the startup volume: PBHGetVInfo, PBHGetVolParms, the drive queue and the volume queue must agree that it
// is a local HFS disk (Inside Macintosh: Files, "Volume Information", "The Drive Queue", "Volume Control Blocks"). LaunchCFMApp tells
// the File Manager that its program is a classic one; this test does the same.
#include <CoreServices/CoreServices.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void _FSSetClassicProgram(Boolean classic);
extern void* _FSGetDrvQHdr(void);
extern void* _FSGetVCBQHdr(void);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static uint16_t be16(const uint8_t* p) { return (uint16_t) (p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t* p) { return (uint32_t) be16(p) << 16 | be16(p + 2); }
static const uint8_t* at(uint32_t address) { return (const uint8_t*) (uintptr_t) address; }

int main(void)
{
	_FSSetClassicProgram(true);

	HParamBlockRec vol;
	memset(&vol, 0, sizeof(vol));
	CHECK(PBHGetVInfoSync(&vol) == noErr);
	const SInt16 drive = vol.volumeParam.ioVDrvInfo, ref = vol.volumeParam.ioVDRefNum, vref = vol.volumeParam.ioVRefNum;
	CHECK(drive > 2);  // 1 and 2 are the floppy drives
	CHECK(ref < 0);
	CHECK(vol.volumeParam.ioVFSID == 0);
	CHECK(vol.volumeParam.ioVSigWord == 0x4244);

	// the drive number names the volume
	HParamBlockRec byDrive;
	memset(&byDrive, 0, sizeof(byDrive));
	byDrive.volumeParam.ioVRefNum = drive;
	CHECK(PBHGetVInfoSync(&byDrive) == noErr);
	CHECK(byDrive.volumeParam.ioVRefNum == vref);

	// not a server: vMServerAdr is 0
	GetVolParmsInfoBuffer parms;
	HParamBlockRec pb;
	memset(&parms, 0xEE, sizeof(parms));
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioVRefNum = vref;
	pb.ioParam.ioBuffer = (Ptr) &parms;
	pb.ioParam.ioReqCount = sizeof(parms);
	CHECK(PBHGetVolParmsSync(&pb) == noErr);
	CHECK(parms.vMServerAdr == 0);

	// the drive is in the drive queue, with the same driver and the file system of HFS
	const uint8_t* queue = _FSGetDrvQHdr();
	CHECK(queue != NULL);
	if (queue != NULL)
	{
		const uint8_t* element = at(be32(queue + 2));
		while (element != NULL && be16(element + 6) != (uint16_t) drive)
			element = at(be32(element));
		CHECK(element != NULL);
		if (element != NULL)
		{
			CHECK((SInt16) be16(element + 8) == ref);
			CHECK(be16(element + 10) == 0);
			CHECK(element[-3] == 8);  // a disk that cannot be ejected
		}
	}

	// and the volume control block says the same
	const uint8_t* vcbs = _FSGetVCBQHdr();
	CHECK(vcbs != NULL);
	if (vcbs != NULL && be32(vcbs + 2) != 0)
	{
		const uint8_t* vcb = at(be32(vcbs + 2));
		CHECK((SInt16) be16(vcb + 72) == drive);
		CHECK((SInt16) be16(vcb + 74) == ref);
		CHECK((SInt16) be16(vcb + 78) == vref);
		CHECK(be16(vcb + 80) == 0);  // vcbFSID
	}

	// a program that is not a classic one keeps what macOS reports
	_FSSetClassicProgram(false);
	memset(&vol, 0, sizeof(vol));
	CHECK(PBHGetVInfoSync(&vol) == noErr);
	CHECK(vol.volumeParam.ioVDrvInfo == 1 && vol.volumeParam.ioVDRefNum == 0);

	// UnmountVol: a volume that is not there, and the startup volume, which cannot be taken away
	CHECK(UnmountVol(NULL, -32000) == nsvErr);
	CHECK(UnmountVol(NULL, -100) == fBsyErr);

	if (failures == 0)
		printf("file_manager_classic_volume: OK\n");
	return failures != 0;
}
