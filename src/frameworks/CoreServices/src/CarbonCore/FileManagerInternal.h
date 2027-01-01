/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _CS_FILEMANAGER_INTERNAL_H
#define _CS_FILEMANAGER_INTERNAL_H

// What the files of the File Manager implementation share (FileManager.cpp, FileManagerHFS.cpp)
#include <CarbonCore/Resources.h>
#include <CarbonCore/Files.h>
#include "FileContent.h"
#include <string>
#include <vector>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/mount.h>

// Darling presents the root file system as the one volume. It carries the reference number the startup
// volume has on macOS and the volume name below.
static const FSVolumeRefNum kBootVolumeRefNum = -100;
static const char kBootVolumeName[] = "Macintosh HD";

// What a program of the classic Mac OS (68k, or a PowerPC one of InterfaceLib) sees of a volume's place in the system: a drive of its own
// and a disk driver, with the file system ID of HFS, 0. Every volume here is a local disk. Drive numbers 1 and 2 are the floppy drives
// (Inside Macintosh: Files, "The Drive Queue"), so the startup volume is on drive 8 and each further volume on the next one; the driver
// reference number is that of the SCSI disk at ID 0 (Inside Macintosh: Devices, the unit table). The volume of an image that has a
// floppy's tracks as recorded is in a floppy drive, whose driver is the Disk Driver (Inside Macintosh volume II, "The Disk Driver").
static const SInt16 kClassicDiskDriverRefNum = -33;
static const SInt16 kClassicFloppyDriverRefNum = -5;
static const SInt16 kClassicFirstDrive = 8;
// As many as a Macintosh had. The disks of further images are on drives like other volumes.
static const int kClassicFloppyDrives = 3;
SInt16 fsClassicDriveNumber(FSVolumeRefNum vRefNum);
SInt16 fsClassicDriverRefNum(FSVolumeRefNum vRefNum);
// A floppy drive (number 1 and up) exists once a floppy has been in it and stays when the disk is gone: false if there is no such
// drive, else the volume in it, 0 for none, and the size of its disk
bool fsClassicFloppyDrive(SInt16 drive, FSVolumeRefNum* vRefNum, uint32_t* blocks);
// What the volume calls of a classic program take for a volume reference number: a drive number gives its volume, others stay
SInt16 fsClassicVolumeOfDrive(SInt16 number);
// true once LaunchCFMApp has said that the program of this process is a classic one
extern bool g_fsClassicProgram;

// A volume of the File Manager. The startup volume is the root file system, mounted at "/", with the reference number
// above and the name above; the others are the mounts below /Volumes (disk images), numbered in the order they appear
// (FileManagerVolumes.cpp).
struct FSVolume
{
	FSVolumeRefNum vRefNum;
	std::string mountPoint;
	std::string name;
	bool readOnly;
	struct statfs info;
};
// Every volume, the startup volume first
bool fsVolumeList(std::vector<FSVolume>& out);
bool fsVolumeByRefNum(FSVolumeRefNum vRefNum, FSVolume& out);
// By name, ignoring case
bool fsVolumeByName(const std::string& name, FSVolume& out);
// The volume that holds the path
bool fsVolumeForPath(const std::string& path, FSVolume& out);
FSVolumeRefNum fsVolumeRefNumForPath(const std::string& path);
// Whether the directory at the path is the root of a file system (a mount point), and whether it is the root of a volume (the mount point of
// a volume the list has, which the hidden file systems are not)
bool fsPathIsMountPoint(const std::string& path, const struct stat& st);
bool fsPathIsVolumeRoot(const std::string& path, const struct stat& st);

// Node IDs of directories handed out by the catalog calls, so that a directory ID can be turned back into
// a path. Only directories this process has looked at can be found.
void nodeIDsForPath(const std::string& path, const struct stat& st, uint32_t* nodeID, uint32_t* parentID);
// The volume the directory is on may be given (the IDs of directories of different volumes can be the same)
bool dirNodeIDToPath(uint32_t nodeID, std::string& path, const FSVolume* volume = nullptr);

// The file control block table of Inside Macintosh: Files ("File Control Blocks"): a reference number is the offset of the
// open fork's 94-byte block in the table (whose first word is its length), so the reference numbers of forks are
// kFCBSize apart. A fork's block is made when it is opened and cleared when it is closed.
static const int kFCBSize = 94;
// The reference numbers of forks: the first, and how many there are (the table has a block for each). They are above the reference
// numbers of resource files, which count up from 1.
static const int kFirstForkRefNum = 0x100;
static const int kForkRefNumCount = 64;
void fcbForkOpened(FSIORefNum refNum);
void fcbForkClosed(FSIORefNum refNum);

// The default directory, which HSetVol sets and a directory ID of 0 names in the calls that take one: the working directory of the
// process until HSetVol is called (FileManagerHFS.cpp).
std::string hfsDefaultDirectory();
OSErr fsSpecError(int err);

// The path an FSRef stands for (FileManager.cpp)
bool FSRefMakePath(const FSRef* fsref, std::string& out);

