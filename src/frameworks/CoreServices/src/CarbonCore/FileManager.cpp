/*
This file is part of Darling.

Copyright (C) 2012-2020 Lubos Dolezel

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

#include <CarbonCore/MixedModeCallable.h>
#include <CoreServices/FileManager.h>
#include <CarbonCore/Folders.h>
#include <CarbonCore/Files.h>
#include <cstdlib>
#include <string>
#include <cstring>
#include <sys/stat.h>
#include <sys/attr.h>
#include <sys/types.h>
#include <unistd.h>
#include <algorithm>
#include <memory>
#include <errno.h>
#include <iconv.h>
#include <alloca.h>
#include <limits.h>
#include <libgen.h>
#include <sstream>
#include <fstream>
#include <map>
#include <set>
#include <regex.h>
#include <fcntl.h>
#include <vector>
#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/Resources.h>
#include <sys/xattr.h>
#include <sys/time.h>
#include <pwd.h>
#include <sys/mount.h>
#include <sys/stdio.h>
#include <copyfile.h>
#include <mutex>
#include <errno.h>
#include <darling/emulation/linux_premigration/ext/file_handle.h>

#include "FileManagerInternal.h"
#include "FileManagerWork.h"

#define STUB() printf("STUB %s\n", __PRETTY_FUNCTION__);

// Is the current user member of the specified group?
static bool hasgid(gid_t gid);


// A symbolic link at the end of the path is followed: the reference is to the item it leads to, and a link that
// leads nowhere gives fnfErr (macOS 10.14.4 and 26.7.3). kFSPathMakeRefDoNotFollowLeafSymlink refers to the link
// itself. Test: tests/src/fsref_follow_symlink.c
OSStatus FSPathMakeRef(const uint8_t* path, FSRef* fsref, Boolean* isDirectory)
{
	return FSPathMakeRefWithOptions(path, 0, fsref, isDirectory);
}

OSStatus FSPathMakeRefWithOptions(const uint8_t* path, long options, FSRef* fsref, Boolean* isDirectory)
{
	if (!path || !fsref)
		return paramErr;

	int flags = 1;
	if (options & kFSPathMakeRefDoNotFollowLeafSymlink)
		flags = 0;

	int err = sys_name_to_handle((const char*) path, (RefData*) fsref, flags);
	if (err != 0)
		return fnfErr;

	if (isDirectory)
	{
		struct stat st;

		if (options & kFSPathMakeRefDoNotFollowLeafSymlink)
			err = lstat((const char*) path, &st);
		else
			err = stat((const char*) path, &st);

		if (err == 0)
			*isDirectory = S_ISDIR(st.st_mode);
		else
			*isDirectory = 0;
	}

	return noErr; 
}

bool FSRefMakePath(const FSRef* fsref, std::string& out)
{
	if (!fsref)
		return false;

	char name[4096];
	int ret = sys_handle_to_name((RefData*) fsref, name);
	if (ret != 0)
		return false;

	out = name;
	return true;
}

OSStatus FSCompareFSRefs(const FSRef* ref1, const FSRef* ref2)
{
	if (!ref1 || !ref2)
		return paramErr;

	std::string path1, path2;
	struct stat st1, st2;

	if (!FSRefMakePath(ref1, path1) || !FSRefMakePath(ref2, path2))
		return fnfErr;

	if (lstat(path1.c_str(), &st1) != 0 || lstat(path2.c_str(), &st2) != 0)
		return fnfErr;

	if (st1.st_dev != st2.st_dev)
		return diffVolErr;

	return (st1.st_ino == st2.st_ino) ? noErr : errFSRefsDifferent;
}

OSStatus FSDeleteObject(const FSRef* fsref)
{
	std::string path;
	if (FSRefMakePath(fsref, path))
	{
		// a folder has to be empty; a symbolic link is removed itself
		struct stat st;
		if (::lstat(path.c_str(), &st) == -1
			|| (S_ISDIR(st.st_mode) ? ::rmdir(path.c_str()) : ::unlink(path.c_str())) == -1)
			return fsSpecError(errno);
		return noErr;
	}
	return fnfErr;
}

OSStatus FSRefMakePath(const FSRef* fsref, uint8_t* path, uint32_t maxSize)
{
	std::string rpath;

	if (!fsref || !path || !maxSize)
		return paramErr;

	if (!FSRefMakePath(fsref, rpath))
		return fnfErr;

	strncpy((char*) path, rpath.c_str(), maxSize);
	path[maxSize-1] = 0;

	return noErr;
}

// Darling presents the root file system as the one volume (see FileManagerInternal.h for its reference
// number and name).

// Node IDs of directories handed out by FSGetCatalogInfo, so that a directory ID can be turned
// back into a path (PBMakeFSRefSync). Only directories this process has looked at can be found. The IDs of
// directories on different volumes can be the same (the root directory of every volume is fsRtDirID), so the
// paths seen for an ID are kept, the newest last.
static std::map<uint32_t, std::vector<std::string>> g_dirNodeIDs;
static std::mutex g_dirNodeIDsLock;

static void rememberDirectory(uint32_t nodeID, const std::string& path)
{
	std::vector<std::string>& paths = g_dirNodeIDs[nodeID];
	paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
	paths.push_back(path);
	if (paths.size() > 8)
		paths.erase(paths.begin());
}

static const uint32_t kFirstUserNodeID = 16;
static const uint32_t kMovedNodeIDBase = 0x40000000;

static uint32_t catalogNodeID(const struct stat& st)
{
	const uint32_t id = (uint32_t) st.st_ino;
	if (id >= kFirstUserNodeID)
		return id;
	const uint32_t device = (uint32_t) (((uint64_t) st.st_dev * 2654435761u) >> 12) & 0x03FFFFFF;
	return kMovedNodeIDBase + (device << 4) + id;
}

// The root directory of a volume has node ID fsRtDirID and parent ID fsRtParID; other items use their inode
// number (catalogNodeID), the closest thing to a catalog node ID.
void nodeIDsForPath(const std::string& path, const struct stat& st, uint32_t* nodeID, uint32_t* parentID)
{
	// (the mount point test looks at the file system, so it runs outside the lock)
	const bool root = fsPathIsVolumeRoot(path, st);
	size_t slash = path.find_last_of('/');
	std::string parent = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
	struct stat pst;
	bool parentIsRoot = false, parentKnown = false;
	if (!root)
	{
		parentKnown = ::stat(parent.c_str(), &pst) == 0;
		parentIsRoot = parentKnown && fsPathIsVolumeRoot(parent, pst);
	}

	std::lock_guard<std::mutex> lock(g_dirNodeIDsLock);

	if (root)
	{
		*nodeID = fsRtDirID;
		*parentID = fsRtParID;
		rememberDirectory(fsRtDirID, path);
		return;
	}

	*nodeID = catalogNodeID(st);
	if (S_ISDIR(st.st_mode))
		rememberDirectory(*nodeID, path);

	if (parentIsRoot)
	{
		*parentID = fsRtDirID;
		rememberDirectory(fsRtDirID, parent);
	}
	else if (parentKnown)
	{
		*parentID = catalogNodeID(pst);
		rememberDirectory(*parentID, parent);
	}
	else
		*parentID = 0;
}

// The directory with the ID. Of several directories with the same ID, the newest one on the given volume
// (the newest one on any volume when none is given).
bool dirNodeIDToPath(uint32_t nodeID, std::string& path, const FSVolume* volume)
{
	if (volume && nodeID == (uint32_t) fsRtDirID)
	{
		path = volume->mountPoint;
		return true;
	}

	std::vector<std::string> candidates;
	{
		std::lock_guard<std::mutex> lock(g_dirNodeIDsLock);
		auto it = g_dirNodeIDs.find(nodeID);
		if (it == g_dirNodeIDs.end())
			return false;
		candidates = it->second;
	}
	for (size_t i = candidates.size(); i-- > 0;)
	{
		FSVolume holder;
		if (!volume || (fsVolumeForPath(candidates[i], holder) && holder.mountPoint == volume->mountPoint))
		{
			path = candidates[i];
			return true;
		}
	}
	return false;
}

// The Finder information of the extended attribute is big-endian, and in an FSCatalogInfo it is in the byte order of the program: a FileInfo and
// an ExtendedFileInfo, or for a folder a FolderInfo and an ExtendedFolderInfo. This turns the 32 bytes from one into the other.
// Mojave 10.14.4, i386 and x86_64; test: tests/src/file_manager_finder_info.c.
static void swapFinderInfo(uint8_t info[32], bool isFolder)
{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	// The widths of the fields: type, creator, flags, location, reserved; four reserved, flags, reserved, put away folder
	static const uint8_t file[] = { 4, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4 };
	// Window bounds, flags, location, reserved; scroll position, reserved, flags, reserved, put away folder
	static const uint8_t folder[] = { 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 2, 2, 4 };
	const uint8_t* widths = isFolder ? folder : file;
	const size_t count = isFolder ? sizeof(folder) : sizeof(file);

	for (size_t i = 0; i < count; info += widths[i++])
		std::reverse(info, info + widths[i]);
#endif
}

OSStatus FSGetCatalogInfo(const FSRef* ref, uint32_t infoBits, FSCatalogInfo* infoOut, HFSUniStr255* nameOut, FSSpecPtr fsspec, FSRef* parentDir)
{
	std::string path;

	if (!ref)
		return paramErr;
	if (!FSRefMakePath(ref, path))
		return fnfErr;

	if (nameOut)
	{
		// The name is the item's own name (the last path component), counted in UTF-16 units.
		size_t slash = path.find_last_of('/');
		std::string leaf = (slash == std::string::npos || slash + 1 == path.length()) ? path : path.substr(slash + 1);
		// QUIRK: the name is the HFS name, with a slash where the BSD name has a colon. Not documented.
		// Evidence: black-box observation on macOS 10.14.4 (tier 2).
		// Test: tests/src/file_manager_unicode.c (test_quirk_names_swap_slash_and_colon)
		leaf = hfsNameOfBSDName(leaf);
		CFStringRef cfstr = CFStringCreateWithCString(NULL, leaf.c_str(), kCFStringEncodingUTF8);

		nameOut->length = 0;
		if (cfstr)
		{
			nameOut->length = std::min<CFIndex>(CFStringGetLength(cfstr), 255);
			CFStringGetCharacters(cfstr, CFRangeMake(0, nameOut->length), nameOut->unicode);
			CFRelease(cfstr);
		}
	}

	if (parentDir)
	{
		// The directory the item is in; the root directory of a volume gives a reference to itself, so that
		// its path is that of the root (as on Mojave 10.14.4, where it is a reference apart from the root's).
		// parentDir may be the same FSRef as ref.
		struct stat st;

		if (::stat(path.c_str(), &st) != 0)
			return fsSpecError(errno);

		std::string parent = path;
		if (!fsPathIsVolumeRoot(path, st))
		{
			size_t slash = path.find_last_of('/');
			parent = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
		}

		OSStatus err = FSPathMakeRef((const uint8_t*) parent.c_str(), parentDir, nullptr);
		if (err != noErr)
			return err;
	}

	if (infoOut && infoBits != kFSCatInfoNone)
	{
		struct stat st;

		memset(infoOut, 0, sizeof(*infoOut));

		if (::stat(path.c_str(), &st) != 0)
			return fsSpecError(errno);

		if (infoBits & kFSCatInfoNodeFlags)
		{
			if (S_ISDIR(st.st_mode))
				infoOut->nodeFlags = kFSNodeIsDirectoryMask;
		}

		if (infoBits & kFSCatInfoVolume)
			infoOut->volume = fsVolumeRefNumForPath(path);

		if (infoBits & (kFSCatInfoParentDirID|kFSCatInfoNodeID))
		{
			uint32_t nodeID, parentID;
			nodeIDsForPath(path, st, &nodeID, &parentID);
			if (infoBits & kFSCatInfoNodeID)
				infoOut->nodeID = nodeID;
			if (infoBits & kFSCatInfoParentDirID)
				infoOut->parentDirID = parentID;
		}

		const std::string& content = fsContentPath(path);
		if (infoBits & kFSCatInfoDataSizes)
		{
			struct stat cst = st;
			if (&content != &path)
				::stat(content.c_str(), &cst);
			infoOut->dataLogicalSize = cst.st_size;
			infoOut->dataPhysicalSize = cst.st_blocks*512;
		}

		if (infoBits & kFSCatInfoRsrcSizes)
		{
			// the resource fork is the extended attribute (a directory has none)
			const ssize_t rsrc = S_ISDIR(st.st_mode) ? -1 : ::getxattr(content.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
			infoOut->rsrcLogicalSize = rsrc > 0 ? (UInt64) rsrc : 0;
			infoOut->rsrcPhysicalSize = rsrc > 0 ? (((UInt64) rsrc + 4095) & ~(UInt64) 4095) : 0;
		}
		
		int uaccess;
		
		if (st.st_uid == getuid())
			uaccess = st.st_mode & 0700;
		else if (hasgid(st.st_gid))
			uaccess = st.st_mode & 070;
		else
			uaccess = st.st_mode & 07;

		if (infoBits & kFSCatInfoPermissions)
		{
			const uid_t uid = getuid();

			infoOut->permissions.userID = st.st_uid;
			infoOut->permissions.groupID = st.st_gid;
			infoOut->permissions.mode = st.st_mode & 07777;
			infoOut->permissions.userAccess = uaccess;
		}

		if (infoBits & kFSCatInfoUserPrivs)
		{
			if (!(uaccess & 2))
				infoOut->userPrivileges |= 0x4; // kioACUserNoMakeChangesMask
			if (getuid() != st.st_uid)
				infoOut->userPrivileges |= 0x80; // kioACUserNotOwnerMask
		}
		if (infoBits & (kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo))
		{
			// The Finder information is kept in the extended attribute macOS keeps it in: the first 16 bytes
			// are the Finder information and the others the extended Finder information. An item without
			// the attribute has zeros.
			uint8_t raw[32];
			memset(raw, 0, sizeof(raw));
			if (fsGetxattrOrSidecar(path, "com.apple.FinderInfo", raw, sizeof(raw)) < 0)
				memset(raw, 0, sizeof(raw));
			swapFinderInfo(raw, S_ISDIR(st.st_mode));
			if (infoBits & kFSCatInfoFinderInfo)
				memcpy(infoOut->finderInfo, raw, 16);
			if (infoBits & kFSCatInfoFinderXInfo)
				memcpy(infoOut->extFinderInfo, raw + 16, 16);
		}
		if (infoBits & kFSCatInfoCreateDate)
			infoOut->createDate = Darling::time_tToUTC(st.st_ctime);
		if (infoBits & kFSCatInfoContentMod)
			infoOut->attributeModDate = infoOut->contentModDate = Darling::time_tToUTC(st.st_mtime);
		if (infoBits & kFSCatInfoAccessDate)
			infoOut->accessDate = Darling::time_tToUTC(st.st_atime);
	}

#if !__LP64__
	if (fsspec)
		return fsSpecForPath(path, fsspec);
#endif
	return noErr;
}

OSErr FSSetCatalogInfo(const FSRef* ref, FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo)
{
	std::string path;

	// QUIRK: a NULL catalogInfo with a non-empty whichInfo fails with errFSMissingCatInfo.
	// Not documented. Evidence: black-box observation on macOS 27.0.1 (tier 2),
	// vd-upstream/mac-probes/v122-rescreate-probe.c.
	// Test: tests/src/file_manager_create_res_file.c
	if (!catalogInfo && whichInfo != 0)
		return errFSMissingCatInfo;
	if (!ref)
		return paramErr;
	if (!FSRefMakePath(ref, path))
		return fnfErr;

	// The POSIX permissions, the modification date and the Finder information are applied; other catalog fields have no
	// Linux equivalent here.
	if (catalogInfo && (whichInfo & kFSCatInfoContentMod))
	{
		// UTCDateTime counts seconds from 1 January 1904, and a fraction of a second in 1/65536
		const UTCDateTime& date = catalogInfo->contentModDate;
		struct timespec times[2];

		times[0].tv_sec = 0;
		times[0].tv_nsec = UTIME_OMIT;
		times[1].tv_sec = (time_t) ((((uint64_t) date.highSeconds << 32) | date.lowSeconds) - 2082844800ull);
		times[1].tv_nsec = (long) (((uint64_t) date.fraction * 1000000000ull) >> 16);
		if (::utimensat(AT_FDCWD, path.c_str(), times, 0) != 0)
			return fsSpecError(errno);
	}
	if (catalogInfo && (whichInfo & kFSCatInfoPermissions))
	{
		if (::chmod(path.c_str(), catalogInfo->permissions.mode & 07777) != 0)
			return fsSpecError(errno);
	}
	if (catalogInfo && (whichInfo & (kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo)))
	{
		uint8_t raw[32], given[32];
		struct stat st;

		if (::stat(path.c_str(), &st) != 0)
			return fsSpecError(errno);
		memset(raw, 0, sizeof(raw));
		if (fsGetxattrOrSidecar(path, "com.apple.FinderInfo", raw, sizeof(raw)) < 0 && errno != ENOATTR)
			return fsSpecError(errno);
		memcpy(given, catalogInfo->finderInfo, 16);
		memcpy(given + 16, catalogInfo->extFinderInfo, 16);
		swapFinderInfo(given, S_ISDIR(st.st_mode));
		// the half that is not asked for stays as it is
		if (whichInfo & kFSCatInfoFinderInfo)
			memcpy(raw, given, 16);
		if (whichInfo & kFSCatInfoFinderXInfo)
			memcpy(raw + 16, given + 16, 16);
		if (::setxattr(fsContentPath(path).c_str(), "com.apple.FinderInfo", raw, sizeof(raw), 0, 0) != 0)
			return fsSpecError(errno);
	}

	return noErr;
}

bool hasgid(gid_t gid)
{
	gid_t* gids;
	int count;

	if (getegid() == gid)
		return true;

	count = getgroups(0, nullptr);
	if (count <= 0)
		return false;

	gids = (gid_t*) alloca(sizeof(gid_t)*count);
	if (getgroups(count, gids) != count)
		return false;

	return std::find(gids, gids+count, gid) != (gids+count);
}

static std::string getUserDirsConfigPath()
{
	std::stringstream ss;
	const char *home, *config;
	
	config = getenv("XDG_CONFIG_HOME");
	
	if (!config)
	{
		home = getenv("HOME");
		if (!home)
			return std::string();
	
		ss << home << "/.config";
	}
	else
		ss << config;
	ss << "user-dirs.dirs";
	
	return ss.str();
}

static std::string extractXDGValue(const char* home, const std::string& line)
{
	regmatch_t matches[2];
	static regex_t regexp = []() -> regex_t {
		regex_t re;
		regcomp(&re, "=\"([^\"]+)\"", REG_EXTENDED);
		return re;
	}();
	
	if (regexec(&regexp, line.c_str(), 2, matches, 0) == 0)
	{
		std::string value = line.substr(matches[1].rm_so, matches[1].rm_eo - matches[1].rm_so);
		size_t pos = value.find("$HOME");
		
		if (pos != std::string::npos)
			value.replace(pos, 5, home);
		return value;
	}
	
	return std::string();
}

// The File Manager result for a failed file system call. File Manager results are 16 bit (OSErr), so a POSIX error
// number (kPOSIXErrorBase + errno) does not fit in one.
OSErr fsSpecError(int err)
{
	switch (err)
	{
		case ENOENT: return fnfErr;
		// QUIRK: an access the file system refuses is afpAccessDenied, not permErr, for the open, create, rename, move and
		// delete calls. Inside Macintosh: Files gives permErr for opening with a permission the file does not allow. Evidence:
		// black-box observation on macOS 10.14.4 (i386 and x86_64) and 26.7.3 (x86_64), on files and directories without the
		// permission bits (tier 2). EPERM is taken to be the same (inference). Test: tests/src/file_manager_permission_errors.c
		case EACCES: case EPERM: return afpAccessDenied;
		case EROFS: return wPrErr;
		case EEXIST: return dupFNErr;
		case ENOTDIR: return dirNFErr;
		case ENOTEMPTY: case EBUSY: case ETXTBSY: return fBsyErr;
		case EISDIR: return notAFileErr;
		case ENAMETOOLONG: return bdNamErr;
		case ENOSPC: case EDQUOT: return dskFulErr;
		case EMFILE: case ENFILE: return tmfoErr;
		case ENOMEM: return memFullErr;
		case EINVAL: return paramErr;
		default: return ioErr;
	}
}

// Makes the FSRef of a folder path, creating the folder when asked and it is missing.
OSStatus folderRefAtPath(
    const char* path,Boolean createFolder,FSRef* location)
{
    if (!path || !*path || !location)
        return paramErr;

    struct stat st;

    if (stat(path,&st)!=0) {
        int error=errno;

        if (!createFolder || error!=ENOENT)
            return fsSpecError(error);

        if (mkdir(path,0777)!=0 && errno!=EEXIST)
            return fsSpecError(errno);

        if (stat(path,&st)!=0)
            return fsSpecError(errno);
    }

    if (!S_ISDIR(st.st_mode))
        return dirNFErr;

    FSRef candidate={};
    Boolean directory=false;

    OSStatus err=FSPathMakeRefWithOptions(
        (const uint8_t*)path,0,&candidate,&directory);

    if (err!=noErr)
        return err;

    if (!directory)
        return dirNFErr;

    *location=candidate;

    return noErr;
}

// The standard folders of the Folder Manager: for a folder type the path in each kind of volume reference, in the
// order of kFolderVolumes (the system disk, the appropriate disk, the user, local, system and network domains, 0 and
// the boot volume); "~" is the home directory of the user, "" is a folder that the type has not there.
// QUIRK: the volume references that are not domains (kOnSystemDisk, kOnAppropriateDisk, 0, the boot volume) pick a
// domain that depends on the folder type (the preferences of the user, the fonts of the system, the application
// support of the computer), and a type that is not known is fnfErr (not paramErr). Not documented. Evidence:
// black-box observation on Mojave 10.14.4 i386 (tier 2: 60 folder types in each of the eight kinds of volume
// reference, vd-upstream/mac-probes/rl1202-host5, ff2.c). Test: tests/src/folder_manager_standard_folders.c
static const SInt16 kFolderVolumes[8] = { kOnSystemDisk, kOnAppropriateDisk, kUserDomain, kLocalDomain, kSystemDomain, kNetworkDomain, 0, -100 };

static const struct { OSType type; const char* paths[8]; } kStandardFolders[] = {
	{ 0x6d616373, { "/System", "/System", "/System", "/System", "/System", "/System", "/System", "/System" } }, // macs
	{ 0x74727368, { "~/.Trash", "~/.Trash", "~/.Trash", "", "", "", "~/.Trash", "~/.Trash" } }, // trsh
	{ 0x656d7074, { "~/.Trash", "~/.Trash", "~/.Trash", "", "", "", "~/.Trash", "~/.Trash" } }, // empt
	{ 0x666f6e74, { "/System/Library/Fonts", "/System/Library/Fonts", "~/Library/Fonts", "/Library/Fonts", "/System/Library/Fonts", "", "/System/Library/Fonts", "/Library/Fonts" } }, // font
	{ 0x70726566, { "~/Library/Preferences", "~/Library/Preferences", "~/Library/Preferences", "/Library/Preferences", "/System/Library/Preferences", "", "~/Library/Preferences", "/Library/Preferences" } }, // pref
	{ 0x61737570, { "/Library/Application Support", "/Library/Application Support", "~/Library/Application Support", "/Library/Application Support", "", "", "/Library/Application Support", "/Library/Application Support" } }, // asup
	{ 0x646f6373, { "~/Documents", "~/Documents", "~/Documents", "", "", "", "~/Documents", "" } }, // docs
	{ 0x70646f63, { "~/Pictures", "~/Pictures", "~/Pictures", "", "", "", "~/Pictures", "" } }, // pdoc
	{ 0x6d646f63, { "~/Movies", "~/Movies", "~/Movies", "", "", "", "~/Movies", "" } }, // mdoc
	{ 0xb5646f63, { "~/Music", "~/Music", "~/Music", "", "", "", "~/Music", "" } }, // mudoc
	{ 0x61706c67, { "/Library/Audio/Plug-Ins", "/Library/Audio/Plug-Ins", "~/Library/Audio/Plug-Ins", "/Library/Audio/Plug-Ins", "", "", "/Library/Audio/Plug-Ins", "/Library/Audio/Plug-Ins" } }, // aplg
	{ 0x61707073, { "/Applications", "/Applications", "~/Applications", "/Applications", "/Applications", "", "/Applications", "/Applications" } }, // apps
	{ 0x726f6f74, { "/System", "/System", "~", "/Library", "/System", "/Network", "/System", "/" } }, // root
	{ 0x64746f70, { "/System", "/System", "~", "/Library", "/System", "/Network", "/System", "/" } }, // dtop
	{ 0x646c6962, { "/Library", "/Library", "~/Library", "/Library", "/System/Library", "", "/Library", "/Library" } }, // dlib
	{ 0x73796e63, { "/System/Library/ColorSync", "/System/Library/ColorSync", "", "/Library/ColorSync", "/System/Library/ColorSync", "", "/System/Library/ColorSync", "/Library/ColorSync" } }, // sync
	{ 0x70706466, { "", "", "", "/Library/Printers/PPDs", "", "", "", "/Library/Printers/PPDs" } }, // ppdf
	{ 0x63616368, { "/Library/Caches", "/Library/Caches", "~/Library/Caches", "/Library/Caches", "/System/Library/Caches", "", "/Library/Caches", "/Library/Caches" } }, // cach
	{ 0x7070616e, { "/System/Library/PreferencePanes", "/System/Library/PreferencePanes", "~/Library/PreferencePanes", "/Library/PreferencePanes", "/System/Library/PreferencePanes", "", "/System/Library/PreferencePanes", "/Library/PreferencePanes" } }, // ppan
	{ 0x73646174, { "/Users/Shared", "/Users/Shared", "/Users/Shared", "/Users/Shared", "/Users/Shared", "/Users/Shared", "/Users/Shared", "/Users/Shared" } }, // sdat
	{ 0x73706368, { "/System/Library/Speech", "/System/Library/Speech", "", "/Library/Speech", "/System/Library/Speech", "", "/System/Library/Speech", "/Library/Speech" } }, // spch
	{ 0x64696374, { "~/Library/Dictionaries", "~/Library/Dictionaries", "~/Library/Dictionaries", "", "", "", "~/Library/Dictionaries", "" } }, // dict
	{ 0x696e666f, { "/Library/Documentation", "/Library/Documentation", "", "/Library/Documentation", "/Library/Documentation", "", "/Library/Documentation", "/Library/Documentation" } }, // info
	{ 0x66617673, { "~/Library/Favorites", "~/Library/Favorites", "~/Library/Favorites", "", "", "", "~/Library/Favorites", "" } }, // favs
	{ 0x6b63686e, { "~/Library/Keychains", "~/Library/Keychains", "~/Library/Keychains", "/Library/Keychains", "/System/Library/Keychains", "", "~/Library/Keychains", "/Library/Keychains" } }, // kchn
	{ 0x63757372, { "~", "~", "~", "~", "~", "~", "~", "~" } }, // cusr
	{ 0x6672616d, { "/System/Library/Frameworks", "/System/Library/Frameworks", "", "/Library/Frameworks", "/System/Library/Frameworks", "", "/System/Library/Frameworks", "/Library/Frameworks" } }, // fram
	{ 0x75737273, { "/Users", "/Users", "/Users", "/Users", "/Users", "/Users", "/Users", "/Users" } }, // usrs
	{ 0x666c6e74, { "", "", "~/Library/Caches/Cleanup At Startup", "", "", "", "", "" } }, // flnt
	{ 0x636d6e75, { "/Library/Contextual Menu Items", "/Library/Contextual Menu Items", "", "/Library/Contextual Menu Items", "", "", "/Library/Contextual Menu Items", "/Library/Contextual Menu Items" } }, // cmnu
};

static OSStatus standardFolder(long vRefNum, OSType folderType, Boolean createFolder, FSRef* location)
{
	int column = -1;

	for (int i = 0; i < 8; i++)
	{
		if (kFolderVolumes[i] == (SInt16) vRefNum)
			column = i;
	}
	if (column < 0)
		return nsvErr;
	for (const auto& entry : kStandardFolders)
	{
		if (entry.type != folderType)
			continue;

		const char* path = entry.paths[column];
		std::string full;

		if (!*path)
			return fnfErr;
		if (path[0] == '~')
		{
			const char* home = getenv("HOME");

			if (!home || !*home)
				return fnfErr;
			full = home;
			full += path + 1;
		}
		else
			full = path;
		return folderRefAtPath(full.c_str(), createFolder, location);
	}
	return fnfErr;
}

OSStatus findBuiltInFolder(long vRefNum, OSType folderType, Boolean createFolder, FSRef* location)
{
	if (folderType == kTemporaryFolderType)
	{
		const char* tmpdir = getenv("TMPDIR");
		
		if (!tmpdir)
			tmpdir = "/tmp";
		
		return folderRefAtPath(tmpdir,createFolder,location);
	}
	else if (folderType == kDesktopFolderType || folderType == kSystemDesktopFolderType)
	{
		std::string xdgConfig = getUserDirsConfigPath();
		std::ifstream cfg(xdgConfig.c_str());
		std::string line, desktop;
		const char* home = getenv("HOME");
		
		if (!home || !*home)
			return fnfErr;
		desktop = home;
		desktop += "/Desktop";
	
		if (cfg.is_open())
		{
			while (std::getline(cfg, line))
			{
				if (line.compare(0, 17, "XDG_DESKTOP_DIR=\"") == 0)
				{
					std::string d = extractXDGValue(home, line);
					if (!d.empty())
						desktop = d;
					
					break;
				}
			}
		}
		
		return folderRefAtPath(desktop.c_str(),createFolder,location);
	}
	else
		return standardFolder(vRefNum, folderType, createFolder, location);
}

void appendBuiltInFolderTypes(std::vector<OSType>& types)
{
	for (const auto& entry : kStandardFolders)
		types.push_back(entry.type);
	types.push_back(kTemporaryFolderType);
	types.push_back(kDesktopFolderType);
	types.push_back(kSystemDesktopFolderType);
}

// Whether the object at `path` is inside the folder of the given type and domain, at any depth. The folder itself
// is not inside itself (as on macOS). With leafMightNotExist only the last component may be missing.
extern "C" OSErr DetermineIfPathIsEnclosedByFolder(FSVolumeRefNum domain, OSType folderType, const UInt8* path,
	Boolean leafMightNotExist, Boolean* outResult)
{
	if (outResult)
		*outResult = false;
	if (!path)
		return paramErr;

	FSRef folderRef;
	OSStatus err = FSFindFolder(domain, folderType, false, &folderRef);
	if (err != noErr)
		return (OSErr) err;
	char folderPath[PATH_MAX], folder[PATH_MAX], object[PATH_MAX];
	if (FSRefMakePath(&folderRef, (UInt8*) folderPath, sizeof(folderPath)) != noErr || !realpath(folderPath, folder))
		return fnfErr;

	const char* given = (const char*) path;
	if (given[0] != '/')
		return fnfErr;
	std::string full;
	if (realpath(given, object))
		full = object;
	else
	{
		if (errno != ENOENT || !leafMightNotExist)
			return fnfErr;
		std::string whole(given);
		size_t slash = whole.find_last_of('/');
		if (!realpath(slash == 0 ? "/" : whole.substr(0, slash).c_str(), object))
			return fnfErr;
		full = std::string(object) + whole.substr(slash);
	}

	std::string prefix(folder);
	if (prefix.back() != '/')
		prefix += '/';
	if (outResult)
		*outResult = full.size() > prefix.size() && full.compare(0, prefix.size(), prefix) == 0;
	return noErr;
}

OSErr PBCreateDirectoryUnicodeSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	UInt32 dirID = 0;
	OSErr err = FSCreateDirectoryUnicode(paramBlock->ref, paramBlock->nameLength, paramBlock->name,
		paramBlock->whichInfo, paramBlock->catInfo, paramBlock->newRef, paramBlock->spec, &dirID);
	if (err == noErr)
		paramBlock->ioDirID = (SInt32) dirID;
	return paramBlock->ioResult = err;
}

OSErr PBCreateFileUnicodeSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSCreateFileUnicode(paramBlock->ref, paramBlock->nameLength, paramBlock->name,
		paramBlock->whichInfo, paramBlock->catInfo, paramBlock->newRef, paramBlock->spec);
}

OSErr PBMakeFSRefUnicodeSync(FSRefParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = (OSErr) FSMakeFSRefUnicode(paramBlock->ref, paramBlock->nameLength, paramBlock->name,
		paramBlock->textEncodingHint, paramBlock->newRef);
}

// Forks opened with FSOpenFork. The data fork is the file itself; the resource fork is the
// com.apple.ResourceFork extended attribute (as used by the Resource Manager), read into memory; a resource fork that is
// written to is written back to the attribute when it is flushed or closed.
// Refnums start above the resource files' so they don't collide with Resource Manager refnums, which FSCloseFork also accepts.
struct OpenFork
{
	int fd = -1;
	std::string path;
	bool resourceFork = false;
	SInt8 permissions = 0;
	std::vector<uint8_t> data;
	SInt64 position = 0; // current mark of an in-memory (resource) fork; a data fork uses the fd offset
	bool dirty = false; // an in-memory fork that has been written to and not stored yet
	bool resourceFile = false; // the access path of a file the Resource Manager has open, under its reference number (adoptResourceFile)
};

static std::map<FSIORefNum, OpenFork> g_openForks;
static std::mutex g_openForksLock;
static FSIORefNum g_nextForkRefNum = kFirstForkRefNum;

// The next reference number: they are kFCBSize apart, as the offsets of file control blocks in the table are
static FSIORefNum nextForkRefNum(FSIORefNum current)
{
	return current + kFCBSize >= kFirstForkRefNum + kFCBSize * kForkRefNumCount ? kFirstForkRefNum : (FSIORefNum) (current + kFCBSize);
}

// QUIRK: opening the resource fork of a file that has none for reading fails with eofErr, a fork name other than
// the data and resource fork names with errFSBadForkName, and closing a reference number that is not
// open with fnOpnErr (FSGetForkSize reports rfNumErr for it).
// Not documented. Evidence: black-box observation on macOS 27.0.1, arm64 and x86_64 (tier 2),
// vd-upstream/mac-probes/v123-fork-probe.c.
// Test: tests/src/file_manager_forks.c
//
// QUIRK: opening the resource fork of a file that has none with write permission (fsWrPerm or fsRdWrPerm) succeeds: the
// fork is empty, and what is written to it is the file's resource fork afterwards (on an HFS+ volume even a read-only open
// succeeds, with an empty fork). Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (FSOpenFork and
// PBHOpenRF) and macOS 26.7.3 x86_64 (FSOpenFork), on the startup volume and a mounted HFS+ disk image (tier 2),
// vd-upstream/mac-probes/rf.c.
// Test: tests/src/file_manager_rsrc_write.c
OSErr FSOpenFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, SInt8 permissions, FSIORefNum* forkRefNum)
{
	std::string path;
	OpenFork fork;

	if (!ref || !forkRefNum || (forkNameLength != 0 && !forkName))
		return paramErr;
	if (!FSRefMakePath(ref, path))
		return fnfErr;

	fork.path = path;
	path = fsContentPath(path);
	fork.resourceFork = forkNameLength != 0;
	fork.permissions = permissions;
	const SInt8 access = permissions == fsRdWrShPerm ? (SInt8) fsRdWrPerm : (SInt8) (permissions & 3);

	if (forkNameLength == 0)
	{
		int flags;
		switch (access)
		{
			case fsWrPerm: flags = O_WRONLY; break;
			case fsRdWrPerm: flags = O_RDWR; break;
			default: flags = O_RDONLY; break;
		}
		// QUIRK: FSReadFork succeeds on a fork opened with write-only permission, so such a fork is
		// opened for reading as well when the file allows it.
		// Not documented. Evidence: black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2),
		// vd-upstream/mac-probes/v665-fs1.c.
		// Test: tests/src/file_manager_iterators.c
		if (flags == O_WRONLY)
			fork.fd = ::open(path.c_str(), O_RDWR);
		if (fork.fd == -1)
			fork.fd = ::open(path.c_str(), flags);
		if (fork.fd == -1)
			return fsSpecError(errno);

		// A directory has no data fork.
		struct stat st;
		if (::fstat(fork.fd, &st) == 0 && S_ISDIR(st.st_mode))
		{
			::close(fork.fd);
			return errFSForkNotFound;
		}
	}
	else
	{
		HFSUniStr255 rsrcForkName;
		FSGetResourceForkName(&rsrcForkName);
		if (rsrcForkName.length != forkNameLength || memcmp(forkName, rsrcForkName.unicode, 2 * forkNameLength) != 0)
			return errFSBadForkName;

		// The fork is held in memory, so nothing has checked yet that the file may be written
		if (access >= fsWrPerm && ::access(path.c_str(), W_OK) != 0)
			return fsSpecError(errno);
		ssize_t size = ::getxattr(path.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
		if (size < 0 && errno == ENOATTR && access >= fsWrPerm)
			size = 0;
		else if (size < 0)
			return (errno == ENOATTR) ? eofErr : fsSpecError(errno);
		fork.data.resize(size);
		if (size > 0 && ::getxattr(path.c_str(), "com.apple.ResourceFork", fork.data.data(), size, 0, 0) != size)
			return ioErr;
	}

	FSIORefNum opened;
	{
		std::lock_guard<std::mutex> lock(g_openForksLock);
		FSIORefNum tries = 0;

		while (g_openForks.count(g_nextForkRefNum) && ++tries < kForkRefNumCount)
			g_nextForkRefNum = nextForkRefNum(g_nextForkRefNum);
		if (g_openForks.count(g_nextForkRefNum))
		{
			if (fork.fd != -1)
				::close(fork.fd);
			return tmfoErr;
		}
		opened = g_nextForkRefNum;
		g_openForks.emplace(opened, std::move(fork));
		g_nextForkRefNum = nextForkRefNum(g_nextForkRefNum);
	}
	*forkRefNum = opened;
	fcbForkOpened(opened);
	return noErr;
}

// An open resource file is an open access path to its fork as well: the reference number the Resource Manager gives a file is the file
// reference number of that path (Inside Macintosh: More Macintosh Toolbox, "Resource Manager", "Resource File Reference Numbers"), so a
// program may read the fork with the File Manager through it (Read, SetFPos, GetEOF and GetFPos on CurApRefNum; Inside Macintosh: Files).
// The Resource Manager reads its files whole, so the first such call makes the path here: the fork's bytes as the file has them now,
// read-only, with a mark of its own, kept until the Resource Manager closes the file.
static void adoptResourceFile(FSIORefNum refNum)
{
	{
		std::lock_guard<std::mutex> lock(g_openForksLock);
		if (g_openForks.count(refNum))
			return;
	}
	OpenFork fork;
	int64_t forkLength;
	if (!_ResourceFileForRefNum(refNum, &fork.path, &fork.resourceFork, &fork.permissions, &forkLength) ||
		!_ResourceFileForkContents(refNum, &fork.data))
		return;
	fork.permissions = fsRdPerm;
	fork.resourceFile = true;
	std::lock_guard<std::mutex> lock(g_openForksLock);
	g_openForks.emplace(refNum, std::move(fork));
}

void _FSResourceFileClosed(FSIORefNum refNum)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(refNum);
	if (it != g_openForks.end() && it->second.resourceFile)
		g_openForks.erase(it);
}

OSErr FSGetForkSize(FSIORefNum forkRefNum, SInt64* forkSize)
{
	if (!forkSize)
		return paramErr;
	adoptResourceFile(forkRefNum);

	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return rfNumErr;

	if (it->second.fd == -1)
	{
		*forkSize = it->second.data.size();
		return noErr;
	}

	struct stat st;
	if (::fstat(it->second.fd, &st) != 0)
		return fsSpecError(errno);
	*forkSize = st.st_size;
	return noErr;
}

// Stores a resource fork that was written to (as the extended attribute). The caller holds g_openForksLock.
static OSErr storeResourceFork(OpenFork& fork)
{
	if (fork.fd != -1 || !fork.resourceFork || !fork.dirty)
		return noErr;
	const std::string content = fsContentPath(fork.path);
	// setxattr writes the value over the attribute's start (a resource fork attribute is written at a position), it does not shorten the
	// attribute: one that is to be shorter is removed first
	const ssize_t current = ::getxattr(content.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
	if (current > (ssize_t) fork.data.size())
		::removexattr(content.c_str(), "com.apple.ResourceFork", 0);
	if (::setxattr(content.c_str(), "com.apple.ResourceFork", fork.data.data(), fork.data.size(), 0, 0) != 0)
		return errno == ENOSPC ? (OSErr) dskFulErr : (errno == EROFS || errno == EACCES || errno == EPERM ? (OSErr) wrPermErr : (OSErr) ioErr);
	fork.dirty = false;
	return noErr;
}

OSErr fsFlushResourceFork(FSIORefNum forkRefNum)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	return it == g_openForks.end() ? (OSErr) noErr : storeResourceFork(it->second);
}

OSErr FSCloseFork(FSIORefNum forkRefNum)
{
	bool closed = false;
	OSErr stored = noErr;
	{
		std::lock_guard<std::mutex> lock(g_openForksLock);
		auto it = g_openForks.find(forkRefNum);
		// the path of an open resource file is closed with the file, below
		if (it != g_openForks.end() && !it->second.resourceFile)
		{
			if (it->second.fd != -1)
				::close(it->second.fd);
			stored = storeResourceFork(it->second);
			g_openForks.erase(it);
			closed = true;
		}
	}
	if (closed)
	{
		fcbForkClosed(forkRefNum);
		return stored;
	}

	// Resource files opened with FSOpenResourceFile(Mapped) are closed with FSCloseFork too.
	CloseResFile(forkRefNum);
	return (ResError() == noErr) ? noErr : fnOpnErr;
}

// Not implemented: reports unimpErr. No header declares it, so the definition is not given a prototype;
// only the symbol name matters to callers.
extern "C" OSErr GetForkPhysicalInfo(void)
{
	return unimpErr;
}

OSErr PBOpenForkSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSOpenFork(paramBlock->ref, paramBlock->forkNameLength, paramBlock->forkName, paramBlock->permissions, &paramBlock->forkRefNum);
}

OSErr PBReadForkSync(FSForkIOParam *paramBlock)
{
	ByteCount actual = 0;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSReadFork(paramBlock->forkRefNum, paramBlock->positionMode, paramBlock->positionOffset, paramBlock->requestCount, paramBlock->buffer, &actual);
	paramBlock->actualCount = actual;
	return paramBlock->ioResult = err;
}

OSErr PBWriteForkSync(FSForkIOParam *paramBlock)
{
	ByteCount actual = 0;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSWriteFork(paramBlock->forkRefNum, paramBlock->positionMode, paramBlock->positionOffset, paramBlock->requestCount, paramBlock->buffer, &actual);
	paramBlock->actualCount = actual;
	return paramBlock->ioResult = err;
}

OSErr PBIterateForksSync(FSForkIOParam *paramBlock)
{
	SInt64 size = 0;
	UInt64 physicalSize = 0;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSIterateForks(paramBlock->ref, &paramBlock->forkIterator, paramBlock->outForkName, &size, &physicalSize);
	if (err == noErr)
	{
		paramBlock->positionOffset = size;
		paramBlock->allocationAmount = physicalSize;
	}
	return paramBlock->ioResult = err;
}

OSErr PBCloseForkSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSCloseFork(paramBlock->forkRefNum);
}

// The size, the position, flushing and allocating, as the FS calls of the same name do them (File Manager Reference): the size and
// the position are in positionOffset, the amount allocated in allocationAmount
OSErr PBGetForkSizeSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSGetForkSize(paramBlock->forkRefNum, &paramBlock->positionOffset);
}

OSErr PBSetForkSizeSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSSetForkSize(paramBlock->forkRefNum, paramBlock->positionMode, paramBlock->positionOffset);
}

OSErr PBGetForkPositionSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSGetForkPosition(paramBlock->forkRefNum, &paramBlock->positionOffset);
}

OSErr PBSetForkPositionSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSSetForkPosition(paramBlock->forkRefNum, paramBlock->positionMode, paramBlock->positionOffset);
}

OSErr PBFlushForkSync(FSForkIOParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSFlushFork(paramBlock->forkRefNum);
}

OSErr PBAllocateForkSync(FSForkIOParam *paramBlock)
{
	UInt64 actual = 0;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSAllocateFork(paramBlock->forkRefNum, paramBlock->allocationFlags, paramBlock->positionMode, paramBlock->positionOffset,
		paramBlock->allocationAmount, &actual);
	paramBlock->allocationAmount = actual;
	return paramBlock->ioResult = err;
}

// The Async forms do the work before they return (the File Manager's Async calls here complete at once) and run the completion
// routine with the parameter block
#define FORK_ASYNC(name) \
	void name##Async(FSForkIOParam *paramBlock) \
	{ \
		if (!paramBlock) \
			return; \
		name##Sync(paramBlock); \
		if (paramBlock->ioCompletion) \
			_MixedModeCallableProc((void (*)(void*)) paramBlock->ioCompletion)(paramBlock); \
	}
FORK_ASYNC(PBOpenFork)
FORK_ASYNC(PBReadFork)
FORK_ASYNC(PBWriteFork)
FORK_ASYNC(PBIterateForks)
FORK_ASYNC(PBCloseFork)
FORK_ASYNC(PBGetForkSize)
FORK_ASYNC(PBSetForkSize)
FORK_ASYNC(PBGetForkPosition)
FORK_ASYNC(PBSetForkPosition)
FORK_ASYNC(PBFlushFork)
FORK_ASYNC(PBAllocateFork)
#undef FORK_ASYNC

OSErr PBGetCatalogInfoSync(FSRefParam *paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSStatus err = FSGetCatalogInfo(paramBlock->ref, paramBlock->whichInfo, paramBlock->catInfo, paramBlock->outName, paramBlock->spec, paramBlock->parentRef);
	return paramBlock->ioResult = (OSErr) err;
}

// What the other File Manager files may ask about an open fork
bool forkSnapshotForRefNum(FSIORefNum refNum, ForkSnapshot* out)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(refNum);
	if (it == g_openForks.end())
		return false;
	out->path = it->second.path;
	out->resourceFork = it->second.resourceFork;
	out->permissions = it->second.permissions;
	out->position = it->second.fd == -1 ? it->second.position : (SInt64) ::lseek(it->second.fd, 0, SEEK_CUR);
	if (it->second.fd == -1)
		out->logicalSize = (SInt64) it->second.data.size();
	else
	{
		struct stat st;
		out->logicalSize = ::fstat(it->second.fd, &st) == 0 ? (SInt64) st.st_size : 0;
	}
	return true;
}

std::vector<FSIORefNum> openForkRefNums()
{
	std::vector<FSIORefNum> result;
	std::lock_guard<std::mutex> lock(g_openForksLock);
	for (auto& entry : g_openForks)
		result.push_back(entry.first);
	return result;
}

int openForkDescriptor(FSIORefNum refNum)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(refNum);
	return it == g_openForks.end() ? -1 : it->second.fd;
}

// ---- Fork position and reading --------------------------------------------------------------

static SInt64 forkSize(const OpenFork& fork)
{
	if (fork.fd == -1)
		return (SInt64) fork.data.size();
	struct stat st;
	return (::fstat(fork.fd, &st) == 0) ? (SInt64) st.st_size : -1;
}

static SInt64 forkMark(const OpenFork& fork)
{
	if (fork.fd == -1)
		return fork.position;
	return (SInt64) ::lseek(fork.fd, 0, SEEK_CUR);
}

static void forkSetMark(OpenFork& fork, SInt64 position)
{
	if (fork.fd == -1)
		fork.position = position;
	else
		::lseek(fork.fd, (off_t) position, SEEK_SET);
}

// Resolves a positioning mode and offset to a new mark. `size` is the logical end of fork.
// Only the low two bits of the mode select the base; the caching and newline flags and any other
// bits do not matter.
enum ForkPositionResult { kForkPosOK, kForkPosBeforeStart, kForkPosPastEnd };

static ForkPositionResult resolveForkPosition(SInt64 mark, SInt64 size, UInt16 positionMode, SInt64 offset, SInt64* target)
{
	switch (positionMode & 3)
	{
		case fsFromStart: *target = offset; break;
		case fsFromLEOF: *target = size + offset; break;
		case fsFromMark: *target = mark + offset; break;
		default: *target = mark; break; // fsAtMark: the offset is ignored
	}

	if (*target < 0)
		return kForkPosBeforeStart;
	if (*target > size)
		return kForkPosPastEnd;
	return kForkPosOK;
}

#if !__LP64__
static OSStatus lockForkRange(SInt16 ref, UInt16 mode, SInt64 offset, UInt64 length, UInt64* rangeStart, bool lock)
{
	std::lock_guard<std::mutex> guard(g_openForksLock);
	auto it = g_openForks.find(ref);
	if (it == g_openForks.end())
		return rfNumErr;
	const OpenFork& fork = it->second;
	if (fork.fd == -1)
		return errFSOperationNotSupported;

	SInt64 base = 0;
	switch (mode & 3)
	{
		case fsAtMark: offset = 0; base = forkMark(fork); break;
		case fsFromMark: base = forkMark(fork); break;
		case fsFromLEOF: base = forkSize(fork); break;
	}
	SInt64 start;
	if (base < 0 || __builtin_add_overflow(base, offset, &start) || start < 0
		|| length > (UInt64) INT64_MAX - (UInt64) start)
		return posErr;

	struct flock region = {};
	region.l_start = start;
	region.l_len = length;
	region.l_whence = SEEK_SET;
	region.l_type = lock ? F_WRLCK : F_UNLCK;
	// A zero-length range follows the record-lock convention of the host and extends to the end of the file (Mac OS X refuses it).
	if (::fcntl(fork.fd, F_SETLK, &region) != 0)
	{
		if (errno == EACCES || errno == EAGAIN)
			return afpLockErr;
		if (errno == EBADF)
			return wrPermErr;
		return fsSpecError(errno);
	}
	if (rangeStart)
		*rangeStart = start;
	return noErr;
}

OSStatus FSLockRange(SInt16 forkRefNum, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64* rangeStart)
{
	return lockForkRange(forkRefNum, positionMode, positionOffset, requestCount, rangeStart, true);
}

OSStatus FSUnlockRange(SInt16 forkRefNum, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64* rangeStart)
{
	return lockForkRange(forkRefNum, positionMode, positionOffset, requestCount, rangeStart, false);
}
#endif

OSErr FSGetForkPosition(FSIORefNum forkRefNum, SInt64* position)
{
	if (!position)
		return paramErr;
	adoptResourceFile(forkRefNum);

	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;

	*position = forkMark(it->second);
	return noErr;
}

// QUIRK: moving the mark of a fork with a positioning mode that lands before the start of the
// fork fails with posErr and leaves the mark at 0, except fsFromMark, which fails with eofErr and
// leaves the mark at the end of the fork; landing after the end fails with eofErr and leaves the
// mark at the end. Not documented. Evidence: black-box observation on macOS 10.14.4, i386 and
// x86_64 (tier 2), vd-upstream/mac-probes/v665-fs1.c.
// Test: tests/src/file_manager_iterators.c (fork position tests)
OSErr FSSetForkPosition(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset)
{
	adoptResourceFile(forkRefNum);
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;

	OpenFork& fork = it->second;
	const SInt64 size = forkSize(fork);
	if (size < 0)
		return ioErr;

	SInt64 target;
	switch (resolveForkPosition(forkMark(fork), size, positionMode, positionOffset, &target))
	{
		case kForkPosBeforeStart:
			if ((positionMode & 3) == fsFromMark)
			{
				forkSetMark(fork, size);
				return eofErr;
			}
			forkSetMark(fork, 0);
			return posErr;
		case kForkPosPastEnd:
			forkSetMark(fork, size);
			return eofErr;
		default:
			forkSetMark(fork, target);
			return noErr;
	}
}

#if !__LP64__
// SetFPos moves the same fork mark as FSSetForkPosition, with the same positioning rules and
// QUIRKs. Inside Macintosh: Files, p. 2-95.
// Test: tests/src/file_manager_setfpos.c
OSErr SetFPos(FSIORefNum refNum, SInt16 posMode, SInt32 posOff)
{
	return FSSetForkPosition(refNum, (UInt16) posMode, posOff);
}
#endif

// Writing to forks .
// Data forks are written through their descriptor; writing at or past the end extends the fork.
// In-memory resource forks are not written back, so writes to them fail with wrPermErr.
// A target before the start fails with posErr and leaves the mark unchanged.

OSErr FSWriteFork(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset, ByteCount requestCount, const void* buffer, ByteCount* actualCount)
{
	if (actualCount)
		*actualCount = 0;

	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;
	if (!buffer && requestCount > 0)
		return paramErr;

	OpenFork& fork = it->second;
	const bool inMemory = fork.fd == -1;
	// a resource fork is in memory and is written there, when it was opened for writing
	if (inMemory && (!fork.resourceFork || (fork.permissions != fsRdWrShPerm && (fork.permissions & 3) < fsWrPerm)))
		return wrPermErr;
	const SInt64 size = forkSize(fork);
	if (size < 0)
		return ioErr;

	SInt64 start;
	if (resolveForkPosition(forkMark(fork), size, positionMode, positionOffset, &start) == kForkPosBeforeStart)
		return posErr;

	if (inMemory)
	{
		if (start + (SInt64) requestCount > size)
			fork.data.resize((size_t) (start + requestCount), 0);
		if (requestCount)
			memcpy(fork.data.data() + start, buffer, requestCount);
		fork.dirty = fork.dirty || requestCount > 0;
		forkSetMark(fork, start + (SInt64) requestCount);
		if (actualCount)
			*actualCount = requestCount;
		return noErr;
	}

	ssize_t done = requestCount ? ::pwrite(fork.fd, buffer, requestCount, (off_t) start) : 0;
	if (done < 0)
		return errno == EBADF ? wrPermErr : (errno == ENOSPC ? dskFulErr : ioErr);
	forkSetMark(fork, start + done);
	if (actualCount)
		*actualCount = (ByteCount) done;
	return (ByteCount) done == requestCount ? noErr : dskFulErr;
}

// Sets the logical end of a data fork; a mark beyond the new end moves to it.
OSErr FSSetForkSize(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;

	OpenFork& fork = it->second;
	const bool inMemory = fork.fd == -1;
	if (inMemory && (!fork.resourceFork || (fork.permissions != fsRdWrShPerm && (fork.permissions & 3) < fsWrPerm)))
		return wrPermErr;
	const SInt64 size = forkSize(fork);
	if (size < 0)
		return ioErr;

	SInt64 target;
	if (resolveForkPosition(forkMark(fork), size, positionMode, positionOffset, &target) == kForkPosBeforeStart)
		return posErr;
	const SInt64 mark = forkMark(fork);
	if (inMemory)
	{
		if (target != size)
		{
			fork.data.resize((size_t) target, 0);
			fork.dirty = true;
		}
		if (mark > target)
			forkSetMark(fork, target);
		return noErr;
	}
	if (::ftruncate(fork.fd, (off_t) target) != 0)
		return errno == EBADF || errno == EINVAL ? wrPermErr : ioErr;
	if (mark > target)
		forkSetMark(fork, target);
	return noErr;
}

// Physical allocation is left to the host file system: no space is set aside, and the logical size and the mark
// stay as they are.
// QUIRK: actualCount is the number of requested bytes that lie past the end of the fork, a start before the start of
// the fork is not an error and a fork open for reading only is accepted. Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2); macOS 26.7.3 x86_64 differs.
// Test: tests/src/file_manager_allocate_fork.c
OSErr FSAllocateFork(FSIORefNum forkRefNum, FSAllocationFlags flags, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64* actualCount)
{
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;

	const SInt64 size = forkSize(it->second);
	if (size < 0)
		return ioErr;

	SInt64 start;
	switch (positionMode & 3)
	{
		case fsFromStart:
			start = 0;
			break;
		case fsFromLEOF:
			start = size;
			break;
		default:
			start = forkMark(it->second);
	}

	const SInt64 end = start + positionOffset + (SInt64) requestCount;
	if (actualCount)
		*actualCount = end > size ? (UInt64) (end - size) : 0;
	return noErr;
}

// QUIRK: a read that begins before the start of the fork fails with posErr and moves the mark to
// 0 (also for fsFromMark), one that begins after the end fails with eofErr and moves the mark to the
// end; a read that reaches the end before requestCount bytes were read returns what was available
// with eofErr, while one that ends exactly at the end succeeds. The newline mode stops after the
// first byte equal to the newline character, which is included. Not documented. Evidence:
// black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2),
// vd-upstream/mac-probes/v665-fs1.c.
// Test: tests/src/file_manager_iterators.c (fork read tests)
OSErr FSReadFork(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset, ByteCount requestCount, void* buffer, ByteCount* actualCount)
{
	if (actualCount)
		*actualCount = 0;

	adoptResourceFile(forkRefNum);
	std::lock_guard<std::mutex> lock(g_openForksLock);
	auto it = g_openForks.find(forkRefNum);
	if (it == g_openForks.end())
		return fnOpnErr;
	if (!buffer && requestCount > 0)
		return paramErr;

	OpenFork& fork = it->second;
	const SInt64 size = forkSize(fork);
	if (size < 0)
		return ioErr;

	SInt64 start;
	switch (resolveForkPosition(forkMark(fork), size, positionMode, positionOffset, &start))
	{
		case kForkPosBeforeStart:
			forkSetMark(fork, 0);
			return posErr;
		case kForkPosPastEnd:
			forkSetMark(fork, size);
			return eofErr;
		default:
			break;
	}

	const ByteCount available = (ByteCount) (size - start);
	const ByteCount wanted = std::min(requestCount, available);
	ByteCount done = 0;

	if (fork.fd == -1)
	{
		if (wanted > 0)
			memcpy(buffer, fork.data.data() + start, wanted);
		done = wanted;
	}
	else
	{
		while (done < wanted)
		{
			ssize_t n = ::pread(fork.fd, (uint8_t*) buffer + done, wanted - done, (off_t) (start + done));
			if (n < 0)
			{
				if (errno == EINTR)
					continue;
				return fsSpecError(errno);
			}
			if (n == 0)
				break;
			done += n;
		}
	}

	bool foundNewline = false;
	if ((positionMode & kFSNewLineMask) && done > 0)
	{
		const uint8_t newline = (positionMode & kFSNewLineCharMask) >> 8;
		const void* hit = memchr(buffer, newline, done);
		if (hit)
		{
			done = (const uint8_t*) hit - (const uint8_t*) buffer + 1;
			foundNewline = true;
		}
	}

	forkSetMark(fork, start + done);
	if (actualCount)
		*actualCount = done;
	return (done < requestCount && !foundNewline) ? eofErr : noErr;
}

// ---- Catalog iterators -----------------------------------------------------------------------

// An iterator lists the names in its container as they were when it was opened.
struct OpaqueFSIterator
{
	std::string path;
	std::vector<std::string> names;
	size_t next = 0;
	bool subtree = false; // kFSIterateSubtree: only opened on a volume root, see FSOpenIterator
};

static std::set<FSIterator> g_iterators;
static std::mutex g_iteratorsLock;

// A directory is a volume root when it is the file system root or the mount point of another file system.
static bool isVolumeRootDirectory(const std::string& path, const struct stat& st)
{
	return fsPathIsMountPoint(path, st);
}

// QUIRK: only kFSIterateFlat (0) and kFSIterateDelete (2) are accepted on an ordinary directory;
// kFSIterateSubtree (1), any combination with it and every other flag fail with errFSBadIteratorFlags,
// and that check comes before the container is looked at (a file or a deleted item fails with
// errFSBadIteratorFlags too, not errFSNotAFolder or fnfErr). The root directory of a volume is the one
// container that also accepts kFSIterateSubtree on its own: the iterator opens, and every
// FSGetCatalogInfoBulk call on it then fails with errFSIteratorNotSupported, returns no items and sets
// *containerChanged to true (whatever the maximum count and info arguments). Not documented (the header
// says that for now only kFSIterateFlat works with FSGetCatalogInfoBulk). Evidence: black-box observation
// on macOS 10.14.4, i386 and x86_64, on the APFS startup volume and on a mounted HFS+ disk image (tier 2),
// vd-upstream/mac-probes/v665-fs1.c, vd-upstream/mac-probes/rl1207-host6/it1.c and it2.c.
// Test: tests/src/file_manager_open_iterator.c
OSErr FSOpenIterator(const FSRef* container, FSIteratorFlags iteratorFlags, FSIterator* iterator)
{
	if (!container || !iterator)
		return paramErr;
	const bool wantSubtree = (iteratorFlags == (OptionBits) kFSIterateSubtree);
	if (!wantSubtree && (iteratorFlags & ~(OptionBits) kFSIterateDelete))
		return errFSBadIteratorFlags;

	// a removed item: the flags are what fails for kFSIterateSubtree, fnfErr otherwise (as FSGetCatalogInfo)
	std::string path;
	if (!FSRefMakePath(container, path))
		return wantSubtree ? errFSBadIteratorFlags : fnfErr;

	struct stat st;
	if (::stat(path.c_str(), &st) != 0)
		return wantSubtree ? errFSBadIteratorFlags : fsSpecError(errno);
	if (wantSubtree && (!S_ISDIR(st.st_mode) || !isVolumeRootDirectory(path, st)))
		return errFSBadIteratorFlags;
	if (!S_ISDIR(st.st_mode))
		return errFSNotAFolder;

	std::unique_ptr<OpaqueFSIterator> it(new OpaqueFSIterator);
	it->path = path;
	it->subtree = wantSubtree;

	DIR* dir = ::opendir(path.c_str());
	if (!dir)
		return fsSpecError(errno);
	while (struct dirent* entry = ::readdir(dir))
	{
		if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
			it->names.push_back(entry->d_name);
	}
	::closedir(dir);

	std::lock_guard<std::mutex> lock(g_iteratorsLock);
	*iterator = it.get();
	g_iterators.insert(it.release());
	return noErr;
}

OSErr FSCloseIterator(FSIterator iterator)
{
	if (!iterator)
		return paramErr;

	std::lock_guard<std::mutex> lock(g_iteratorsLock);
	auto found = g_iterators.find(iterator);
	if (found == g_iterators.end())
		return errFSIteratorNotFound;

	g_iterators.erase(found);
	delete iterator;
	return noErr;
}

// QUIRK: when the iterator runs out before maximumObjects items were returned, the items found are
// returned together with errFSNoMoreItems; a call that returns exactly maximumObjects succeeds and
// the next call returns errFSNoMoreItems with no items. containerChanged stays false, also when
// items were added after the iterator was opened. Not documented. Evidence: black-box observation
// on macOS 10.14.4, i386 and x86_64 (tier 2), vd-upstream/mac-probes/v665-fs1.c.
// Test: tests/src/file_manager_iterators.c (iterator tests)
OSErr FSGetCatalogInfoBulk(FSIterator iterator, ItemCount maximumObjects, ItemCount* actualObjects, Boolean* containerChanged, FSCatalogInfoBitmap whichInfo, FSCatalogInfo* catalogInfos, FSRef* refs, FSSpecPtr specs, HFSUniStr255* names)
{
	if (actualObjects)
		*actualObjects = 0;
	if (containerChanged)
		*containerChanged = false;
	if (!iterator || !actualObjects)
		return paramErr;

	std::lock_guard<std::mutex> lock(g_iteratorsLock);
	const bool known = g_iterators.find(iterator) != g_iterators.end();
	if (known && iterator->subtree)
	{
		// see the QUIRK at FSOpenIterator
		if (containerChanged)
			*containerChanged = true;
		return errFSIteratorNotSupported;
	}
	if (whichInfo != kFSCatInfoNone && !catalogInfos)
		return errFSMissingCatInfo;
	if (!known)
		return errFSIteratorNotFound;

	ItemCount count = 0;
	while (count < maximumObjects && iterator->next < iterator->names.size())
	{
		const std::string path = (iterator->path == "/" ? std::string() : iterator->path) + "/" + iterator->names[iterator->next++];
		FSRef ref;
		if (FSPathMakeRefWithOptions((const uint8_t*) path.c_str(), kFSPathMakeRefDoNotFollowLeafSymlink, &ref, nullptr) != noErr)
			continue; // removed since the iterator was opened

		if (catalogInfos || names)
		{
			FSCatalogInfo scratch;
			OSStatus err = FSGetCatalogInfo(&ref, whichInfo, catalogInfos ? &catalogInfos[count] : &scratch, names ? &names[count] : nullptr, nullptr, nullptr);
			if (err != noErr)
				continue;
		}
		if (refs)
			refs[count] = ref;
		count++;
	}

	*actualObjects = count;
	return (count < maximumObjects) ? errFSNoMoreItems : noErr;
}

// QUIRK: catalog search is not available on the volume: every call fails with errFSOperationNotSupported,
// whatever the iterator (flat or subtree, one that was closed too) and the criteria. The volume is presented as
// an APFS one (FSGetVolumeInfo, the volume parameters), which does not have the catalog search of HFS+: the
// volume parameters have no bHasCatSearch bit and no bSupportsFSCatalogSearch bit, and macOS 10.14.4 answers
// errFSOperationNotSupported on its APFS startup volume; on an HFS+ volume the same calls find the items
// (partial and full name searches, directories included, errFSNoMoreItems at the end). The outputs are zeroed:
// macOS leaves them with unspecified values. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1206-host6/cs4.c (APFS volume and a scratch HFS+ disk image). Darling has no HFS+
// volume, so there is nothing to search.
// Test: tests/src/file_manager_catalog_search.c
OSErr FSCatalogSearch(FSIterator iterator, const FSSearchParams* searchCriteria, ItemCount maximumObjects, ItemCount* actualObjects, Boolean* containerChanged, FSCatalogInfoBitmap whichInfo, FSCatalogInfo* catalogInfos, FSRef* refs, FSSpecPtr specs, HFSUniStr255* names)
{
	if (actualObjects)
		*actualObjects = 0;
	if (containerChanged)
		*containerChanged = false;
	return errFSOperationNotSupported;
}

// The parameter block forms of the iterator calls. The Async forms do the work before they return (the
// File Manager's Async calls here complete at once) and run the completion routine.
static void finishBulk(FSCatalogBulkParam* paramBlock, OSErr err)
{
	paramBlock->ioResult = err;
}

static void completeBulk(FSCatalogBulkParam* paramBlock)
{
	if (paramBlock->ioCompletion)
		_MixedModeCallableProc((void (*)(void*)) paramBlock->ioCompletion)(paramBlock);
}

OSErr PBOpenIteratorSync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = FSOpenIterator(paramBlock->container, paramBlock->iteratorFlags, &paramBlock->iterator);
	finishBulk(paramBlock, err);
	return err;
}

void PBOpenIteratorAsync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return;
	PBOpenIteratorSync(paramBlock);
	completeBulk(paramBlock);
}

OSErr PBCloseIteratorSync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = FSCloseIterator(paramBlock->iterator);
	finishBulk(paramBlock, err);
	return err;
}

void PBCloseIteratorAsync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return;
	PBCloseIteratorSync(paramBlock);
	completeBulk(paramBlock);
}

OSErr PBGetCatalogInfoBulkSync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = FSGetCatalogInfoBulk(paramBlock->iterator, paramBlock->maximumItems, &paramBlock->actualItems, &paramBlock->containerChanged,
		paramBlock->whichInfo, paramBlock->catalogInfo, paramBlock->refs, paramBlock->specs, paramBlock->names);
	finishBulk(paramBlock, err);
	return err;
}

void PBGetCatalogInfoBulkAsync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return;
	PBGetCatalogInfoBulkSync(paramBlock);
	completeBulk(paramBlock);
}

// The search of the parameter block form: see FSCatalogSearch for what the volume answers.
OSErr PBCatalogSearchSync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = FSCatalogSearch(paramBlock->iterator, paramBlock->searchParams, paramBlock->maximumItems, &paramBlock->actualItems, &paramBlock->containerChanged,
		paramBlock->whichInfo, paramBlock->catalogInfo, paramBlock->refs, paramBlock->specs, paramBlock->names);
	finishBulk(paramBlock, err);
	return err;
}

void PBCatalogSearchAsync(FSCatalogBulkParam* paramBlock)
{
	if (!paramBlock)
		return;
	PBCatalogSearchSync(paramBlock);
	completeBulk(paramBlock);
}

// ---- Volumes ---------------------------------------------------------------------------------

bool g_fsClassicProgram = false;

// ---- The program file of a process started from a MacBinary file ------------------------------------
//
// A MacBinary file is one file that stands for a file with two forks and Finder information. When LaunchCFMApp starts a program from
// one, it unpacks a private copy, and from then on the program's own file has the copy's content: its forks, their lengths and its Finder
// information. Its name, folder and identity stay those of the MacBinary file, so that the program finds the files beside it, which is why
// FSRefMakePath and whatever gives names or folders do not ask here.
//
// Asked by every place that opens a named file's fork, takes its size or reads or writes its Finder information: FSOpenFork and the
// write-back of its resource fork, FSGetCatalogInfo, FSSetCatalogInfo, fillCatInfo (PBGetCatInfo), fsGetxattrOrSidecar (Finder information
// reads), writeFinderInfo, FSpSetFInfo, ResourcesImpl.cpp (reading and writing a resource map) and Resources.cpp (the contents of an open resource file and the calls
// that give a file a resource map). The older open calls end in FSOpenFork. A new call that opens or stats content has to ask too.
static bool g_hasContent = false;
static dev_t g_contentDevice;
static ino_t g_contentNode;
static std::string g_contentPath;

const std::string& fsContentPath(const std::string& path)
{
	struct stat st;

	// by identity, so that any spelling of the file's path gets the same content
	if (!g_hasContent || ::stat(path.c_str(), &st) != 0 || st.st_dev != g_contentDevice || st.st_ino != g_contentNode)
		return path;
	return g_contentPath;
}

// LaunchCFMApp, before the program runs
extern "C" Boolean _FSSetProgramContent(const char* path, const char* content)
{
	struct stat st;

	if (::stat(path, &st) != 0)
		return false;
	g_contentDevice = st.st_dev;
	g_contentNode = st.st_ino;
	g_contentPath = content;
	g_hasContent = true;
	return true;
}

// LaunchCFMApp: the program of this process was written for the classic Mac OS
extern "C" void _FSSetClassicProgram(Boolean classic)
{
	g_fsClassicProgram = classic;
}

// Our own compatibility choice, not a macOS behaviour (approved by the maintainer, 2026-12-28): a program written for the classic Mac
// OS (_FSSetClassicProgram: 68K, or PEF that does not import CarbonLib) sees a volume of more than 2 GB as one of just under 2 GB with
// blocks of 32 KB. Such programs were written for disks on which that was the most the old volume calls reported (Files.h,
// PBHGetVInfo), and compute the space their files need from the block size; with the block size of a volume of several terabytes each
// file counts as tens of megabytes. Other programs, Carbon ones included, see the volume as before.
// Test: tests/src/file_manager_classic_volume_sizes.c, tests/m68k-classic/vsize1, tests/ppc-cfm/check_volsize_pef.sh
static const uint32_t kClassicBlockSize = 0x8000;
static const uint64_t kClassicVolumeBytes = 0xFFFFull * kClassicBlockSize;

// The volumes are the root file system, the startup volume (number -100), and the mounted volumes below /Volumes (disk
// images), which get the numbers -101 and below in the order they are first seen (FileManagerVolumes.cpp); the index counts them in
// that order. Without an index a volume is found by its reference number only (0, kFSInvalidVolumeRefNum, is nsvErr).
//
// QUIRK: the fields not named by whichInfo are left alone. The values a local volume gets on macOS
// 10.14.4 (tier 2, black-box, vd-upstream/mac-probes/v665-vi2.c and v665-vi.c): sizes and block
// counts from statfs (total and free bytes are blocks times the block size), the file count the
// used inodes, a folder count of 0, resource and data clump size 4096, next allocation 0, next
// catalog ID 2, flags default-volume plus journaling-active (0x4020), signature 0x4244, file system
// ID 25461, drive number 1, driver reference number 0, backup and checked dates 0. A disk image mounted
// as an HFS+ volume answers (vd-upstream/mac-probes/vols.c, macOS 10.14.4 i386 and macOS 26.7.3): flags 0, or
// kFSVolFlagSoftwareLockedMask (0x8000) when it is read-only, signature 0x482b ('H+'), file system ID 0, next catalog ID 0, drive number
// 1; every listed volume has the next number below the one before, starting with the startup volume at -100.
// Test: tests/src/file_manager_iterators.c (volume info test), tests/src/file_manager_volumes.c
namespace
{
// The host mount has no fields for the legacy backup timestamp or Finder volume metadata.
constexpr char volumeMetadataAttribute[] = "com.darling.carbon.volume";
struct VolumeMetadata
{
	UInt8 present;
	UInt8 backupDate[8];
	UInt8 finderInfo[32];
};
}

OSErr FSGetVolumeInfo(FSVolumeRefNum volume, ItemCount volumeIndex, FSVolumeRefNum* actualVolume, FSVolumeInfoBitmap whichInfo, FSVolumeInfo* info, HFSUniStr255* volumeName, FSRef* rootDirectory)
{
	FSVolume vol;
	if (volumeIndex == 0)
	{
		if (!fsVolumeByRefNum(volume, vol))
			return nsvErr;
	}
	else
	{
		std::vector<FSVolume> all;
		if (!fsVolumeList(all) || volumeIndex > all.size())
			return nsvErr;
		vol = all[volumeIndex - 1];
	}
	const bool startup = vol.vRefNum == kBootVolumeRefNum;

	if (info && whichInfo != kFSVolInfoNone)
	{
		const struct statfs& sf = vol.info;
		struct stat st;
		if (::stat(vol.mountPoint.c_str(), &st) != 0)
			return fsSpecError(errno);
		VolumeMetadata recorded = {};
		if (whichInfo & (kFSVolInfoBackupDate | kFSVolInfoFinderInfo))
		{
			if (getxattr(vol.mountPoint.c_str(), volumeMetadataAttribute, &recorded, sizeof(recorded), 0, 0) != sizeof(recorded))
				recorded.present = 0;
		}

		// What the volume itself records (getattrlist(2)); only disk image volumes answer
		struct __attribute__((packed))
		{
			uint32_t length;
			struct timespec created;
			uint32_t files, folders;
		} own;
		struct attrlist request = {};
		request.bitmapcount = ATTR_BIT_MAP_COUNT;
		request.commonattr = ATTR_CMN_CRTIME;
		request.volattr = ATTR_VOL_INFO | ATTR_VOL_FILECOUNT | ATTR_VOL_DIRCOUNT;
		const bool recordsItself = (whichInfo & (kFSVolInfoCreateDate | kFSVolInfoFileCount | kFSVolInfoDirCount))
			&& ::getattrlist(vol.mountPoint.c_str(), &request, &own, sizeof(own), 0) == 0;

		if (whichInfo & kFSVolInfoCreateDate)
			info->createDate = Darling::time_tToUTC(recordsItself ? own.created.tv_sec : st.st_ctime);
		if (whichInfo & kFSVolInfoModDate)
			info->modifyDate = Darling::time_tToUTC(st.st_mtime);
		if (whichInfo & kFSVolInfoBackupDate)
		{
			info->backupDate = {};
			if (recorded.present & 1)
			{
				const auto* b = recorded.backupDate;
				info->backupDate.highSeconds = (UInt16) b[0] << 8 | b[1];
				info->backupDate.lowSeconds = (UInt32) b[2] << 24 | (UInt32) b[3] << 16 | (UInt32) b[4] << 8 | b[5];
				info->backupDate.fraction = (UInt16) b[6] << 8 | b[7];
			}
		}
		if (whichInfo & kFSVolInfoCheckedDate)
			memset(&info->checkedDate, 0, sizeof(info->checkedDate));
		if (whichInfo & kFSVolInfoFileCount)
			info->fileCount = recordsItself ? own.files : (UInt32) (sf.f_files - sf.f_ffree);
		if (whichInfo & kFSVolInfoDirCount)
			info->folderCount = recordsItself ? own.folders : 0;
		uint64_t totalBytes = (UInt64) sf.f_blocks * sf.f_bsize, freeBytes = (UInt64) sf.f_bfree * sf.f_bsize;
		uint32_t blockSize = (uint32_t) sf.f_bsize, totalBlocks = (uint32_t) sf.f_blocks, freeBlocks = (uint32_t) sf.f_bfree;

		if (g_fsClassicProgram && totalBytes > kClassicVolumeBytes)
		{
			blockSize = kClassicBlockSize;
			totalBlocks = (uint32_t) (kClassicVolumeBytes / kClassicBlockSize);
			freeBlocks = (uint32_t) (std::min<uint64_t>(freeBytes, kClassicVolumeBytes) / kClassicBlockSize);
			totalBytes = kClassicVolumeBytes;
			freeBytes = (uint64_t) freeBlocks * kClassicBlockSize;
		}
		if (whichInfo & kFSVolInfoSizes)
		{
			info->totalBytes = totalBytes;
			info->freeBytes = freeBytes;
		}
		if (whichInfo & kFSVolInfoBlocks)
		{
			info->blockSize = blockSize;
			info->totalBlocks = totalBlocks;
			info->freeBlocks = freeBlocks;
		}
		if (whichInfo & kFSVolInfoNextAlloc)
			info->nextAllocation = 0;
		if (whichInfo & kFSVolInfoRsrcClump)
			info->rsrcClumpSize = 4096;
		if (whichInfo & kFSVolInfoDataClump)
			info->dataClumpSize = 4096;
		if (whichInfo & kFSVolInfoNextID)
			info->nextCatalogID = startup ? 2 : 0;
		if (whichInfo & kFSVolInfoFinderInfo)
		{
			memset(info->finderInfo, 0, sizeof(info->finderInfo));
			// The first word of a volume's Finder information is the ID of its blessed folder, the System Folder of the volume that the
			// system starts from. Here that is /System/Library/CoreServices, as on macOS (Inside Macintosh: Files, volume information).
			struct stat blessed;
			uint32_t blessedID, blessedParent;
			if (startup && ::stat("/System/Library/CoreServices", &blessed) == 0)
			{
				nodeIDsForPath("/System/Library/CoreServices", blessed, &blessedID, &blessedParent);
				info->finderInfo[0] = (UInt8) (blessedID >> 24);
				info->finderInfo[1] = (UInt8) (blessedID >> 16);
				info->finderInfo[2] = (UInt8) (blessedID >> 8);
				info->finderInfo[3] = (UInt8) blessedID;
			}
			if (recorded.present & 2)
				memcpy(info->finderInfo, recorded.finderInfo, sizeof(info->finderInfo));
		}
		if (whichInfo & kFSVolInfoFlags)
		{
			if (startup)
				info->flags = kFSVolFlagDefaultVolumeMask | kFSVolFlagJournalingActiveMask;
			else
				info->flags = vol.readOnly ? kFSVolFlagSoftwareLockedMask : 0;
		}
		if (whichInfo & kFSVolInfoFSInfo)
		{
			info->filesystemID = startup && !g_fsClassicProgram ? 25461 : 0;
			info->signature = startup ? 0x4244 : 0x482b;
		}
		if (whichInfo & kFSVolInfoDriveInfo)
		{
			info->driveNumber = g_fsClassicProgram ? fsClassicDriveNumber(vol.vRefNum) : 1;
			info->driverRefNum = g_fsClassicProgram ? fsClassicDriverRefNum(vol.vRefNum) : 0;
		}
	}

	if (actualVolume)
		*actualVolume = vol.vRefNum;
	if (volumeName)
	{
		volumeName->length = 0;
		// (the colon of a name in the file system is the slash of an HFS name)
		std::string hfsName = vol.name;
		std::replace(hfsName.begin(), hfsName.end(), ':', '/');
		CFStringRef str = CFStringCreateWithCString(nullptr, hfsName.c_str(), kCFStringEncodingUTF8);
		if (str)
		{
			volumeName->length = (UniChar) std::min<CFIndex>(CFStringGetLength(str), 255);
			CFStringGetCharacters(str, CFRangeMake(0, volumeName->length), volumeName->unicode);
			CFRelease(str);
		}
	}
	if (rootDirectory)
		return fsRefOfItem((const uint8_t*) vol.mountPoint.c_str(), rootDirectory, nullptr);
	return noErr;
}

#if !__LP64__
OSErr FSSetVolumeInfo(FSVolumeRefNum volume, FSVolumeInfoBitmap whichInfo, const FSVolumeInfo* info)
{
	if (whichInfo & ~kFSVolInfoSettableInfo)
		return errFSBadInfoBitmap;
	if (whichInfo && !info)
		return paramErr;
	FSVolume mounted;
	if (!fsVolumeByRefNum(volume, mounted))
		return nsvErr;
	if (whichInfo & kFSVolInfoFlags)
	{
		FSVolumeInfo current;
		OSErr status = FSGetVolumeInfo(volume, 0, nullptr, kFSVolInfoFlags, &current, nullptr, nullptr);
		if (status != noErr)
			return status;
		// Changing the host's mount and journaling flags requires a filesystem-specific backend.
		if (info->flags != current.flags)
			return errFSOperationNotSupported;
	}
	if (!(whichInfo & (kFSVolInfoBackupDate | kFSVolInfoFinderInfo)))
		return noErr;
	if (mounted.readOnly)
		return wPrErr;

	static std::mutex metadataLock;
	std::lock_guard<std::mutex> lock(metadataLock);
	const char* path = mounted.mountPoint.c_str();
	VolumeMetadata recorded = {};
	if (getxattr(path, volumeMetadataAttribute, &recorded, sizeof(recorded), 0, 0) != sizeof(recorded))
		recorded.present = 0;
	if (whichInfo & kFSVolInfoBackupDate)
	{
		const UTCDateTime& date = info->backupDate;
		UInt8* b = recorded.backupDate;
		b[0] = date.highSeconds >> 8;
		b[1] = date.highSeconds;
		for (unsigned i = 0; i < 4; ++i)
			b[2 + i] = date.lowSeconds >> (24 - 8 * i);
		b[6] = date.fraction >> 8;
		b[7] = date.fraction;
		recorded.present |= 1;
	}
	if (whichInfo & kFSVolInfoFinderInfo)
	{
		memcpy(recorded.finderInfo, info->finderInfo, sizeof(recorded.finderInfo));
		recorded.present |= 2;
	}
	if (setxattr(path, volumeMetadataAttribute, &recorded, sizeof(recorded), 0, 0) != 0)
		return fsSpecError(errno);
	return noErr;
}
#endif

// Finds the volume an eject or unmount may act on. A refusal leaves dissenter as it was (observed for an unknown
// volume on macOS 10.14.4 and 26.7.3); no dissenting process is identified, so an attempt stores 0.
static OSStatus detachableVolume(FSVolumeRefNum vRefNum, pid_t* dissenter, FSVolume& vol)
{
	if (!fsVolumeByRefNum(vRefNum, vol))
		return nsvErr;
	if (vol.vRefNum == kBootVolumeRefNum)
		return fBsyErr;
	if (dissenter)
		*dissenter = 0;
	return noErr;
}

// QUIRK: the volume reference numbers FSEjectVolumeSync and PBHGetVolParmsSync accept: the numbers of the
// volumes (FileManagerVolumes.cpp), 0 and positive numbers for PBHGetVolParmsSync, and anything else
// fails with nsvErr. The startup volume cannot be ejected: the call answers fBsyErr for it. Evidence:
// black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2), vd-upstream/mac-probes/v665-fs1.c for the
// nsvErr cases and vd-upstream/mac-probes/vols2.c for ejecting the startup volume (fBsyErr) and a mounted disk image (noErr; the
// volume is gone afterwards and its number is nsvErr).
// Other volumes are unmounted and ejected through DiskArbitration, as NSWorkspace does (fsEjectVolumeMount).
// Test: tests/src/file_manager_iterators.c (volume tests), tests/src/file_manager_volumes.c
OSStatus FSEjectVolumeSync(FSVolumeRefNum vRefNum, OptionBits flags, pid_t* dissenter)
{
	FSVolume vol;
	OSStatus err = detachableVolume(vRefNum, dissenter, vol);
	if (err != noErr)
		return err;
	return fsEjectVolumeMount(vol.mountPoint);
}

// Refuses the same volumes as FSEjectVolumeSync
OSStatus FSUnmountVolumeSync(FSVolumeRefNum vRefNum, OptionBits flags, pid_t* dissenter)
{
	FSVolume vol;
	OSStatus err = detachableVolume(vRefNum, dissenter, vol);
	if (err != noErr)
		return err;
	return fsUnmountVolumeMount(vol.mountPoint, (flags & kFSUnmountVolumeForceUnmount) != 0);
}

// Values reported for the volume by version 5 of the volume parameters buffer, as observed for a
// local startup volume on macOS 10.14.4 (tier 2), vd-upstream/mac-probes/v665-fs1.c. A mounted HFS+ disk image
// answers other values (vd-upstream/mac-probes/vols.c, macOS 10.14.4 and 26.7.3 x86_64).
static const SInt32 kVolParmsAttrib = 0x28084408;
static const SInt32 kVolParmsExtendedAttributes = 0x10ac2432;
static const SInt32 kImageVolParmsAttrib = 0x000004c8;
static const SInt32 kImageVolParmsExtendedAttributes = 0x128c243f;
static const UniCharCount kVolParmsMaxNameLength = 85;
static const char kVolParmsDeviceID[] = "";

// Copies the leading bytes of the version 5 volume parameters that fit in a buffer of the given
// size, and returns how many were copied.
static size_t copyVolParms(void* buffer, size_t size, bool startup)
{
	GetVolParmsInfoBuffer parms;
	memset(&parms, 0, sizeof(parms));
	parms.vMVersion = 5;
	parms.vMAttrib = startup ? kVolParmsAttrib : kImageVolParmsAttrib;
	parms.vMExtendedAttributes = startup ? kVolParmsExtendedAttributes : kImageVolParmsExtendedAttributes;
	parms.vMDeviceID = (void*) kVolParmsDeviceID;
	parms.vMMaxNameLength = kVolParmsMaxNameLength;

	const size_t n = std::min<size_t>(size, sizeof(parms));
	memcpy(buffer, &parms, n);
	return n;
}

OSErr PBHGetVolParmsSync(HParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;

	HIOParam& io = paramBlock->ioParam;
	io.ioActCount = 0;

	OSErr err = noErr;
	FSVolume vol;
	bool startup = true;
	if (io.ioVRefNum < 0)
	{
		if (!fsVolumeByRefNum(io.ioVRefNum, vol))
			err = nsvErr;
		else
			startup = vol.vRefNum == kBootVolumeRefNum;
	}
	if (err == noErr && (!io.ioBuffer || io.ioReqCount <= 0))
		err = paramErr;

	if (err == noErr)
		io.ioActCount = (SInt32) copyVolParms(io.ioBuffer, io.ioReqCount, startup);

	io.ioResult = err;
	return err;
}

// QUIRK: fills as many leading bytes of the version 5 buffer as bufferSize allows, and succeeds
// with nothing written when bufferSize is 0 (no error for a short buffer). Only the startup
// volume (-100) and the numbers of mounted volumes are accepted: 0, other negative numbers and positive numbers (which
// PBHGetVolParmsSync accepts) fail with nsvErr and leave the buffer alone. Not documented.
// Evidence: black-box observation on macOS 26.7.3 x86_64 and macOS 10.14.4 i386 (tier 2).
// Test: tests/src/file_manager_volume_parms.c
OSStatus FSGetVolumeParms(FSVolumeRefNum volume, GetVolParmsInfoBuffer* buffer, ByteCount bufferSize)
{
	FSVolume vol;
	if (!fsVolumeByRefNum(volume, vol))
		return nsvErr;
	if (!buffer)
		return paramErr;

	copyVolParms(buffer, bufferSize, vol.vRefNum == kBootVolumeRefNum);
	return noErr;
}

// ---- PBMakeFSRefSync -------------------------------------------------------------------------

// Resolves the Pascal pathname of a legacy parameter block. A name with a colon that does not begin
// with one starts with a volume name and is a full path; otherwise it is relative to the directory
// ioDirID names, or to the current directory for ID 0. A leading colon only marks a relative path,
// and each further empty component goes up one directory.
static OSErr makeFSRefFromHFSPath(const FSRefParam* param, std::string& out)
{
	std::string name;
	if (param->ioNamePtr)
	{
		const unsigned char* pstr = (const unsigned char*) param->ioNamePtr;
		CFStringRef str = CFStringCreateWithBytes(nullptr, pstr + 1, pstr[0], kCFStringEncodingMacRoman, false);
		if (!str)
			return paramErr;
		char buf[1024];
		bool ok = CFStringGetCString(str, buf, sizeof(buf), kCFStringEncodingUTF8);
		CFRelease(str);
		if (!ok)
			return paramErr;
		name = buf;
	}

	const bool fullPath = !name.empty() && name[0] != ':' && name.find(':') != std::string::npos;
	std::string path;
	size_t pos = 0;

	if (fullPath)
	{
		size_t colon = name.find(':');
		FSVolume vol;
		if (!fsVolumeByName(bsdNameOfHFSName(name.substr(0, colon)), vol))
			return nsvErr;
		path = vol.mountPoint;
		pos = colon + 1;
	}
	else
	{
		if (param->ioDirID == 0)
			path = hfsDefaultDirectory();
		else if (param->ioDirID == fsRtParID)
			return nsvErr;
		else
		{
			// (the volume reference number only tells which volume's directory is meant when the ID is a root's)
			FSVolume hint;
			const bool haveHint = param->ioVRefNum < 0 && fsVolumeByRefNum(param->ioVRefNum, hint);
			if (!dirNodeIDToPath(param->ioDirID, path, haveHint ? &hint : nullptr))
				return fnfErr;
		}
		pos = (!name.empty() && name[0] == ':') ? 1 : 0;
	}

	while (pos < name.size())
	{
		size_t colon = name.find(':', pos);
		if (colon == std::string::npos)
			colon = name.size();
		std::string component = name.substr(pos, colon - pos);
		pos = colon + 1;

		if (component.empty())
		{
			size_t slash = path.find_last_of('/');
			path = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
		}
		else
		{
			if (path.empty() || path.back() != '/')
				path += '/';
			path += bsdNameOfHFSName(component);
		}
	}

	out = path;
	return noErr;
}

// QUIRK: PBMakeFSRefSync with a NULL newRef fails with errFSBadFSRef; ioDirID 1, a name that has a
// colon in the middle but does not name this volume, and a volume name that does not exist fail
// with nsvErr, and an unknown directory ID or a missing item with fnfErr; the volume reference
// number is ignored. Not documented. Evidence: black-box observation on macOS 10.14.4, i386 (tier
// 2; the call does not exist in 64-bit processes), vd-upstream/mac-probes/v665-fs2.c.
// Test: tests/src/file_manager_iterators.c (PBMakeFSRefSync tests)
OSErr PBMakeFSRefSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;

	OSErr err;
	std::string path;
	if (!paramBlock->newRef)
		err = errFSBadFSRef;
	else if ((err = makeFSRefFromHFSPath(paramBlock, path)) == noErr)
	{
		if (FSPathMakeRefWithOptions((const uint8_t*) path.c_str(), kFSPathMakeRefDoNotFollowLeafSymlink, paramBlock->newRef, nullptr) != noErr)
			err = fnfErr;
	}

	paramBlock->ioResult = err;
	return err;
}

// Whether the file is an AppleDouble file (errno EINVAL if not) and if so whether it has Darling's overflow mark, which
// Darling writes beside native attributes only
static bool readAppleDouble(const std::string& path, bool& marked)
{
	const int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return false;
	char head[24];
	const ssize_t got = read(fd, head, sizeof(head));
	close(fd);
	errno = EINVAL;
	// magic number and version, then 16 bytes that name the writer
	if (got != (ssize_t) sizeof(head) || memcmp(head, "\x00\x05\x16\x07\x00\x02\x00\x00", 8) != 0)
		return false;
	marked = memcmp(head + 8, "Darling overflow", 16) == 0;
	return true;
}

static bool transferCanceled(const std::atomic<FileTransferState>* control)
{
	return control && control->load() == FileTransferState::canceled;
}

static bool beginTransferCommit(std::atomic<FileTransferState>* control)
{
	FileTransferState expected = FileTransferState::running;
	return !control || control->compare_exchange_strong(expected, FileTransferState::committing);
}

// copyfile() goes on after an attribute it cannot write and may still return 0
static int stopAtError(int what, int stage, copyfile_state_t state, const char* src, const char* dst, void* context)
{
	return stage == COPYFILE_ERR || transferCanceled(static_cast<const std::atomic<FileTransferState>*>(context))
		? COPYFILE_QUIT : COPYFILE_CONTINUE;
}

// copyfile(3) of one item. It fails when data or an attribute cannot be written or the copy cannot be closed; copyfile()
// ignores errors in reading an attribute and in setting flags, mode and dates.
static bool copyItem(const std::string& src, const std::string& dst, copyfile_flags_t what, std::atomic<FileTransferState>* control)
{
	copyfile_state_t state = copyfile_state_alloc();
	if (!state)
		return false;
	const uint32_t blockSize = 1 << 20;
	const bool copied = copyfile_state_set(state, COPYFILE_STATE_STATUS_CB, (const void*) stopAtError) == 0
		&& (!control || copyfile_state_set(state, COPYFILE_STATE_STATUS_CTX, control) == 0)
		&& copyfile_state_set(state, COPYFILE_STATE_BSIZE, &blockSize) == 0
		&& copyfile(src.c_str(), dst.c_str(), state, what | COPYFILE_NOFOLLOW) >= 0;
	// the state holds the descriptors: a late write error shows when they close
	return copyfile_state_free(state) == 0 && copied;
}

// Copies an item with its data, extended attributes (the resource fork and Finder information among them), mode, flags
// and dates
static bool copyRecursive(const std::string& src, const std::string& dst, std::atomic<FileTransferState>* control)
{
	if (transferCanceled(control))
		return false;
	struct stat st;
	if (lstat(src.c_str(), &st) != 0)
		return false;

	copyfile_flags_t what = COPYFILE_ALL;
	if (S_ISDIR(st.st_mode))
	{
		if (mkdir(dst.c_str(), S_IRWXU) != 0 && errno != EEXIST)
			return false;

		DIR* dir = opendir(src.c_str());
		if (!dir)
			return false;

		bool ok = true;
		// "._" files go last: copying their file may have made the one that holds what the host could not keep
		for (int sidecars = 0; ok && sidecars < 2; sidecars++)
		{
			rewinddir(dir);
			struct dirent* entry = nullptr;
			while (ok && (errno = 0, entry = readdir(dir)) != nullptr)
			{
				if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0
						|| (strncmp(entry->d_name, "._", 2) == 0) != sidecars)
					continue;

				std::string subSrc = src + "/" + entry->d_name;
				std::string subDst = dst + "/" + entry->d_name;
				struct stat made;
				// The copy of an item made this "._" file. Only that item's own "._" file may be left out, anything else
				// would be lost.
				if (sidecars && lstat(subDst.c_str(), &made) == 0)
				{
					bool marked;
					ok = lstat((src + "/" + (entry->d_name + 2)).c_str(), &made) == 0 && readAppleDouble(subSrc, marked);
					continue;
				}
				ok = copyRecursive(subSrc, subDst, control);
			}
			// NULL with errno set is a failed read, not the end of the folder
			if (ok && errno != 0)
				ok = false;
		}
		closedir(dir);
		if (!ok)
			return false;
		// after the items, which change the folder's dates and which its own mode may not let in
		what = COPYFILE_METADATA;
	}
	if (!copyItem(src, dst, what, control))
		return false;
	if (!S_ISLNK(st.st_mode))
		return true;
	// copyfile() sets a link's dates through a descriptor, which Darling cannot do. As there, a failure is ignored.
	const struct timespec times[2] = { st.st_atimespec, st.st_mtimespec };
	(void) utimensat(AT_FDCWD, dst.c_str(), times, AT_SYMLINK_NOFOLLOW);
	return true;
}

static bool unicodeNameToUTF8(UniCharCount length, const UniChar* name, std::string& out);

// QUIRK: the new name is an HFS name: a colon gives bdNamErr, more than 255 characters errFSNameTooLong, "." and ".."
// dupFNErr, and an empty name ioErr for a move and dupFNErr for a copy. Not documented. Evidence: black-box
// observation on macOS 26.7.3 (tier 2). Test: tests/src/fs_move_copy_options.c
static OSStatus leafOfNewName(const std::string& source, CFStringRef name, bool copy, std::string& leaf)
{
	if (name)
	{
		UniChar chars[255];
		CFIndex length = CFStringGetLength(name);
		if (length > 255)
			return errFSNameTooLong;
		CFStringGetCharacters(name, CFRangeMake(0, length), chars);
		if (!unicodeNameToUTF8(length, chars, leaf) || leaf.find(':') != std::string::npos)
			return bdNamErr;
		if (leaf.empty())
			return copy ? dupFNErr : ioErr;
		leaf = bsdNameOfHFSName(leaf);
	}
	else
		leaf = source.substr(source.rfind('/') + 1);
	return leaf.empty() || leaf == "." || leaf == ".." ? dupFNErr : noErr;
}

static bool sameItem(const struct stat& a, const struct stat& b)
{
	return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

// Whether the folder at path is dir or lies below it, going by device and inode. An unreadable chain counts as inside.
static bool isWithin(std::string path, const struct stat& dir)
{
	struct stat st, parent;
	if (stat(path.c_str(), &st) != 0)
		return true;
	while (!sameItem(st, dir))
	{
		path += "/..";
		if (stat(path.c_str(), &parent) != 0)
			return true;
		if (sameItem(st, parent))
			return false;
		st = parent;
	}
	return true;
}

// Whether the folder has an entry spelled exactly like that, which a folder that folds case may not
static bool hasEntry(const std::string& folder, const std::string& name)
{
	DIR* dir = opendir(folder.c_str());
	if (!dir)
		return false;
	struct dirent* entry;
	while ((entry = readdir(dir)) != nullptr && name != entry->d_name)
		;
	closedir(dir);
	return entry != nullptr;
}

// Whether the folder at path has below it a folder of another file system than device, or one that cannot be read
static bool holdsMount(const std::string& path, dev_t device)
{
	DIR* dir = opendir(path.c_str());
	if (!dir)
		return true;

	bool found = false;
	struct dirent* entry = nullptr;
	while (!found && (errno = 0, entry = readdir(dir)) != nullptr)
	{
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;
		std::string child = path + "/" + entry->d_name;
		struct stat st;
		if (lstat(child.c_str(), &st) != 0)
			found = true;
		else if (S_ISDIR(st.st_mode))
			found = st.st_dev != device || holdsMount(child, device);
	}
	if (!entry && errno != 0)
		found = true;
	closedir(dir);
	return found;
}

// Removes an item and everything in it. Symbolic links are removed, never followed, and a folder that is not on
// device, the file system of the folder it is in, is not entered.
static void removeTree(const std::string& path, dev_t device)
{
	struct stat st;
	if (lstat(path.c_str(), &st) != 0)
		return;
	if (!S_ISDIR(st.st_mode))
	{
		unlink(path.c_str());
		return;
	}
	if (st.st_dev != device)
		return;
	chmod(path.c_str(), (st.st_mode & 07777) | S_IRWXU);
	if (DIR* dir = opendir(path.c_str()))
	{
		while (struct dirent* entry = readdir(dir))
			if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
				removeTree(path + "/" + entry->d_name, device);
		closedir(dir);
	}
	rmdir(path.c_str());
}

// A name in dir that nothing has
static bool unusedName(const std::string& dir, std::string& out)
{
	out = dir + "/.fsop.XXXXXX";
	return mkdtemp(&out[0]) != nullptr && rmdir(out.c_str()) == 0;
}

// rename() takes a staged item's "._" file along, but not over one that is not Darling's: one without the mark, on a
// file system with native attributes (where the staged one has it). The copy then fails rather than lose attributes.
static bool sidecarCanFollow(const std::string& dir, const std::string& staged, const std::string& leaf)
{
	const std::string from = dir + "/._" + staged.substr(dir.size() + 1);
	struct stat st;
	if (lstat(from.c_str(), &st) != 0)
		return true;
	// names that can have no "._" file
	if (leaf.size() > 252 || leaf.compare(0, 2, "._") == 0)
		return false;
	bool targetMarked = false, stagedMarked = false;
	if (!readAppleDouble(dir + "/._" + leaf, targetMarked))
		return errno == ENOENT;
	return targetMarked || (readAppleDouble(from, stagedMarked) && !stagedMarked);
}

// Renames item to target. A target that exists is replaced in one step, or with aside (a folder is involved) renamed
// aside first, removed only once item is in its place and renamed back if item cannot take it, so that a failure loses
// neither. An old item that cannot be fully removed stays as .fsop.* beside the new one, and the call still succeeds.
// If another item takes the name meanwhile, the call fails and the old folder stays as .fsop.*.
static OSStatus putInPlace(const std::string& item, const std::string& target, const std::string& dir, bool exists,
	bool aside, dev_t device)
{
	std::string old;
	if (aside && (!unusedName(dir, old) || ::rename(target.c_str(), old.c_str()) != 0))
		return fsSpecError(errno);
	int renamed = exists && !aside ? ::rename(item.c_str(), target.c_str())
		: renamex_np(item.c_str(), target.c_str(), RENAME_EXCL);
	if (renamed != 0)
	{
		OSStatus err = errno == EXDEV ? diffVolErr : fsSpecError(errno);
		if (aside)
			renamex_np(old.c_str(), target.c_str(), RENAME_EXCL);
		return err;
	}
	if (aside)
		removeTree(old, device);
	return noErr;
}

// Renames an item to another spelling of its name in a folder that folds case, where rename() alone does nothing
static OSStatus respell(const std::string& source, const std::string& target, const std::string& dir)
{
	std::string aside;
	if (!unusedName(dir, aside) || ::rename(source.c_str(), aside.c_str()) != 0)
		return fsSpecError(errno);
	if (renamex_np(aside.c_str(), target.c_str(), RENAME_EXCL) == 0)
		return noErr;
	OSStatus err = fsSpecError(errno);
	renamex_np(aside.c_str(), source.c_str(), RENAME_EXCL);
	return err;
}

// QUIRK: kFSFileOperationOverwrite replaces the target as a whole, never merging folders. An item moved onto itself
// stays, with noErr; copied onto itself it gives dupFNErr. Not documented. Evidence: black-box observation on
// macOS 26.7.3 (tier 2). Test: tests/src/fs_move_copy_options.c
// Unlike macOS, a folder is not copied into itself (paramErr), and nothing that contains the source is replaced.
// A folder holding another file system is not replaced (fBsyErr). A target with an unreadable subfolder is refused
// with fBsyErr too, and a bind mount of the same file system is not noticed. The other option bits
// (SkipSourcePermissionCheck, DoNotMoveAcrossVolumes, SkipPreflight) are ignored; a move never crosses volumes.
static OSStatus transferItem(const std::string& source, const std::string& destDir, CFStringRef name,
	OptionBits options, bool copy, std::string& target, std::atomic<FileTransferState>* control = nullptr)
{
	if (transferCanceled(control))
		return userCanceledErr;
	std::string leaf;
	OSStatus err = leafOfNewName(source, name, copy, leaf);
	if (err != noErr)
		return err;

	struct stat sourceStat, dirStat, parentStat, oldStat, linkedStat;
	if (lstat(source.c_str(), &sourceStat) != 0 || stat(destDir.c_str(), &dirStat) != 0)
		return fnfErr;
	if (!S_ISDIR(dirStat.st_mode))
		return dirNFErr;

	target = destDir;
	if (target.back() != '/')
		target += '/';
	target += leaf;

	bool exists = lstat(target.c_str(), &oldStat) == 0;
	if (!exists && errno != ENOENT)
		return fsSpecError(errno);
	// npos + 1 is 0: a source with no folder in its path is in "."
	size_t slash = source.rfind('/');
	std::string sourceLeaf = source.substr(slash + 1);
	std::string parent = slash == std::string::npos ? "." : source.substr(0, slash + 1);
	if (exists && sameItem(sourceStat, oldStat))
	{
		if (stat(parent.c_str(), &parentStat) != 0)
			return fsSpecError(errno);
		bool sameParent = sameItem(parentStat, dirStat);
		// Another hard link is an existing target like any other. Only a file with several links can have two names;
		// a folder that folds case finds its one entry under either spelling.
		bool otherLink = !S_ISDIR(sourceStat.st_mode) && sourceStat.st_nlink > 1
			&& !(sameParent && (leaf == sourceLeaf || !hasEntry(parent, sourceLeaf) || !hasEntry(destDir, leaf)));
		if (!otherLink)
		{
			if (copy)
				return dupFNErr;
			if (!beginTransferCommit(control))
				return userCanceledErr;
			return sameParent && leaf != sourceLeaf && !hasEntry(destDir, leaf) ? respell(source, target, destDir) : noErr;
		}
	}
	if (exists && !(options & kFSFileOperationOverwrite))
		return dupFNErr;
	if (S_ISDIR(sourceStat.st_mode) && isWithin(destDir, sourceStat))
		return paramErr;
	if (exists)
	{
		if (S_ISDIR(oldStat.st_mode) && isWithin(parent, oldStat))
			return paramErr;
		// a link moved over the item it leads to would lead to itself
		if (S_ISLNK(sourceStat.st_mode) && stat(source.c_str(), &linkedStat) == 0 && sameItem(linkedStat, oldStat))
			return paramErr;
		if (S_ISDIR(oldStat.st_mode) && holdsMount(target, oldStat.st_dev))
			return fBsyErr;
	}

	bool aside = exists && (S_ISDIR(sourceStat.st_mode) || S_ISDIR(oldStat.st_mode));
	if (!copy)
	{
		if (!beginTransferCommit(control))
			return userCanceledErr;
		// rename() does nothing between two links of one file, and the target already is what was asked for
		if (exists && sameItem(sourceStat, oldStat))
			return ::unlink(source.c_str()) == 0 ? (OSStatus) noErr : (OSStatus) fsSpecError(errno);
		return putInPlace(source, target, destDir, exists, aside, dirStat.st_dev);
	}

	// The copy is made beside the target, so the target is untouched until the copy is complete
	std::string staged;
	if (!unusedName(destDir, staged))
		return fsSpecError(errno);
	bool copied = copyRecursive(source, staged, control) && sidecarCanFollow(destDir, staged, leaf);
	if (!beginTransferCommit(control))
		err = userCanceledErr;
	else if (!copied)
		err = ioErr;
	else
		err = putInPlace(staged, target, destDir, exists, aside, dirStat.st_dev);
	if (err != noErr)
		removeTree(staged, dirStat.st_dev);
	return err;
}

static OSStatus transferObject(const FSRef* source, const FSRef* destinationDir, CFStringRef name, FSRef* newRef,
	OptionBits options, bool copy)
{
	std::string srcPath, dstDirPath, targetPath;

	if (!source || !destinationDir)
		return paramErr;

	if (!FSRefMakePath(source, srcPath) || !FSRefMakePath(destinationDir, dstDirPath))
		return fnfErr;

	OSStatus err = transferItem(srcPath, dstDirPath, name, options, copy, targetPath);
	if (err == noErr && newRef)
		fsRefOfItem((const uint8_t*) targetPath.c_str(), newRef, nullptr);
	return err;
}

extern "C" OSStatus FSCopyObjectSync(const FSRef *source, const FSRef *destinationDir, CFStringRef copyName, FSRef *newRef, OptionBits options)
{
	return transferObject(source, destinationDir, copyName, newRef, options, true);
}

extern "C" OSStatus FSMoveObjectSync(const FSRef *source, const FSRef *destinationDir, CFStringRef moveName, FSRef *newRef, OptionBits options)
{
	return transferObject(source, destinationDir, moveName, newRef, options, false);
}

// The same on paths: the caller frees the path of the new item, which is NULL after an error
OSStatus transferFileManagerPath(const char* sourcePath, const char* destDirPath, CFStringRef name, char** targetPath,
	OptionBits options, bool copy, std::atomic<FileTransferState>* control)
{
	if (targetPath)
		*targetPath = nullptr;
	if (!sourcePath || !destDirPath)
		return paramErr;

	// "folder/" names the folder, and a link written that way is still the link
	std::string source = sourcePath, target;
	while (source.size() > 1 && source.back() == '/')
		source.pop_back();

	// The returned path is resolved; the folder is resolved first, so that nothing can fail once the item has moved
	char folder[PATH_MAX];
	if (targetPath && realpath(destDirPath, folder))
		destDirPath = folder;

	OSStatus err = transferItem(source, destDirPath, name, options, copy, target, control);
	if (err == noErr && targetPath)
		*targetPath = strdup(target.c_str());
	return err;
}

extern "C" OSStatus FSPathCopyObjectSync(const char* sourcePath, const char* destDirPath, CFStringRef destName,
	char** targetPath, OptionBits options)
{
	return transferFileManagerPath(sourcePath, destDirPath, destName, targetPath, options, true);
}

extern "C" OSStatus FSPathMoveObjectSync(const char* sourcePath, const char* destDirPath, CFStringRef destName,
	char** targetPath, OptionBits options)
{
	return transferFileManagerPath(sourcePath, destDirPath, destName, targetPath, options, false);
}


// Converts a UTF-16 name as taken by the FS*Unicode calls to UTF-8. These names are HFS names, in which the slash is
// a character like any other and the colon is not one; the BSD name has the two swapped (bsdNameOfHFSName).
static bool unicodeNameToUTF8(UniCharCount length, const UniChar* name, std::string& out)
{
	CFStringRef str = CFStringCreateWithCharacters(NULL, name, length);
	if (!str)
		return false;

	CFIndex bufsize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
	std::unique_ptr<char[]> buf(new char[bufsize]);
	bool ok = CFStringGetCString(str, buf.get(), bufsize, kCFStringEncodingUTF8);
	CFRelease(str);

	if (ok)
		out = buf.get();
	return ok;
}

// QUIRK: FSCreateFileUnicode stores a slash in the requested name as a colon, fails with bdNamErr for a name
// containing a colon, with errFSMissingName for an empty name and with dupFNErr for an existing one.
// Not documented. Evidence: black-box observation on macOS 10.14.4 and 26.7.3 (tier 2).
// Test: tests/src/file_manager_unicode.c (test_quirk_create_file_slash_becomes_colon, test_quirk_names_swap_slash_and_colon)
extern "C" OSErr FSCreateFileUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec)
{
	std::string dir, leaf;

	if (!parentRef)
		return errFSBadFSRef;
	if (nameLength == 0)
		return errFSMissingName;
	if (!name)
		return bdNamErr;
	if (nameLength > 255)
		return errFSNameTooLong;
	if (!FSRefMakePath(parentRef, dir))
		return fnfErr;
	if (!unicodeNameToUTF8(nameLength, name, leaf) || leaf.find(':') != std::string::npos)
		return bdNamErr;

	leaf = bsdNameOfHFSName(leaf);

	struct stat st;
	if (stat(dir.c_str(), &st) != 0)
		return fnfErr;
	if (!S_ISDIR(st.st_mode))
		return errFSNotAFolder;

	std::string path = dir;
	if (path.back() != '/')
		path += '/';
	path += leaf;

	int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
	if (fd == -1)
		return fsSpecError(errno);
	close(fd);

	if (newSpec)
	{
		memset(newSpec, 0, sizeof(*newSpec));
#if !__LP64__
		fsSpecForPath(path, newSpec);
#endif
	}

	FSRef created;
	OSStatus status = fsRefOfItem((const uint8_t*) path.c_str(), &created, nullptr);
	if (status != noErr)
		return status;

	if (whichInfo != kFSCatInfoNone && catalogInfo)
	{
		status = FSSetCatalogInfo(&created, whichInfo, catalogInfo);
		if (status != noErr)
			return status;
	}

	if (newRef)
		*newRef = created;
	return noErr;
}

// QUIRK: FSMakeFSRefUnicode answers the parent itself for an empty name and bdNamErr for a name containing a colon
// or equal to ".."; a slash in the name is a colon in the BSD name, not a separator of folders.
// Not documented. Evidence: black-box observation on macOS 10.14.4 and 26.7.3 (tier 2).
// Test: tests/src/file_manager_unicode.c (test_quirk_make_fsref_special_names)
extern "C" OSStatus FSMakeFSRefUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name,
	TextEncoding textEncodingHint, FSRef* newRef)
{
	std::string dir, leaf;
	(void) textEncodingHint;

	if (!parentRef || !newRef)
		return errFSBadFSRef;
	if (nameLength > 0 && !name)
		return bdNamErr;
	if (!FSRefMakePath(parentRef, dir))
		return fnfErr;

	struct stat st;
	if (lstat(dir.c_str(), &st) != 0)
		return fnfErr;
	if (!S_ISDIR(st.st_mode))
		return errFSNotAFolder;

	if (nameLength == 0)
	{
		*newRef = *parentRef;
		return noErr;
	}
	if (nameLength > 255)
		return errFSNameTooLong;
	if (!unicodeNameToUTF8(nameLength, name, leaf))
		return bdNamErr;
	if (leaf.find(':') != std::string::npos || leaf == "..")
		return bdNamErr;
	leaf = bsdNameOfHFSName(leaf);

	std::string path = dir;
	if (path.back() != '/')
		path += '/';
	path += leaf;

	if (lstat(path.c_str(), &st) != 0)
		return errno == ENOTDIR ? errFSNotAFolder : fnfErr;

	return fsRefOfItem((const uint8_t*) path.c_str(), newRef, nullptr);
}

extern "C" CFStringRef FSCreateStringFromHFSUniStr(CFAllocatorRef alloc, const HFSUniStr255* uniStr)
{
	if (!uniStr)
		return NULL;

	UniCharCount length = std::min<UniCharCount>(uniStr->length, 255);
	return CFStringCreateWithCharacters(alloc, uniStr->unicode, length);
}

extern "C" OSStatus FSGetHFSUniStrFromString(CFStringRef theString, HFSUniStr255* theOutString)
{
	if (!theString || !theOutString)
		return paramErr;

	CFIndex length = CFStringGetLength(theString);
	if (length > 255)
		return errFSNameTooLong;

	theOutString->length = length;
	CFStringGetCharacters(theString, CFRangeMake(0, length), theOutString->unicode);
	return noErr;
}

static std::string trashDirectoryPath()
{
	const char* home = getenv("HOME");
	if (!home || !*home)
	{
		struct passwd* pw = getpwuid(getuid());
		home = pw ? pw->pw_dir : nullptr;
	}
	if (!home || !*home)
		return std::string();
	return std::string(home) + "/.Trash";
}

// QUIRK: when the trash already holds an item of that name, the moved item is renamed to the name followed by
// a space and the local time as HH-MM-SS-mmm, with the original extension (if any) after it.
// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: tests/src/file_manager_unicode.c (test_quirk_trash_name_collision)
extern "C" OSStatus FSMoveObjectToTrashSync(const FSRef* source, FSRef* target, OptionBits options)
{
	(void) options;

	std::string srcPath, trash;
	if (!source)
		return errFSBadFSRef;
	if (!FSRefMakePath(source, srcPath))
		return fnfErr;

	struct stat st;
	if (lstat(srcPath.c_str(), &st) != 0)
		return fnfErr;

	trash = trashDirectoryPath();
	if (trash.empty())
		return fnfErr;
	if (mkdir(trash.c_str(), 0700) != 0 && errno != EEXIST)
		return fsSpecError(errno);

	std::string name = srcPath.substr(srcPath.rfind('/') + 1);
	if (name.empty())
		return paramErr;

	if (lstat((trash + "/" + name).c_str(), &st) == 0)
	{
		struct timeval tv;
		struct tm tmv;
		char stamp[32];

		gettimeofday(&tv, nullptr);
		localtime_r(&tv.tv_sec, &tmv);
		snprintf(stamp, sizeof(stamp), " %02d-%02d-%02d-%03d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec, (int) (tv.tv_usec / 1000));

		size_t dot = name.rfind('.');
		std::string ext = (dot != std::string::npos && dot > 0) ? name.substr(dot) : std::string();
		name = name + stamp + ext;
	}

	FSRef trashRef;
	OSStatus status = fsRefOfItem((const uint8_t*) trash.c_str(), &trashRef, nullptr);
	if (status != noErr)
		return status;

	CFStringRef cfName = CFStringCreateWithCString(NULL, hfsNameOfBSDName(name).c_str(), kCFStringEncodingUTF8);
	if (!cfName)
		return paramErr;
	status = FSMoveObjectSync(source, &trashRef, cfName, target, 0);
	CFRelease(cfName);
	return status;
}

#if !__LP64__
// FSSpec: the 32-bit File Manager's name for an item, the volume, the ID of the parent directory
// and the name of the item. The name is the item's name in the file system, not an HFS name.

std::string fsSpecDirectory(SInt16 vRefNum, SInt32 dirID, bool* ok)
{
	std::string path;

	// The default directory (ID 0, which HSetVol changes), the root of a volume or a directory seen before
	*ok = hfsBaseDirectory(vRefNum, dirID, path) == noErr;
	return path;
}

// The volume a name under fsRtParID stands for: the volume's name names the volume's root directory
bool fsSpecIsRootName(ConstStr255Param name, FSVolume* volume)
{
	FSVolume vol;
	if (!name || name[0] == 0 || !fsVolumeByName(bsdNameOfHFSName(hfsNameToUTF8(name + 1, name[0])), vol))
		return false;
	if (volume)
		*volume = vol;
	return true;
}

// The root directory of a volume is described by the volume's name, with fsRtParID as its parent.
void fillRootFSSpec(FSSpec* spec, const FSVolume& volume)
{
	const std::string name = utf8ToHFSName(hfsNameOfBSDName(volume.name));
	const size_t length = std::min<size_t>(name.size(), sizeof(spec->name) - 1);

	memset(spec, 0, sizeof(*spec));
	spec->vRefNum = volume.vRefNum;
	spec->parID = fsRtParID;
	spec->name[0] = (unsigned char) length;
	memcpy(spec->name + 1, name.data(), length);
}

// The name of an FSSpec may be a partial path (with colons) relative to parID, and a spec with parID 0 names an item of the default
// directory (a program may fill an FSSpec in itself: zero volume and directory, a name or a partial path). Observed on macOS 10.14.4 i386
// (tier 2): a spec made by FSMakeFSSpec for a directory, with its name replaced by ":Top:Sub:DATA.txt" (Top being that directory), opens the
// file through FSpOpenDF; a spec of volume 0 and parID 0 with the name "Python" or ":Python" opens that item of the default directory, and
// ":MacOS:Python" (a folder that is not in it) gives dirNFErr.
// Test: tests/src/fsspec_partial_paths.c
bool fsSpecPath(const FSSpec* spec, std::string& path)
{
	bool ok;

	if (spec && spec->parID != fsRtParID && spec->name[0] > 0 && spec->name[0] <= sizeof(spec->name) - 1 && spec->name[1] != '/'
		&& (spec->parID == 0 || memchr(spec->name + 1, ':', spec->name[0]) != nullptr))
		return hfsPath(spec->vRefNum, spec->parID, spec->name, path) == noErr;
	if (!spec || spec->name[0] == 0 || spec->name[0] > sizeof(spec->name) - 1)
		return false;
	if (spec->parID == fsRtParID)
	{
		// The volume's name under fsRtParID names the root directory of the volume
		FSVolume vol;
		if (!fsSpecIsRootName(spec->name, &vol))
			return false;
		path = vol.mountPoint;
		return true;
	}
	path = fsSpecDirectory(spec->vRefNum, spec->parID, &ok);
	if (!ok)
		return false;
	if (path.empty() || path.back() != '/')
		path += '/';
	path += bsdNameOfHFSName(hfsNameToUTF8(spec->name + 1, spec->name[0]));
	return true;
}

OSErr fsSpecForPath(const std::string& path, FSSpec* spec)
{
	size_t slash = path.find_last_of('/');
	std::string parent = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
	std::string leaf = path.substr(slash == std::string::npos ? 0 : slash + 1);
	struct stat st;
	uint32_t nodeID, parentID;

	memset(spec, 0, sizeof(*spec));
	if (::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode) && fsPathIsVolumeRoot(path, st))
	{
		FSVolume vol;
		if (fsVolumeForPath(path, vol))
		{
			fillRootFSSpec(spec, vol);
			return noErr;
		}
	}
	const std::string name = utf8ToHFSName(hfsNameOfBSDName(leaf));
	if (name.empty() || name.size() > sizeof(spec->name) - 1)
		return bdNamErr;
	if (::stat(parent.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
		return dirNFErr;
	nodeIDsForPath(parent, st, &nodeID, &parentID);
	spec->vRefNum = fsVolumeRefNumForPath(parent);
	spec->parID = (SInt32) nodeID;
	spec->name[0] = (unsigned char) name.size();
	memcpy(spec->name + 1, name.data(), name.size());
	return noErr;
}

OSErr FSMakeFSSpec(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, FSSpec* spec)
{
	bool ok;
	std::string dir, path;
	struct stat st;
	size_t nameLength = fileName ? fileName[0] : 0;

	if (!spec)
		return paramErr;
	memset(spec, 0, sizeof(*spec));
	// A name with colons is an HFS path, which starts with the volume's name or with a colon
	unsigned char converted[256];
	bool utf8Name = false;	// the name is the resolved UTF-8 path, not the caller's Mac OS Roman
	if (fileName && nameLength > 0 && fileName[1] != '/' && memchr(fileName + 1, ':', nameLength) && dirID != fsRtParID)
	{
		std::string resolved;
		OSErr hfsErr = hfsPath(vRefNum, dirID, fileName, resolved);
		if (hfsErr != noErr)
			return hfsErr;
		if (resolved.size() > 255)
			return bdNamErr;
		converted[0] = (unsigned char) resolved.size();
		memcpy(converted + 1, resolved.data(), resolved.size());
		fileName = converted;
		nameLength = converted[0];
		dirID = fsRtDirID;
		utf8Name = true;
	}
	if (dirID == fsRtParID)
	{
		// The parent of the root directory is no directory: the only item it holds, by the volume's
		// name, is the root directory. Any other name is a volume that does not exist (the same error
		// PBMakeFSRefSync gives for this ID).
		FSVolume vol;
		if (!fsSpecIsRootName(fileName, &vol))
			return nsvErr;
		fillRootFSSpec(spec, vol);
		return noErr;
	}
	const bool fullPath = nameLength > 0 && fileName[1] == '/';
	if (!fullPath)
	{
		// a volume reference number that names no volume
		FSVolume unused;
		if (vRefNum < 0 && (dirID == 0 || dirID == fsRtDirID) && !fsVolumeByRefNum(vRefNum, unused))
			return nsvErr;
		dir = fsSpecDirectory(vRefNum, dirID, &ok);
		// QUIRK: a directory ID that names no directory gives fnfErr, not dirNFErr. Not documented. Evidence:
		// black-box observation on macOS 10.14.4 i386 (tier 2).
		// Test: tests/src/fsspec_calls.c (the call with directory ID 0x7fffff00)
		if (!ok)
			return fnfErr;
	}
	const std::string leafName = nameLength == 0 ? std::string()
		: utf8Name ? std::string((const char*) fileName + 1, nameLength)
		: fullPath ? hfsNameToUTF8(fileName + 1, nameLength) : bsdNameOfHFSName(hfsNameToUTF8(fileName + 1, nameLength));
	if (fullPath)
		path = leafName;	// a full path
	else
	{
		path = dir;
		if (nameLength > 0 && utf8Name)
		{
			if (path.empty() || path.back() != '/')
				path += '/';
			path += leafName;
		}
		else if (nameLength > 0)
		{
			// names are compared without regard to case (fsChildPath)
			path = fsChildPath(dir, hfsNameToUTF8(fileName + 1, nameLength));
		}
	}
	while (path.size() > 1 && path.back() == '/')
		path.pop_back();

	// The spec of an item names the item and the directory that holds it. The item may not exist
	// yet, if its directory does (the spec is filled in and the result is fnfErr).
	size_t slash = path.find_last_of('/');
	std::string parent = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
	std::string leaf = path == "/" ? std::string() : path.substr(slash + 1);

	if (::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode) && fsPathIsVolumeRoot(path, st))
	{
		// The root directory of a volume itself (fsRtDirID with an empty name)
		FSVolume vol;
		if (fsVolumeForPath(path, vol))
		{
			fillRootFSSpec(spec, vol);
			return noErr;
		}
	}
	if (::stat(parent.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
		return dirNFErr;
	const std::string name = utf8ToHFSName(hfsNameOfBSDName(leaf));
	if (name.size() > sizeof(spec->name) - 1)
		return bdNamErr;

	// Registers the node ID of the directory
	uint32_t nodeID, parentID;
	nodeIDsForPath(parent, st, &nodeID, &parentID);
	spec->vRefNum = fsVolumeRefNumForPath(parent);
	spec->parID = (SInt32) nodeID;
	spec->name[0] = (unsigned char) name.size();
	memcpy(spec->name + 1, name.data(), name.size());
	return (::lstat(path.c_str(), &st) == 0 || fsSidecarOnly(path, nullptr)) ? noErr : fnfErr;
}

OSStatus FSpMakeFSRef(const FSSpec* source, FSRef* newRef)
{
	std::string path;

	if (!newRef || !source)
		return paramErr;
	if (source->name[0] == 0)
	{
		// QUIRK: an FSSpec without a name designates the directory whose ID it carries (fsRtDirID is the root); FSpMakeFSRef gives a reference to that directory. An unknown directory
		// is fnfErr, and the ID of the parent of the root, fsRtParID, nsvErr. Not documented (the Files
		// documentation describes a name for every FSSpec). Evidence: black-box observation on macOS 10.14.4 i386
		// (tier 2): folders from FindFolder, the root, an unknown ID and fsRtParID.
		// Test: tests/src/fsspec_nameless_folder.c
		bool ok;
		if (source->parID == fsRtParID)
			return nsvErr;
		path = fsSpecDirectory(source->vRefNum, source->parID, &ok);
		if (!ok)
			return fnfErr;
		return fsRefOfItem((const uint8_t*) path.c_str(), newRef, nullptr);
	}
	if (!fsSpecPath(source, path))
		return fnfErr;
	return fsRefOfItem((const uint8_t*) path.c_str(), newRef, nullptr);
}

OSErr FSpDelete(const FSSpec* spec)
{
	std::string path;
	struct stat st;

	if (!fsSpecPath(spec, path))
		return fnfErr;
	if (::lstat(path.c_str(), &st) != 0)
		return fsSpecError(errno);
	if (S_ISDIR(st.st_mode))
	{
		if (::rmdir(path.c_str()) != 0)
			return errno == ENOTEMPTY ? fBsyErr : fsSpecError(errno);
		return noErr;
	}
	// A locked file (no write permission bit at all) cannot be deleted
	if ((st.st_mode & 0222) == 0)
		return fLckdErr;
	return ::unlink(path.c_str()) == 0 ? noErr : fsSpecError(errno);
}

// The Finder information is kept in the extended attribute macOS keeps it in
static const char kFinderInfoAttribute[] = "com.apple.FinderInfo";

OSErr FSpGetFInfo(const FSSpec* spec, FInfo* fndrInfo)
{
	std::string path;
	struct stat st;
	uint8_t raw[32];

	if (!fndrInfo)
		return paramErr;
	if (!fsSpecPath(spec, path))
		return fnfErr;
	if (!fsStatOrSidecar(path, &st))
		return fsSpecError(errno);
	// QUIRK: a directory is not a file here: fnfErr, as PBHGetFInfo answers (see fileInfoCall in FileManagerHFS.cpp for the
	// evidence). Test: tests/src/file_manager_finfo_folder.c (quirk_finfo_of_a_folder_is_fnfErr)
	if (S_ISDIR(st.st_mode))
		return fnfErr;
	memset(raw, 0, sizeof(raw));
	if (fsGetxattrOrSidecar(path, kFinderInfoAttribute, raw, sizeof(raw)) < 0 && errno != ENOATTR)
		return fsSpecError(errno);
	memset(fndrInfo, 0, sizeof(*fndrInfo));
	// The first 16 bytes of the Finder information of a file, big-endian: type, creator, flags, location, folder
	fndrInfo->fdType = (raw[0] << 24) | (raw[1] << 16) | (raw[2] << 8) | raw[3];
	fndrInfo->fdCreator = (raw[4] << 24) | (raw[5] << 16) | (raw[6] << 8) | raw[7];
	fndrInfo->fdFlags = (raw[8] << 8) | raw[9];
	fndrInfo->fdLocation.v = (SInt16) ((raw[10] << 8) | raw[11]);
	fndrInfo->fdLocation.h = (SInt16) ((raw[12] << 8) | raw[13]);
	fndrInfo->fdFldr = (SInt16) ((raw[14] << 8) | raw[15]);
	return noErr;
}

OSErr FSpSetFInfo(const FSSpec* spec, const FInfo* fndrInfo)
{
	std::string path;
	struct stat st;
	uint8_t raw[32];

	if (!fndrInfo)
		return paramErr;
	if (!fsSpecPath(spec, path))
		return fnfErr;
	if (::stat(path.c_str(), &st) != 0)
		return fsSpecError(errno);
	// The rest of the Finder information stays as it is
	memset(raw, 0, sizeof(raw));
	path = fsContentPath(path);
	if (getxattr(path.c_str(), kFinderInfoAttribute, raw, sizeof(raw), 0, 0) < 0 && errno != ENOATTR)
		return fsSpecError(errno);
	raw[0] = fndrInfo->fdType >> 24; raw[1] = fndrInfo->fdType >> 16; raw[2] = fndrInfo->fdType >> 8; raw[3] = fndrInfo->fdType;
	raw[4] = fndrInfo->fdCreator >> 24; raw[5] = fndrInfo->fdCreator >> 16; raw[6] = fndrInfo->fdCreator >> 8; raw[7] = fndrInfo->fdCreator;
	raw[8] = fndrInfo->fdFlags >> 8; raw[9] = fndrInfo->fdFlags;
	raw[10] = fndrInfo->fdLocation.v >> 8; raw[11] = fndrInfo->fdLocation.v;
	raw[12] = fndrInfo->fdLocation.h >> 8; raw[13] = fndrInfo->fdLocation.h;
	raw[14] = fndrInfo->fdFldr >> 8; raw[15] = fndrInfo->fdFldr;
	if (setxattr(path.c_str(), kFinderInfoAttribute, raw, sizeof(raw), 0, 0) != 0)
		return fsSpecError(errno);
	return noErr;
}

OSErr FSpCreate(const FSSpec* spec, OSType creator, OSType fileType, ScriptCode scriptTag)
{
	std::string path;

	if (!fsSpecPath(spec, path))
		return dirNFErr;
	int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
	if (fd < 0)
		return fsSpecError(errno);
	::close(fd);

	FInfo info;
	memset(&info, 0, sizeof(info));
	info.fdType = fileType;
	info.fdCreator = creator;
	return FSpSetFInfo(spec, &info);
}

// The classic file access calls: they open a file by FSSpec and read and write at its mark, on the same fork
// references as FSOpenFork. The permission is that of the File Manager: fsCurPerm opens the fork for reading and
// writing if the file allows it, and for reading otherwise; fsRdWrShPerm is read and write.
// Reference: File Manager Reference (Inside Macintosh: Files).
static OSErr openForkOfSpec(const FSSpec* spec, bool resourceFork, SInt8 permission, FSIORefNum* refNum)
{
	std::string path;
	FSRef ref;
	HFSUniStr255 forkName;

	if (!refNum)
		return paramErr;
	*refNum = 0;
	if (!fsSpecPath(spec, path))
		return fnfErr;
	fsMakeFileOfSidecar(path);
	OSStatus status = fsRefOfItem((const uint8_t*) path.c_str(), &ref, nullptr);
	if (status != noErr)
	{
		// a folder of a partial path that is not there is dirNFErr (observed on macOS 10.14.4 i386: tests/src/fsspec_partial_paths.c)
		struct stat parent;
		size_t slash = path.find_last_of('/');
		if (status == fnfErr && slash != std::string::npos && slash > 0 && ::stat(path.substr(0, slash).c_str(), &parent) != 0)
			return dirNFErr;
		return (OSErr) status;
	}
	// QUIRK: opening a folder with the old File Manager open calls is fnfErr: a folder has no data fork and no resource fork. Not
	// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, FSpOpenDF and FSpOpenRF on a folder; FSOpenFork,
	// which is not this call, answers for a folder as before).
	// Test: test_quirk_open_folder_is_fnfErr in tests/src/file_manager_open_directory.c
	struct stat openStat;
	if (::stat(path.c_str(), &openStat) == 0 && S_ISDIR(openStat.st_mode))
		return fnfErr;
	if (resourceFork)
		FSGetResourceForkName(&forkName);
	else
		forkName.length = 0;
	if (resourceFork)
		permission = fsRdPerm; // the resource fork is held in memory and cannot be written back
	if (permission == fsRdWrShPerm)
		permission = fsRdWrPerm;
	if (permission == fsCurPerm)
	{
		OSErr err = FSOpenFork(&ref, forkName.length, forkName.unicode, fsRdWrPerm, refNum);
		if (err != noErr)
			err = FSOpenFork(&ref, forkName.length, forkName.unicode, fsRdPerm, refNum);
		return err;
	}
	return FSOpenFork(&ref, forkName.length, forkName.unicode, permission, refNum);
}

OSErr FSpOpenDF(const FSSpec* spec, SInt8 permission, FSIORefNum* refNum)
{
	return openForkOfSpec(spec, false, permission, refNum);
}

OSErr FSpOpenRF(const FSSpec* spec, SInt8 permission, FSIORefNum* refNum)
{
	return openForkOfSpec(spec, true, permission, refNum);
}

// Reads *count bytes at the mark and sets *count to the number read; reaching the end first is eofErr
OSErr FSRead(FSIORefNum refNum, long* count, void* buffPtr)
{
	ByteCount actual = 0;

	if (!count || *count < 0)
		return paramErr;
	OSErr err = FSReadFork(refNum, fsAtMark, 0, (ByteCount) *count, buffPtr, &actual);
	*count = (long) actual;
	return err;
}

OSErr FSWrite(FSIORefNum refNum, long* count, const void* buffPtr)
{
	ByteCount actual = 0;

	if (!count || *count < 0)
		return paramErr;
	OSErr err = FSWriteFork(refNum, fsAtMark, 0, (ByteCount) *count, buffPtr, &actual);
	*count = (long) actual;
	return err;
}

OSErr GetEOF(FSIORefNum refNum, long* logEOF)
{
	SInt64 size;

	if (!logEOF)
		return paramErr;
	OSErr err = FSGetForkSize(refNum, &size);
	if (err == noErr)
		*logEOF = (long) size;
	return err;
}

OSErr SetEOF(FSIORefNum refNum, long logEOF)
{
	return FSSetForkSize(refNum, fsFromStart, logEOF);
}

OSErr GetFPos(FSIORefNum refNum, long* filePos)
{
	SInt64 position;

	if (!filePos)
		return paramErr;
	OSErr err = FSGetForkPosition(refNum, &position);
	if (err == noErr)
		*filePos = (long) position;
	return err;
}

OSErr FSClose(FSIORefNum refNum)
{
	return FSCloseFork(refNum);
}
#endif

// In the 64-bit CarbonCore as well, although the header of Apple hides it there
#include <stdint.h>
#include <CoreServices/FileManager.h>

#ifdef __cplusplus
extern "C"
#endif
OSErr FindFolder(
    FSVolumeRefNum volume,OSType folderType,
    Boolean createFolder,
    FSVolumeRefNum* foundVolume,SInt32* foundDirectory)
{
    if (!foundVolume || !foundDirectory)
        return paramErr;

    FSRef ref;

    OSStatus err=FSFindFolder(
        volume,folderType,createFolder,&ref);

    if (err!=noErr)
        return err>=-32768 && err<=32767
            ? (OSErr)err : ioErr;

    FSCatalogInfo info={0};

    err=FSGetCatalogInfo(
        &ref,
        kFSCatInfoVolume |
        kFSCatInfoNodeID |
        kFSCatInfoNodeFlags,
        &info,0,0,0);

    if (err!=noErr)
        return err>=-32768 && err<=32767
            ? (OSErr)err : ioErr;

    if (!(info.nodeFlags & kFSNodeIsDirectoryMask))
        return dirNFErr;

    *foundVolume=info.volume;

    // Preserve the legacy 32-bit catalog identifier.
    *foundDirectory=(SInt32)info.nodeID;

    return noErr;
}
