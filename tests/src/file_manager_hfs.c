// Copyright (C) 2026 Lubos Dolezel
//
// The HFS calls of the File Manager: parameter block calls and the calls with volume, directory ID and name
// arguments, on the FSSpec and FSRef code. The behaviour of the calls is that of macOS 10.14.4 (i386).
// Built with -fpascal-strings; build for i386 (the checks are 32-bit only).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/xattr.h>

// Without the option "\p" is just a "p": the names passed to the calls are garbage and checks fail for no visible reason
#ifndef __PASCAL_STRINGS__
#error "build file_manager_hfs.c with -fpascal-strings"
#endif

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP file_manager_hfs (32-bit only)\n");
	return 0;
}
#else
static void pstr(Str255 out, const char* s) { out[0] = (unsigned char) strlen(s); memcpy(out + 1, s, out[0]); }

int main(void)
{
	char dir[] = "/tmp/file_manager_hfs.XXXXXX";
	FSRef dirRef, ref;
	FSCatalogInfo cat;
	SInt16 vRef;
	SInt32 dirID, subID;
	Str255 name, name2;
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(60);

	CHECK(mkdtemp(dir) != NULL);
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&dirRef, kFSCatInfoNodeID | kFSCatInfoVolume, &cat, NULL, NULL, NULL) == noErr);
	vRef = cat.volume;
	dirID = (SInt32) cat.nodeID;

	// Files: create, Finder information, rename, lock, delete
	pstr(name, "one.txt");
	CHECK(HCreate(vRef, dirID, name, 'ttxt', 'TEXT') == noErr);
	CHECK(HCreate(vRef, dirID, name, 'ttxt', 'TEXT') == dupFNErr);
	FInfo info;
	CHECK(HGetFInfo(vRef, dirID, name, &info) == noErr && info.fdType == 'TEXT' && info.fdCreator == 'ttxt');
	info.fdFlags = 0x0100;
	info.fdLocation.h = 12;
	info.fdLocation.v = 34;
	CHECK(HSetFInfo(vRef, dirID, name, &info) == noErr);
	FInfo again;
	CHECK(HGetFInfo(vRef, dirID, name, &again) == noErr && again.fdFlags == 0x0100 && again.fdLocation.h == 12 && again.fdLocation.v == 34);
	pstr(name2, "two.txt");
	CHECK(HRename(vRef, dirID, name, name2) == noErr);
	CHECK(HGetFInfo(vRef, dirID, name, &again) == fnfErr);
	CHECK(HGetFInfo(vRef, dirID, name2, &again) == noErr && again.fdType == 'TEXT');
	CHECK(HSetFLock(vRef, dirID, name2) == noErr);
	CHECK(HDelete(vRef, dirID, name2) == fLckdErr);
	CHECK(HRstFLock(vRef, dirID, name2) == noErr);

	// A slash in the name of the File Manager is a colon in the BSD name (the colon separates the names of an HFS path): the
	// item a:b of the file system is "a/b" to the File Manager, and is not the item b of a directory a
	{
		char slashPath[PATH_MAX];
		Str255 slashName;
		SInt16 slashRef = 0;
		FInfo slashInfo;

		snprintf(slashPath, sizeof slashPath, "%s/a:b", dir);
		close(open(slashPath, O_CREAT | O_WRONLY, 0644));
		pstr(slashName, "a/b");
		CHECK(HGetFInfo(vRef, dirID, slashName, &slashInfo) == noErr);
		CHECK(HOpenDF(vRef, dirID, slashName, fsRdPerm, &slashRef) == noErr);
		if (slashRef)
			FSClose(slashRef);
		unlink(slashPath);
	}

	// Names in another case: HFS compares names without regard to case and keeps the case of the name an item was created with
	// (Inside Macintosh: Files, chapter 2), so a name or a partial path in another case names the item, and a new item whose
	// name differs from an existing one only in case is the existing one
	{
		char casePath[PATH_MAX];
		Str255 caseName;
		SInt16 caseRef = 0;
		FInfo caseInfo;
		struct stat caseSt;

		snprintf(casePath, sizeof casePath, "%s/CaseDir", dir);
		CHECK(mkdir(casePath, 0755) == 0);
		snprintf(casePath, sizeof casePath, "%s/CaseDir/Mixed.txt", dir);
		close(open(casePath, O_CREAT | O_WRONLY, 0644));
		snprintf(casePath, sizeof casePath, "%s/Upper.txt", dir);
		close(open(casePath, O_CREAT | O_WRONLY, 0644));
		pstr(caseName, "upper.TXT");
		CHECK(HGetFInfo(vRef, dirID, caseName, &caseInfo) == noErr);
		CHECK(HCreate(vRef, dirID, caseName, 'ttxt', 'TEXT') == dupFNErr);
		pstr(caseName, ":casedir:MIXED.txt");
		CHECK(HGetFInfo(vRef, dirID, caseName, &caseInfo) == noErr);
		CHECK(HOpenDF(vRef, dirID, caseName, fsRdPerm, &caseRef) == noErr);
		if (caseRef)
			FSClose(caseRef);
		// a new item in a directory named in another case goes into that directory, with the case of its own name
		pstr(caseName, ":CASEDIR:New.txt");
		CHECK(HCreate(vRef, dirID, caseName, 'ttxt', 'TEXT') == noErr);
		snprintf(casePath, sizeof casePath, "%s/CaseDir/New.txt", dir);
		CHECK(stat(casePath, &caseSt) == 0);
		// a name that no item has in any case is still not found
		pstr(caseName, ":casedir:missing.txt");
		CHECK(HGetFInfo(vRef, dirID, caseName, &caseInfo) == fnfErr);
		// FSMakeFSSpec finds an item by a name in another case as well (a directory too), and FSpDirCreate of that name is the
		// existing directory
		{
			FSSpec caseSpec;

			pstr(caseName, "UPPER.txt");
			CHECK(FSMakeFSSpec(vRef, dirID, caseName, &caseSpec) == noErr);
			pstr(caseName, "CASEDIR");
			CHECK(FSMakeFSSpec(vRef, dirID, caseName, &caseSpec) == noErr);
			CHECK(FSpDirCreate(&caseSpec, smSystemScript, NULL) == dupFNErr);
			pstr(caseName, "missing.txt");
			CHECK(FSMakeFSSpec(vRef, dirID, caseName, &caseSpec) == fnfErr);
		}
		// leave the directory as the checks below expect it
		static const char *const made[] = { "Upper.txt", "CaseDir/Mixed.txt", "CaseDir/New.txt" };
		for (size_t i = 0; i < sizeof made / sizeof made[0]; i++)
		{
			snprintf(casePath, sizeof casePath, "%s/%s", dir, made[i]);
			unlink(casePath);
		}
		snprintf(casePath, sizeof casePath, "%s/CaseDir", dir);
		CHECK(rmdir(casePath) == 0);
	}

	// Reading and writing through the access path calls
	FSIORefNum refNum;
	CHECK(HOpenDF(vRef, dirID, name2, fsRdWrPerm, &refNum) == noErr);
	ParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioRefNum = refNum;
	pb.ioParam.ioBuffer = "hello\nworld\n";
	pb.ioParam.ioReqCount = 12;
	pb.ioParam.ioPosMode = fsAtMark;
	CHECK(PBWriteSync(&pb) == noErr && pb.ioParam.ioActCount == 12 && pb.ioParam.ioPosOffset == 12);
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioRefNum = refNum;
	CHECK(PBGetEOFSync(&pb) == noErr && (long) pb.ioParam.ioMisc == 12);
	pb.ioParam.ioMisc = (Ptr) 20;
	CHECK(PBSetEOFSync(&pb) == noErr);
	CHECK(GetEOF(refNum, &(long){0}) == noErr);
	pb.ioParam.ioPosMode = fsFromStart;
	pb.ioParam.ioPosOffset = 3;
	CHECK(PBSetFPosSync(&pb) == noErr);
	char buffer[32] = {0};
	pb.ioParam.ioBuffer = buffer;
	pb.ioParam.ioReqCount = 10;
	pb.ioParam.ioPosMode = fsAtMark;
	CHECK(PBReadSync(&pb) == noErr && pb.ioParam.ioActCount == 10 && memcmp(buffer, "lo\nworld\n\0", 10) == 0);
	CHECK(PBGetFPosSync(&pb) == noErr && pb.ioParam.ioPosOffset == 13);
	// Reading with the newline mode stops after the newline
	pb.ioParam.ioPosMode = fsFromStart | 0x0080 | ('\n' << 8);
	pb.ioParam.ioPosOffset = 0;
	pb.ioParam.ioReqCount = 20;
	memset(buffer, 0, sizeof(buffer));
	CHECK(PBReadSync(&pb) == noErr && pb.ioParam.ioActCount == 6 && memcmp(buffer, "hello\n", 6) == 0);
	// The paths are listed by PBGetFCBInfoSync
	FCBPBRec fcb;
	Str255 fcbName;
	memset(&fcb, 0, sizeof(fcb));
	fcb.ioRefNum = refNum;
	fcb.ioNamePtr = fcbName;
	CHECK(PBGetFCBInfoSync(&fcb) == noErr && fcb.ioFCBEOF == 20 && fcb.ioFCBCrPs == 6 && (fcb.ioFCBFlags & 0x0100) && fcbName[0] == 7 && memcmp(fcbName + 1, "two.txt", 7) == 0);
	CHECK(FSFlushFork(refNum) == noErr);
	CHECK(FSClose(refNum) == noErr);
	CHECK(FSClose(refNum) != noErr);

	// Catalog information by name, by index and of the directory itself
	CInfoPBRec cpb;
	Str255 leaf;
	memset(&cpb, 0, sizeof(cpb));
	cpb.hFileInfo.ioNamePtr = name2;
	cpb.hFileInfo.ioVRefNum = vRef;
	cpb.hFileInfo.ioDirID = dirID;
	CHECK(PBGetCatInfoSync(&cpb) == noErr);
	CHECK((cpb.hFileInfo.ioFlAttrib & 0x10) == 0 && cpb.hFileInfo.ioFlLgLen == 20 && cpb.hFileInfo.ioFlFndrInfo.fdType == 'TEXT');
	CHECK(cpb.hFileInfo.ioFlParID == dirID && cpb.hFileInfo.ioFlMdDat != 0 && cpb.hFileInfo.ioFlCrDat != 0);
	// QUIRK file_manager_hfs_dates: the dates are seconds since 1904 in UTC
	time_t unixNow = time(NULL);
	struct tm localNow;
	localtime_r(&unixNow, &localNow);
	unsigned long now = (unsigned long) (unixNow + 2082844800L + localNow.tm_gmtoff);
	CHECK(cpb.hFileInfo.ioFlMdDat <= now + 2 && cpb.hFileInfo.ioFlMdDat + 60 >= now);
	pstr(name, "sub");
	CHECK(DirCreate(vRef, dirID, name, &subID) == noErr && subID != 0);
	SInt32 dupID = 0;
	CHECK(DirCreate(vRef, dirID, name, &dupID) == dupFNErr);
	memset(&cpb, 0, sizeof(cpb));
	cpb.dirInfo.ioNamePtr = leaf;
	cpb.dirInfo.ioVRefNum = vRef;
	// The two items come in some order (node ID order on macOS); each is described by its own index
	int sawSub = 0, sawFile = 0;
	for (int index = 1; index <= 2; index++)
	{
		cpb.dirInfo.ioDrDirID = dirID;
		cpb.dirInfo.ioFDirIndex = index;
		CHECK(PBGetCatInfoSync(&cpb) == noErr);
		if (leaf[0] == 3 && memcmp(leaf + 1, "sub", 3) == 0)
		{
			sawSub++;
			CHECK((cpb.dirInfo.ioFlAttrib & 0x10) && cpb.dirInfo.ioDrDirID == subID && cpb.dirInfo.ioDrParID == dirID);
		}
		else if (leaf[0] == 7 && memcmp(leaf + 1, "two.txt", 7) == 0)
		{
			sawFile++;
			CHECK((cpb.hFileInfo.ioFlAttrib & 0x10) == 0 && cpb.hFileInfo.ioFlLgLen == 20);
		}
	}
	CHECK(sawSub == 1 && sawFile == 1);
	cpb.dirInfo.ioDrDirID = dirID;
	cpb.dirInfo.ioFDirIndex = 3;
	CHECK(PBGetCatInfoSync(&cpb) == fnfErr);
	cpb.dirInfo.ioDrDirID = dirID;
	cpb.dirInfo.ioFDirIndex = -1;
	CHECK(PBGetCatInfoSync(&cpb) == noErr && (cpb.dirInfo.ioFlAttrib & 0x10) && cpb.dirInfo.ioDrNmFls == 2);
	// Setting it
	memset(&cpb, 0, sizeof(cpb));
	cpb.hFileInfo.ioNamePtr = name2;
	cpb.hFileInfo.ioVRefNum = vRef;
	cpb.hFileInfo.ioDirID = dirID;
	CHECK(PBGetCatInfoSync(&cpb) == noErr);
	cpb.hFileInfo.ioFlFndrInfo.fdCreator = 'MACS';
	cpb.hFileInfo.ioDirID = dirID;
	CHECK(PBSetCatInfoSync(&cpb) == noErr);
	CHECK(HGetFInfo(vRef, dirID, name2, &again) == noErr && again.fdCreator == 'MACS');

	// Moving and the directory ID calls
	CHECK(CatMove(vRef, dirID, name2, subID, "\p") == noErr);
	CHECK(HGetFInfo(vRef, dirID, name2, &again) == fnfErr);
	CHECK(HGetFInfo(vRef, subID, name2, &again) == noErr);
	FSSpec spec;
	CHECK(FSMakeFSSpec(vRef, subID, name2, &spec) == noErr);
	FSSpec dirSpec;
	CHECK(FSMakeFSSpec(vRef, dirID, name, &dirSpec) == noErr);
	CHECK(FSpCatMove(&spec, &dirSpec) == noErr);   // it is in sub already: file_manager_hfs_quirk_move_into_same_directory
	CHECK(FSpRename(&spec, "\pthree.txt") == noErr);
	CHECK(HGetFInfo(vRef, subID, "\pthree.txt", &again) == noErr);
	CHECK(FSMakeFSSpec(vRef, subID, "\pthree.txt", &spec) == noErr);
	CHECK(FSpSetFLock(&spec) == noErr && FSpDelete(&spec) != noErr && FSpRstFLock(&spec) == noErr);
	CHECK(HCreate(vRef, subID, "\pfour.txt", 'ttxt', 'TEXT') == noErr);
	FSSpec spec4;
	CHECK(FSMakeFSSpec(vRef, subID, "\pfour.txt", &spec4) == noErr);
	// Exchanging needs a volume that supports it (APFS gives paramErr); where it works the two files trade names
	{ OSErr ex = FSpExchangeFiles(&spec, &spec4); CHECK(ex == noErr || ex == paramErr); }
	// A partial HFS path, and a name with colons, find items
	CHECK(FSMakeFSSpec(vRef, subID, "\p:three.txt", &spec) == noErr);
	CHECK(FSpDirCreate(&dirSpec, 0, &dupID) == dupFNErr);

	// FSRef calls
	FSRef subRef, newRef;
	UniChar uname[8] = { 'd', 'e', 'e', 'p' };
	UInt32 deepID = 0;
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) == noErr);
	CHECK(FSCreateDirectoryUnicode(&dirRef, 4, uname, kFSCatInfoNone, NULL, &subRef, NULL, &deepID) == noErr && deepID != 0);
	UniChar renamed[8] = { 'd', 'e', 'e', 'p', '2' };
	CHECK(FSRenameUnicode(&subRef, 5, renamed, 0, &newRef) == noErr);
	CHECK(FSRenameUnicode(&newRef, 4, uname, 0, &subRef) == noErr);
	UniChar ename[8] = { 'e', 'm', 'p', 't', 'y' };
	CHECK(FSCreateFileUnicode(&subRef, 5, ename, kFSCatInfoNone, NULL, &ref, NULL) == noErr);
	CHECK(FSMoveObject(&ref, &dirRef, &newRef) == noErr);
	FSRef other;
	UniChar oname[8] = { 'o', 't', 'h', 'e', 'r' };
	CHECK(FSCreateFileUnicode(&dirRef, 5, oname, kFSCatInfoNone, NULL, &other, NULL) == noErr);
	{ OSErr ex = FSExchangeObjects(&newRef, &other); CHECK(ex == noErr || ex == paramErr); }
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) == noErr);
	CHECK(FSMakeFSRefUnicode(&dirRef, 5, (UniChar[]) { 'e', 'm', 'p', 't', 'y' }, 0, &newRef) == noErr);

	// Forks: iterating, creating and deleting the resource fork, the list of open forks
	// QUIRK file_manager_hfs_quirk_forks: every file has a data fork and a resource fork for the iteration, creating a
	// fork that exists succeeds, and so does deleting a resource fork that is not there
	CatPositionRec iterator = { 0 };
	HFSUniStr255 forkName;
	SInt64 forkSize;
	UInt64 physical;
	HFSUniStr255 rsrc;
	FSGetResourceForkName(&rsrc);
	CHECK(FSIterateForks(&newRef, &iterator, &forkName, &forkSize, &physical) == noErr && forkName.length == 0);
	CHECK(FSIterateForks(&newRef, &iterator, &forkName, &forkSize, &physical) == noErr && forkName.length == rsrc.length);
	CHECK(FSIterateForks(&newRef, &iterator, &forkName, &forkSize, &physical) == errFSNoMoreItems);
	CHECK(FSCreateFork(&newRef, rsrc.length, rsrc.unicode) == noErr);
	CHECK(FSCreateFork(&newRef, rsrc.length, rsrc.unicode) == noErr);
	CHECK(FSCreateFork(&newRef, 2, (UniChar[]) { 'x', 'y' }) == errFSBadForkName);
	CHECK(FSDeleteFork(&newRef, rsrc.length, rsrc.unicode) == noErr);
	CHECK(FSDeleteFork(&newRef, rsrc.length, rsrc.unicode) == noErr);
	CHECK(FSDeleteFork(&newRef, 2, (UniChar[]) { 'x', 'y' }) == errFSBadForkName);
	FSIORefNum fork;
	CHECK(FSOpenFork(&newRef, 0, NULL, fsRdPerm, &fork) == noErr);
	FSForkInfo forkInfo;
	FSIORefNum actual = 0;
	HFSUniStr255 gotName;
	FSRef gotRef;
	CHECK(FSGetForkCBInfo(fork, 0, NULL, &actual, &forkInfo, &gotRef, &gotName) == noErr && actual == fork && gotName.length == 0 && forkInfo.logicalEOF == 0);
	CHECK(FSCompareFSRefs(&gotRef, &newRef) == noErr);
	short it = 0;
	CHECK(FSGetForkCBInfo(0, 0, &it, &actual, &forkInfo, NULL, NULL) == noErr && actual == fork && it == 1);
	CHECK(FSGetForkCBInfo(0, 0, &it, &actual, &forkInfo, NULL, NULL) == errFSNoMoreItems);
	CHECK(FSCloseFork(fork) == noErr);
	CHECK(FSGetForkCBInfo(fork, 0, NULL, &actual, &forkInfo, NULL, NULL) == fnOpnErr);   // file_manager_hfs_quirk_fork_cb_info_closed

	// Resource files by specification, and the size of a resource on disk
	FSSpec resSpec;
	CHECK(FSMakeFSSpec(vRef, dirID, "\pdata.rsrc", &resSpec) == fnfErr);
	FSpCreateResFile(&resSpec, 'RSED', 'rsrc', 0);
	CHECK(ResError() == noErr);
	short res = FSpOpenResFile(&resSpec, fsRdWrPerm);
	CHECK(res > 0 && ResError() == noErr && Count1Resources('TEST') == 0);
	CloseResFile(res);
	// A resource file with one resource ('TEST' 200, five bytes), written as the bytes of the file format
	{
		unsigned char fork[315];
		char resPath[300];
		memset(fork, 0, sizeof(fork));
		fork[2] = 1; fork[6] = 1; fork[7] = 9; fork[11] = 9; fork[15] = 50;   // data at 256, map at 265, lengths 9 and 50
		fork[259] = 5; memcpy(fork + 260, "12345", 5);                       // the data block: length and bytes
		memcpy(fork + 265, fork, 16);
		fork[265 + 25] = 28; fork[265 + 27] = 50;                            // type list at 28, name list at 50
		fork[265 + 28 + 1] = 0;                                              // one type
		memcpy(fork + 265 + 30, "TEST", 4);
		fork[265 + 35] = 0; fork[265 + 37] = 10;                             // one resource, reference list at 10
		fork[265 + 38 + 1] = 200; fork[265 + 40] = 0xFF; fork[265 + 41] = 0xFF;   // ID 200, no name
		snprintf(resPath, sizeof(resPath), "%s/data.rsrc", dir);
		CHECK(setxattr(resPath, "com.apple.ResourceFork", fork, sizeof(fork), 0, 0) == 0);
	}
	res = HOpenResFile(vRef, dirID, "\pdata.rsrc", fsRdPerm);
	CHECK(res > 0);
	Handle got = Get1Resource('TEST', 200);
	CHECK(got && GetHandleSize(got) == 5 && GetResourceSizeOnDisk(got) == 5);
	CHECK(GetResourceSizeOnDisk(NewHandle(4)) == -1);
	CloseResFile(res);

	// Volumes
	ParamBlockRec empty0;
	memset(&empty0, 0, sizeof(empty0));
	HParamBlockRec hpb;
	Str255 volName;
	memset(&hpb, 0, sizeof(hpb));
	hpb.volumeParam.ioNamePtr = volName;
	hpb.volumeParam.ioVRefNum = vRef;
	hpb.volumeParam.ioVolIndex = 0;
	CHECK(PBHGetVInfoSync(&hpb) == noErr && volName[0] > 0 && hpb.volumeParam.ioVAlBlkSiz > 0 && hpb.volumeParam.ioVNmAlBlks > 0);
	XVolumeParam xvp;
	memset(&xvp, 0, sizeof(xvp));
	xvp.ioNamePtr = volName;
	xvp.ioVRefNum = vRef;
	CHECK(PBXGetVolInfoSync(&xvp) == noErr && xvp.ioVTotalBytes > 0 && xvp.ioVFreeBytes <= xvp.ioVTotalBytes);
	// GUESS: a partial pathname (no colon) that is not a volume name, with a valid volume reference number, gives that volume's information;
	// without a volume reference number it is the default volume
	Str255 folderName;   // the call writes the volume name into the name it is given
	memset(&hpb, 0, sizeof(hpb));
	memcpy(folderName, "\pNoSuchFolder", 14);
	hpb.volumeParam.ioNamePtr = folderName;
	hpb.volumeParam.ioVRefNum = vRef;
	hpb.volumeParam.ioVolIndex = -1;
	CHECK(PBHGetVInfoSync(&hpb) == noErr && hpb.volumeParam.ioVAlBlkSiz > 0);
	memset(&hpb, 0, sizeof(hpb));
	memcpy(folderName, "\pNoSuchFolder", 14);
	hpb.volumeParam.ioNamePtr = folderName;
	hpb.volumeParam.ioVolIndex = -1;
	// (observed on macOS 10.14.4: a name that is not a volume's, with no volume number, answers the default volume)
	CHECK(PBHGetVInfoSync(&hpb) == noErr && hpb.volumeParam.ioVRefNum == -100);
	memset(&hpb, 0, sizeof(hpb));
	hpb.volumeParam.ioVolIndex = 50;
	CHECK(PBHGetVInfoSync(&hpb) == nsvErr);
	CHECK(HSetVol(NULL, vRef, dirID) == noErr);
	SInt16 gv; SInt32 gd;
	CHECK(HGetVol(volName, &gv, &gd) == noErr && gd == dirID && gv == vRef);
	CHECK(HSetVol(NULL, vRef, 0x7ffffff0) == fnfErr);   // file_manager_hfs_quirk_unknown_directory_id
	CHECK(HGetFInfo(vRef, 0x7ffffff0, "\px", &again) == fnfErr && HDelete(vRef, 0x7ffffff0, "\px") == fnfErr);
	CHECK(PBUnmountVol(&empty0) != noErr);

	// QUIRK file_manager_hfs_quirk_vol_mount_info_param_err, ..._server_calls
	ParamBlockRec empty;
	memset(&empty, 0, sizeof(empty));
	CHECK(PBGetVolMountInfoSize(&empty) == paramErr && PBGetVolMountInfo(&empty) == paramErr);
	HParamBlockRec hempty;
	memset(&hempty, 0, sizeof(hempty));
	CHECK(PBHGetLogInInfoSync(&hempty) == unimpErr && PBGetUGEntrySync(&hempty) == paramErr && PBGetForeignPrivsSync(&hempty) == paramErr);
	DTPBRec dtp;
	memset(&dtp, 0, sizeof(dtp));
	CHECK(PBDTGetPath(&dtp) == extFSErr && PBDTOpenInform(&dtp) == extFSErr && PBDTGetAPPLSync(&dtp) == rfNumErr && PBDTGetIconSync(&dtp) == rfNumErr);
	CHECK(PBDTGetIconInfoSync(&dtp) == rfNumErr && dtp.ioResult == rfNumErr && PBDTGetIconInfoSync(NULL) == paramErr);

	// File ID references; a volume without them (APFS) gives paramErr for all three calls
	HParamBlockRec fid;
	memset(&fid, 0, sizeof(fid));
	fid.fidParam.ioNamePtr = (StringPtr) "\pthree.txt";
	fid.fidParam.ioVRefNum = vRef;
	fid.fidParam.ioSrcDirID = subID;
	OSErr fidErr = PBCreateFileIDRefSync(&fid);
	CHECK(fidErr == noErr || fidErr == paramErr);
	if (fidErr == noErr)
	{
		CHECK(fid.fidParam.ioFileID != 0);
		SInt32 fileID = fid.fidParam.ioFileID;
		memset(&fid, 0, sizeof(fid));
		fid.fidParam.ioNamePtr = volName;
		fid.fidParam.ioVRefNum = vRef;
		fid.fidParam.ioFileID = fileID;
		CHECK(PBResolveFileIDRefSync(&fid) == noErr && fid.fidParam.ioSrcDirID == subID && volName[0] == 9);
		CHECK(PBDeleteFileIDRefSync(&fid) == noErr);
		CHECK(PBResolveFileIDRefSync(&fid) == fidNotFound);
	}

	// Aliases by path and by specification
	AliasHandle alias = NULL;
	char hfsPath[512];
	snprintf(hfsPath, sizeof(hfsPath), "Macintosh HD%s", dir);
	for (char* c = hfsPath; *c; c++) if (*c == '/') *c = ':';
	(void) hfsPath;
	CHECK(FSNewAliasMinimal(&dirRef, &alias) == noErr && alias != NULL);
	FSRef resolved;
	Boolean changed = true;
	CHECK(FSResolveAlias(NULL, alias, &resolved, &changed) == noErr && !changed && FSCompareFSRefs(&resolved, &dirRef) == noErr);
	FSSpec aliasTarget;
	CHECK(ResolveAlias(NULL, alias, &aliasTarget, &changed) == noErr);
	CHECK(FSUpdateAlias(NULL, &dirRef, alias, &changed) == noErr);

	// Notifications of a directory
	CHECK(FNNotify(&dirRef, kFNDirectoryModifiedMessage, 0) == noErr);

	// QUIRK file_manager_hfs_quirk_set_dir_access: PBHSetDirAccess applies ioACAccess & 0777 with chmod, keeps the
	// owner's rwx bits, ignores the owner and group IDs and answers noErr when chmod fails
	{
		HParamBlockRec acc;
		struct stat ast;
		char accPath[400];
		SInt32 accID = 0;
		CHECK(DirCreate(vRef, dirID, "\paccsub", &accID) == noErr && accID != 0);
		static const int modes[] = { 0755, 0700, 0750 };
		for (int i = 0; i < 3; i++)
		{
			memset(&acc, 0, sizeof(acc));
			acc.accessParam.ioVRefNum = vRef;
			acc.accessParam.ioDirID = accID;
			acc.accessParam.ioACOwnerID = 0x7fff;   // ignored
			acc.accessParam.ioACGroupID = 0x7fff;
			acc.accessParam.ioACAccess = modes[i];
			CHECK(PBHSetDirAccessSync(&acc) == noErr && acc.accessParam.ioResult == noErr);
			snprintf(accPath, sizeof(accPath), "%s/accsub", dir);
			CHECK(stat(accPath, &ast) == 0 && (ast.st_mode & 0777) == (mode_t) modes[i] && ast.st_uid == getuid());
			memset(&acc, 0, sizeof(acc));
			acc.accessParam.ioVRefNum = vRef;
			acc.accessParam.ioDirID = accID;
			CHECK(PBHGetDirAccessSync(&acc) == noErr && acc.accessParam.ioACAccess == modes[i] && acc.accessParam.ioACOwnerID == (SInt32) getuid());
		}
		memset(&acc, 0, sizeof(acc));
		acc.accessParam.ioVRefNum = vRef;
		acc.accessParam.ioDirID = accID;
		acc.accessParam.ioACAccess = 0;
		CHECK(PBHSetDirAccessSync(&acc) == noErr);
		CHECK(stat(accPath, &ast) == 0 && (ast.st_mode & 0777) == 0700);
		memset(&acc, 0, sizeof(acc));
		acc.accessParam.ioVRefNum = vRef;
		acc.accessParam.ioDirID = dirID;
		acc.accessParam.ioNamePtr = (StringPtr) "\pno-such-dir";
		acc.accessParam.ioACAccess = 0700;
		CHECK(PBHSetDirAccessSync(&acc) == fnfErr);
		// a directory of another user, whose mode cannot be changed, still answers noErr
		struct stat rst;
		FSRef procRef;
		FSCatalogInfo procCat;
		if (getuid() != 0 && stat("/proc", &rst) == 0 && rst.st_uid != getuid()
			&& FSPathMakeRef((const UInt8*) "/proc", &procRef, NULL) == noErr
			&& FSGetCatalogInfo(&procRef, kFSCatInfoNodeID | kFSCatInfoVolume, &procCat, NULL, NULL, NULL) == noErr)
		{
			memset(&acc, 0, sizeof(acc));
			acc.accessParam.ioVRefNum = procCat.volume;
			acc.accessParam.ioDirID = procCat.nodeID;
			acc.accessParam.ioACAccess = 0;
			CHECK(chmod("/proc", 0) != 0);
			CHECK(PBHSetDirAccessSync(&acc) == noErr);
		}
	}

	// clean up
	char cmd[300];
	snprintf(cmd, sizeof(cmd), "chmod -R u+w %s; rm -rf %s", dir, dir);
	system(cmd);
	printf(g_failures ? "FAILED %d checks\n" : "PASS file_manager_hfs\n", g_failures);
	return g_failures != 0;
}
#endif