// Unmounts and ejects the volume mounted at the path through DiskArbitration (FileManagerVolumes.cpp)
OSStatus fsEjectVolumeMount(const std::string& mountPoint);
// Unmounts it and leaves its disk attached
OSStatus fsUnmountVolumeMount(const std::string& mountPoint, bool force);

// A reference to the item at a path, taking a symbolic link at the end of the path for the item itself. The public
// FSPathMakeRef() follows such a link, but a reference the File Manager makes for an item it created, moved or
// listed must name that item and not what a link points to.
static inline OSStatus fsRefOfItem(const uint8_t* path, FSRef* ref, Boolean* isDirectory)
{
	return FSPathMakeRefWithOptions(path, kFSPathMakeRefDoNotFollowLeafSymlink, ref, isDirectory);
}

__attribute__((visibility("hidden"))) OSStatus folderRefAtPath(const char* path, Boolean createFolder, FSRef* location);
__attribute__((visibility("hidden"))) OSStatus findBuiltInFolder(long volume, OSType type, Boolean create, FSRef* location);
__attribute__((visibility("hidden"))) void appendBuiltInFolderTypes(std::vector<OSType>& types);

// The directory a (volume, directory ID) pair names: the default directory for ID 0 (the root of the volume when another volume
// than the default one is named), the root of the volume for fsRtDirID, else a directory seen before (FileManagerHFS.cpp)
OSErr hfsBaseDirectory(SInt16 vRefNum, SInt32 dirID, std::string& path);
// The path of the item a (volume, directory ID, name) triple names; the name may be an HFS path (FileManagerHFS.cpp)
OSErr hfsPath(SInt16 vRefNum, SInt32 dirID, ConstStr255Param name, std::string& out);
// The path of the item of directory dir that the HFS name (UTF-8) names, whose case need not match (FileManagerHFS.cpp)
std::string fsChildPath(const std::string& dir, const std::string& hfsName);
// A file that only exists as its AppleDouble sidecar "._name" (FileManagerHFS.cpp): found without writing anything, and given an empty
// data file when a program opens one of its forks
bool fsSidecarOnly(const std::string& path, std::string* sidecar);
bool fsIsAppleDouble(const std::string& path);
bool fsStatOrSidecar(const std::string& path, struct stat* st);
ssize_t fsGetxattrOrSidecar(const std::string& path, const char* name, void* value, size_t size);
bool fsMakeFileOfSidecar(const std::string& path);

// The Carbon name "a/b" is the BSD name "a:b": the two characters are swapped between the two sides of the File Manager.
std::string bsdNameOfHFSName(std::string name);
std::string hfsNameOfBSDName(std::string name);

// The names that the HFS calls and FSSpecs hold are Pascal strings in Mac OS Roman, while the file system's names are UTF-8.
// hfsNameToUTF8 is the UTF-8 of the bytes of such a name; utf8ToHFSName gives the Mac OS Roman of a UTF-8 name, or the name's own bytes
// when it has a character that Mac OS Roman lacks (or is not UTF-8), so that it can still be told apart and opened (hfsNameToUTF8 takes such bytes back as they are).
std::string hfsNameToUTF8(const unsigned char* bytes, size_t length);
std::string utf8ToHFSName(const std::string& name);
// CFString's UTF-8 decoder reads a lone byte A9 as U+FFFD instead of failing, so only bytes that come back unchanged are UTF-8.
// It drops a leading byte order mark, which is part of a name.
bool isUTF8(const unsigned char* bytes, size_t length);

#if !__LP64__
std::string fsSpecDirectory(SInt16 vRefNum, SInt32 dirID, bool* ok);

bool fsSpecIsRootName(ConstStr255Param name, FSVolume* volume);
void fillRootFSSpec(FSSpec* spec, const FSVolume& volume);
bool fsSpecPath(const FSSpec* spec, std::string& path);
OSErr fsSpecForPath(const std::string& path, FSSpec* spec);
#endif

// A look at an open fork
struct ForkSnapshot
{
	std::string path;
	bool resourceFork;
	SInt8 permissions;
	SInt64 position;
	SInt64 logicalSize;
};
bool forkSnapshotForRefNum(FSIORefNum refNum, ForkSnapshot* out);
// The file of an open resource file (Resources.cpp), by the Resource Manager's reference number, for the calls that describe access paths
bool _ResourceFileForRefNum(ResFileRefNum refNum, std::string* path, bool* resourceFork, SInt8* permissions, int64_t* forkLength);
// The bytes of the fork that an open resource file was read from (Resources.cpp), as they are in the file now
bool _ResourceFileForkContents(ResFileRefNum refNum, std::vector<uint8_t>* contents);
// The Resource Manager closed the file refNum (FileManager.cpp): the access path the File Manager made for it goes too
void _FSResourceFileClosed(FSIORefNum refNum);
std::vector<FSIORefNum> openForkRefNums();
int openForkDescriptor(FSIORefNum refNum);
// Stores what was written to an open resource fork (FileManager.cpp), for FSFlushFork
OSErr fsFlushResourceFork(FSIORefNum forkRefNum);

#endif
