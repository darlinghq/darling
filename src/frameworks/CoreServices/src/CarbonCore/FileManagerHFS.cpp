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

// The HFS side of the File Manager: the parameter block calls and the calls with volume, directory ID and
// name arguments, and the FSRef calls that go with them. They sit on the FSRef, fork and FSSpec code of
// FileManager.cpp; an item is found by turning (volume, directory ID, name) into its path.
// Reference: Inside Macintosh: Files, and Files.h.

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/Aliases.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacRecordHeap.h>
#include "FileManagerInternal.h"
#include <CoreServices/FileManager.h>
#include <CoreFoundation/CoreFoundation.h>
#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
#include <set>
#include <string.h>
#include <strings.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/xattr.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>

static const char kFinderInfoName[] = "com.apple.FinderInfo";
static const char kResourceForkName[] = "com.apple.ResourceFork";
static const unsigned char kEmptyName[1] = { 0 };

// ---- Finding items ---------------------------------------------------------------------------------

static std::mutex g_hfsLock;
static std::string g_defaultDirectoryPath;                   // set by HSetVol; the working directory until then
static std::map<uint32_t, std::string> g_fileIDs;           // file IDs handed out, to find the files again

std::string hfsDefaultDirectory()
{
	std::lock_guard<std::mutex> lock(g_hfsLock);
	if (!g_defaultDirectoryPath.empty())
		return g_defaultDirectoryPath;
	char cwd[PATH_MAX];
	return getcwd(cwd, sizeof(cwd)) ? std::string(cwd) : std::string("/");
}

static std::string convertName(const char* bytes, size_t length, CFStringEncoding from, CFStringEncoding to, bool precompose)
{
	const std::string given(bytes, length);
	// ASCII is the same in both
	if (std::all_of(given.begin(), given.end(), [](char c) { return (unsigned char) c < 0x80; }))
		return given;

	CFStringRef string = CFStringCreateWithBytes(nullptr, (const UInt8*) bytes, (CFIndex) length, from, false);
	if (!string)
		return given;
	CFMutableStringRef copy = CFStringCreateMutableCopy(nullptr, 0, string);
	CFRelease(string);
	if (!copy)
		return given;
	// a name may be stored decomposed; Mac OS Roman has the composed characters only
	if (precompose)
		CFStringNormalize(copy, kCFStringNormalizationFormC);

	const CFRange all = CFRangeMake(0, CFStringGetLength(copy));
	CFIndex size = 0;
	std::string result = given;
	if (CFStringGetBytes(copy, all, to, 0, false, nullptr, 0, &size) == all.length)
	{
		result.resize((size_t) size);
		CFStringGetBytes(copy, all, to, 0, false, (UInt8*) &result[0], size, &size);
	}
	CFRelease(copy);
	return result;
}

bool isUTF8(const unsigned char* bytes, size_t length)
{
	if (length >= 3 && memcmp(bytes, "\xef\xbb\xbf", 3) == 0)
		return isUTF8(bytes + 3, length - 3);
	CFStringRef string = CFStringCreateWithBytes(nullptr, bytes, (CFIndex) length, kCFStringEncodingUTF8, false);
	if (!string)
		return false;
	std::string back(length, '\0');
	CFIndex size = 0;
	const CFIndex characters = CFStringGetLength(string);
	const bool same = CFStringGetBytes(string, CFRangeMake(0, characters), kCFStringEncodingUTF8, 0, false, (UInt8*) &back[0], (CFIndex) length, &size) == characters
		&& (size_t) size == length && memcmp(back.data(), bytes, length) == 0;
	CFRelease(string);
	return same;
}

std::string hfsNameToUTF8(const unsigned char* bytes, size_t length)
{
	// the bytes of a name that utf8ToHFSName could not convert are its UTF-8 still
	const std::string given((const char*) bytes, length);
	if (isUTF8(bytes, length) && utf8ToHFSName(given) == given)
		return given;
	return convertName(given.data(), given.size(), kCFStringEncodingMacRoman, kCFStringEncodingUTF8, false);
}

std::string utf8ToHFSName(const std::string& name)
{
	return convertName(name.data(), name.size(), kCFStringEncodingUTF8, kCFStringEncodingMacRoman, true);
}

static std::string pascalToString(ConstStr255Param name)
{
	return name ? hfsNameToUTF8(name + 1, name[0]) : std::string();
}

// The characters of a name that the two sides of the File Manager swap: the Carbon File Manager's name "a/b" is the BSD name
// "a:b" (the colon separates the names of an HFS path, so a name cannot have one, and the slash cannot be in a BSD name). A
// name that a call is given has the slash made a colon; a name that is given back has the colon made a slash.
std::string bsdNameOfHFSName(std::string name)
{
	std::replace(name.begin(), name.end(), '/', ':');
	return name;
}

std::string hfsNameOfBSDName(std::string name)
{
	std::replace(name.begin(), name.end(), ':', '/');
	return name;
}

static bool stringToPascal(const std::string& s0, StringPtr out)
{
	std::string s = s0;

	std::replace(s.begin(), s.end(), ':', '/');
	s = utf8ToHFSName(s);
	if (s.size() > 255)
		return false;
	out[0] = (unsigned char) s.size();
	memcpy(out + 1, s.data(), s.size());
	return true;
}

// QUIRK: the HFS calls that return a name into a Str31 buffer (the item name of PBGetCatInfo, PBHGetFInfo, PBGetFCBInfo, PBResolveFileIDRef;
// the volume name of PBHGetVInfo and PBHGetVol) never return more than 31 characters (27 for a volume's name), also for a volume that has longer names.
// A longer name is shortened to the limit as "<first characters>#<ID>", the item's catalog node ID (the directory ID of the volume's root, 2,
// for a volume) in upper-case hexadecimal without leading zeros, so that the names of items with a common beginning stay distinct. A name
// within the limit is returned as it is. Not documented in the headers. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): a
// 40-character file name came back as 28 characters and "#17" for the ID 0x17, names of 31 characters unchanged, 32 characters mangled, IDs
// with the digits A to F in upper case ("#1A"), the same form from PBGetCatInfo, PBHGetFInfo and PBGetFCBInfo, a 40-character volume name as 25
// characters and "#2"; no byte after the 32-byte buffer was written (vd-upstream/mac-probes/pb-verify/pbnames.c, pbnames.148.txt). The cut is
// made on a character boundary: the buffer holds Mac OS Roman, or the host's UTF-8 for a name that Mac OS Roman cannot spell.
// Test: tests/src/file_manager_long_names.c (quirk_long_names_are_shortened_with_the_id)
static const size_t kOldItemNameMax = 31;
static const size_t kOldVolumeNameMax = 27;

static bool stringToOldPascal(const std::string& s0, uint32_t id, size_t limit, StringPtr out)
{
	std::string s = s0;

	std::replace(s.begin(), s.end(), ':', '/');
	const std::string hfs = utf8ToHFSName(s);
	// a name that stays in UTF-8 is cut on a character boundary; in Mac OS Roman a byte is a character
	const bool utf8 = hfs == s;
	s = hfs;
	if (s.size() > limit)
	{
		char suffix[16];
		snprintf(suffix, sizeof(suffix), "#%X", (unsigned) id);
		size_t keep = limit - strlen(suffix);
		while (utf8 && keep > 0 && ((unsigned char) s[keep] & 0xC0) == 0x80)
			keep--;
		s = s.substr(0, keep) + suffix;
	}
	out[0] = (unsigned char) s.size();
	memcpy(out + 1, s.data(), s.size());
	return true;
}

static std::string normalizePath(std::string path)
{
	while (path.size() > 1 && path.back() == '/')
		path.pop_back();
	return path.empty() ? std::string("/") : path;
}

// The volume a volume reference number names in a call that has a directory ID: 0 and the positive numbers (which are the
// working directory numbers that the classic layer resolves before it calls) are the default volume, the volume of the default directory.
static OSErr volumeOfRefNum(SInt16 vRefNum, FSVolume& vol)
{
	if (vRefNum < kClassicFirstDrive)
		vRefNum = fsClassicVolumeOfDrive(vRefNum);  // the disk in a floppy drive
	// a drive with no disk has no volume (Inside Macintosh: Files, "Naming volumes")
	FSVolumeRefNum inDrive;
	if (g_fsClassicProgram && vRefNum > 0 && fsClassicFloppyDrive(vRefNum, &inDrive, nullptr) && !inDrive)
		return nsvErr;
	if (vRefNum >= 0)
		return fsVolumeForPath(hfsDefaultDirectory(), vol) ? (OSErr) noErr : (OSErr) nsvErr;
	return fsVolumeByRefNum(vRefNum, vol) ? (OSErr) noErr : (OSErr) nsvErr;
}

// The directory a (volume, directory ID) pair names. The root directory (fsRtDirID) is the root of the volume. A directory ID of 0
// names the default directory, but with the number of a volume other than the one the default directory is on it names that
// volume's root directory (on macOS 10.14.4 the same call lists the root of such a volume: vd-upstream/mac-probes/vols.c).
OSErr hfsBaseDirectory(SInt16 vRefNum, SInt32 dirID, std::string& path)
{
	FSVolume vol;
	if (vRefNum < kClassicFirstDrive)
		vRefNum = fsClassicVolumeOfDrive(vRefNum);
	if (dirID == 0)
	{
		path = hfsDefaultDirectory();
		if (vRefNum < 0)
		{
			FSVolume requested, current;
			if (!fsVolumeByRefNum(vRefNum, requested))
				return nsvErr;
			if (fsVolumeForPath(path, current) && current.vRefNum != requested.vRefNum)
				path = requested.mountPoint;
		}
		return noErr;
	}
	if (dirID == fsRtDirID)
	{
		OSErr err = volumeOfRefNum(vRefNum, vol);
		if (err != noErr)
			return err;
		path = vol.mountPoint;
		return noErr;
	}
	// QUIRK: a directory ID that names no directory gives fnfErr (as FSMakeFSSpec does), not dirNFErr.
	// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
	// vd-upstream/mac-probes/rl1202-filemgr-probe2.c.
	// Test: tests/src/file_manager_hfs.c (HSetVol, HGetFInfo, HDelete and HCreate with directory ID 0x7ffffff0)
	// (the volume only tells which of several directories with the ID is meant)
	const bool haveVolume = vRefNum < 0 && fsVolumeByRefNum(vRefNum, vol);
	if (!dirNodeIDToPath((uint32_t) dirID, path, haveVolume ? &vol : nullptr))
		return fnfErr;
	return noErr;
}

// The path of the item a (volume, directory ID, name) triple names. The name is a name in the directory,
// a partial path (starting with a colon) or a full path (starting with the name of the volume), in which
// the colon separates the names. A name starting with a slash is a path in the file system.
//
// QUIRK: the parent of a volume's root directory (ID fsRtParID, 1) has no items of its own: a name in it, with a colon or without,
// names the root directory of the volume the reference number names (the default volume for 0), whatever the name is, and no name
// at all fails with fnfErr (nsvErr when the volume number is 0). A name that starts with a volume's name and a colon is
// a full path, which names the volume it starts with whatever the volume reference number is. Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/vols.c and vols2.c (a mounted HFS+ disk image).
// Test: tests/src/file_manager_volumes.c
// A file that only exists as its AppleDouble sidecar "._name" (what an archive tool leaves of a file with a resource fork and no data
// fork) is a file with an empty data fork: every file has both forks and either may be empty (Inside Macintosh: Files), so the
// sidecar's resource fork has a file to belong to. This is a choice of Darling for the classic calls (a volume of macOS without native
// attributes keeps such a sidecar as a plain file of its own); it is tested in tests/src/file_manager_sidecar_only.c. Only a sidecar
// that starts with the AppleDouble magic number counts (RFC 1740). A lookup (FSMakeFSSpec, the catalog information, the Finder
// information, the fork sizes) reports such a file without writing anything; the data file is made when a program opens one of its
// forks (an FSRef names a file that is there).
static const uint32_t kADMagic = 0x00051607;

// Whether a file starts with the AppleDouble magic number (RFC 1740)
bool fsIsAppleDouble(const std::string& path)
{
	const int in = ::open(path.c_str(), O_RDONLY);
	if (in < 0)
		return false;
	unsigned char magic[4];
	const bool appleDouble = ::read(in, magic, sizeof(magic)) == (ssize_t) sizeof(magic) && magic[0] == 0x00 && magic[1] == 0x05
		&& magic[2] == 0x16 && magic[3] == 0x07;
	::close(in);
	return appleDouble;
}

bool fsSidecarOnly(const std::string& path, std::string* sidecarOut)
{
	struct stat st;
	if (::lstat(path.c_str(), &st) == 0 || errno != ENOENT)
		return false;
	const size_t slash = path.find_last_of('/');
	if (slash == std::string::npos || slash + 1 >= path.size() || path.compare(slash + 1, 2, "._") == 0)
		return false;
	const std::string sidecar = path.substr(0, slash + 1) + "._" + path.substr(slash + 1);
	const bool appleDouble = fsIsAppleDouble(sidecar);
	if (appleDouble && sidecarOut)
		*sidecarOut = sidecar;
	return appleDouble;
}

// The data of an entry of the sidecar (9 Finder Info, 2 resource fork); false when there is none
static bool sidecarEntry(const std::string& sidecar, uint32_t entryID, std::vector<uint8_t>& out)
{
	const int in = ::open(sidecar.c_str(), O_RDONLY);
	if (in < 0)
		return false;
	uint8_t head[26];
	bool found = false;
	if (::pread(in, head, sizeof(head), 0) == (ssize_t) sizeof(head))
	{
		const uint32_t count = ((uint32_t) head[24] << 8) | head[25];
		for (uint32_t i = 0; i < count && i < 32 && !found; i++)
		{
			uint8_t e[12];
			if (::pread(in, e, sizeof(e), 26 + 12 * i) != (ssize_t) sizeof(e))
				break;
			const uint32_t id = ((uint32_t) e[0] << 24) | (e[1] << 16) | (e[2] << 8) | e[3];
			const uint32_t off = ((uint32_t) e[4] << 24) | (e[5] << 16) | (e[6] << 8) | e[7];
			const uint32_t len = ((uint32_t) e[8] << 24) | (e[9] << 16) | (e[10] << 8) | e[11];
			if (id != entryID || len > (64u << 20))
				continue;
			out.assign(len, 0);
			found = len == 0 || ::pread(in, out.data(), len, off) == (ssize_t) len;
		}
	}
	::close(in);
	return found;
}

// stat of a path, or of the file that its sidecar stands for: an empty regular file with the sidecar's times
bool fsStatOrSidecar(const std::string& path, struct stat* st)
{
	std::string sidecar;
	if (::lstat(path.c_str(), st) == 0)
		return true;
	if (!fsSidecarOnly(path, &sidecar) || ::lstat(sidecar.c_str(), st) != 0)
		return false;
	st->st_mode = S_IFREG | (st->st_mode & 0777);
	st->st_size = 0;
	st->st_blocks = 0;
	st->st_nlink = 1;
	return true;
}

// getxattr of Finder information and of the resource fork, which a sidecar-only file has in its sidecar
ssize_t fsGetxattrOrSidecar(const std::string& named, const char* name, void* value, size_t size)
{
	const std::string& path = fsContentPath(named);
	ssize_t got = ::getxattr(path.c_str(), name, value, size, 0, 0);
	std::string sidecar;
	std::vector<uint8_t> data;
	if (got >= 0 || errno != ENOENT || !fsSidecarOnly(path, &sidecar))
		return got;
	const uint32_t id = strcmp(name, kFinderInfoName) == 0 ? 9 : strcmp(name, kResourceForkName) == 0 ? 2 : 0;
	if (id == 0 || !sidecarEntry(sidecar, id, data) || (id == 9 && data.size() < 32) || (id == 2 && data.empty()))
	{
		errno = ENOATTR;
		return -1;
	}
	if (id == 9)
		data.resize(32);
	if (size == 0)
		return (ssize_t) data.size();
	if (size < data.size())
	{
		errno = ERANGE;
		return -1;
	}
	memcpy(value, data.data(), data.size());
	return (ssize_t) data.size();
}

// Makes the empty data file of a sidecar-only file, when a program opens one of its forks. Returns true when it was made.
bool fsMakeFileOfSidecar(const std::string& path)
{
	if (!fsSidecarOnly(path, nullptr))
		return false;
	const int out = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (out < 0)
		return false;
	::close(out);
	return true;
}

// Whether a partial pathname (it starts with a colon) that comes with a volume reference number and directory ID 0 starts at the
// root directory of the volume. Inside Macintosh: Files (the definition of a partial pathname) has a volume reference number
// name the root directory as the start of one. macOS 10.14.4 starts it at the default directory when that is on the volume and
// answers fnfErr for a path that is only valid from the root (black-box observation, i386), so the root is used only when the
// first name of the path is missing from the default directory and present in the root: nothing that 10.14.4 finds changes.
// Test: tests/m68k-classic/vpath1
static bool startsAtVolumeRoot(SInt16 vRefNum, const std::string& base, const std::string& partial)
{
	const size_t next = partial.find(':', 1);
	const std::string first = partial.substr(1, next == std::string::npos ? std::string::npos : next - 1);
	FSVolume vol;
	struct stat st;
	if (first.empty() || volumeOfRefNum(vRefNum, vol) != noErr)
		return false;
	const std::string name = bsdNameOfHFSName(first);
	return !fsStatOrSidecar(normalizePath(base + "/" + name), &st) && fsStatOrSidecar(normalizePath(vol.mountPoint + "/" + name), &st);
}

static bool sameNameIgnoringCase(const char* a, const char* b)
{
	bool ascii = true;
	for (const char* c = a; *c && ascii; c++)
		ascii = (unsigned char) *c < 0x80;
	for (const char* c = b; *c && ascii; c++)
		ascii = (unsigned char) *c < 0x80;
	if (ascii)
		return strcasecmp(a, b) == 0;
	CFStringRef x = CFStringCreateWithCString(kCFAllocatorDefault, a, kCFStringEncodingUTF8);
	CFStringRef y = CFStringCreateWithCString(kCFAllocatorDefault, b, kCFStringEncodingUTF8);
	bool same = x && y && CFStringCompare(x, y, kCFCompareCaseInsensitive | kCFCompareNonliteral) == kCFCompareEqualTo;
	if (x)
		CFRelease(x);
	if (y)
		CFRelease(y);
	return same;
}

// The path of the item of a directory that an HFS name names. HFS compares names without regard to case, and keeps the case a
// name was created with (Inside Macintosh: Files, "File and Directory Names" in chapter 2): a name that is not in the directory
// as it is given names the entry of the directory that differs from it only in case, so "data" finds the directory "Data".
// A name that no entry has, in any case, gives the path of the name as it is given (a new item gets the case of its name).
// Test: tests/src/file_manager_hfs.c (names in another case)
std::string fsChildPath(const std::string& dir, const std::string& hfsName)
{
	const std::string bsd = bsdNameOfHFSName(hfsName);
	const std::string exact = normalizePath(dir + "/" + bsd);
	struct stat st;
	if (bsd.empty() || bsd == "." || bsd == ".." || fsStatOrSidecar(exact, &st))
		return exact;
	DIR* d = opendir(dir.empty() ? "/" : dir.c_str());
	if (d == nullptr)
		return exact;
	std::string found;
	while (struct dirent* e = readdir(d))
	{
		if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
			continue;
		if (sameNameIgnoringCase(e->d_name, bsd.c_str()))
		{
			found = e->d_name;
			break;
		}
	}
	closedir(d);
	return found.empty() ? exact : normalizePath(dir + "/" + found);
}

OSErr hfsPath(SInt16 vRefNum, SInt32 dirID, ConstStr255Param name, std::string& out)
{
	std::string base;
	std::string n = pascalToString(name);

	const bool fullPath = !n.empty() && n[0] != '/' && n[0] != ':' && n.find(':') != std::string::npos;
	if (dirID == fsRtParID && !fullPath && (n.empty() || n[0] != '/'))
	{
		FSVolume vol;
		if (n.empty())
		{
			if (vRefNum == 0)
				return nsvErr;
			return volumeOfRefNum(vRefNum, vol) == noErr ? (OSErr) fnfErr : (OSErr) nsvErr;
		}
		OSErr volumeErr = volumeOfRefNum(vRefNum, vol);
		if (volumeErr != noErr)
			return volumeErr;
		out = vol.mountPoint;
		return noErr;
	}
	// (the directory is not needed for a path that starts with a volume's name, or with a slash)
	OSErr err = (fullPath || (!n.empty() && n[0] == '/')) ? (OSErr) noErr : hfsBaseDirectory(vRefNum, dirID, base);
	if (n.empty())
	{
		if (err != noErr)
			return err;
		out = normalizePath(base);
		return noErr;
	}
	if (n[0] == '/')
	{
		out = normalizePath(n);
		return noErr;
	}
	if (n.find(':') == std::string::npos)
	{
		if (err != noErr)
			return err;
		out = fsChildPath(base, n);
		return noErr;
	}

	std::string current, root;
	size_t pos = 0;
	if (n[0] != ':')
	{
		// A full path: the volume comes first
		size_t colon = n.find(':');
		FSVolume vol;
		if (!fsVolumeByName(bsdNameOfHFSName(n.substr(0, colon)), vol))
			return nsvErr;
		current = root = vol.mountPoint;
		pos = colon;
	}
	else
	{
		if (err != noErr)
			return err;
		current = base;
		FSVolume vol;
		if (dirID == 0 && vRefNum < 0 && startsAtVolumeRoot(vRefNum, base, n))
		{
			if (volumeOfRefNum(vRefNum, vol) == noErr)
				current = base = vol.mountPoint;
		}
		if (fsVolumeForPath(base, vol))
			root = vol.mountPoint;
	}
	// pos is at a colon; the names after it are separated by colons, and a colon right after a colon goes up
	while (pos < n.size())
	{
		pos++; // past the colon
		size_t next = n.find(':', pos);
		std::string component = n.substr(pos, next == std::string::npos ? std::string::npos : next - pos);
		if (component.empty())
		{
			if (pos < n.size() || next != std::string::npos)
			{
				// "::" (parent directory), but not above the root of the volume
				if (current != root)
				{
					size_t slash = current.find_last_of('/');
					current = (slash == std::string::npos || slash == 0) ? std::string("/") : current.substr(0, slash);
				}
			}
		}
		else
			current = fsChildPath(current, component);
		if (next == std::string::npos)
			break;
		pos = next;
	}
	out = normalizePath(current);
	return noErr;
}

// QUIRK: the dates of a catalog information block are seconds since 1904 in local time (the zone's offset
// included), like GetDateTime. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2,
// time zone behind UTC), vd-upstream/mac-probes/rl1202-utc-probe.c.
// Test: tests/src/file_manager_hfs.c (ioFlMdDat of a new file against GetDateTime)
static uint32_t secondsFromUnix(time_t t)
{
	struct tm tmv;
	long offset = localtime_r(&t, &tmv) ? tmv.tm_gmtoff : 0;
	return (uint32_t) ((int64_t) t + UNIX_OFFSET + offset);
}

static time_t unixFromSeconds(uint32_t seconds)
{
	time_t guess = (time_t) ((int64_t) seconds - UNIX_OFFSET);
	struct tm tmv;
	long offset = localtime_r(&guess, &tmv) ? tmv.tm_gmtoff : 0;
	return (time_t) (guess - offset);
}

static OSErr osErrFromErrno(int e)
{
	return fsSpecError(e);
}

// ---- Helpers of both interfaces ---------------------------------------------------------------

// A file is locked when it has no write permission bit at all
static bool isLocked(const struct stat& st)
{
	return (st.st_mode & 0222) == 0;
}

static OSErr removeItem(const std::string& path)
{
	struct stat st;
	if (::lstat(path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	if (S_ISDIR(st.st_mode))
	{
		if (::rmdir(path.c_str()) != 0)
			return errno == ENOTEMPTY ? (OSErr) fBsyErr : osErrFromErrno(errno);
		return noErr;
	}
	if (isLocked(st))
		return fLckdErr;
	return ::unlink(path.c_str()) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

// Moves the item to the directory and, when a new name is given, renames it
static OSErr moveItem(const std::string& from, const std::string& destDir, const std::string& newName)
{
	struct stat st;
	if (::stat(destDir.c_str(), &st) != 0)
		return errno == ENOENT ? (OSErr) dirNFErr : osErrFromErrno(errno);
	if (!S_ISDIR(st.st_mode))
		return dirNFErr;
	std::string leaf = newName.empty() ? from.substr(from.find_last_of('/') + 1) : newName;
	std::string target = normalizePath(destDir + "/" + leaf);
	// A directory cannot go into itself
	if (target.compare(0, from.size() + 1, from + "/") == 0)
		return badMovErr;
	// QUIRK: moving an item into the directory it is in already succeeds and does nothing. Not documented.
	// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-filemgr-probe2.c.
	// Test: tests/src/file_manager_hfs.c (FSpCatMove into the same directory)
	if (target == from)
		return noErr;
	if (::lstat(target.c_str(), &st) == 0)
		return dupFNErr;
	return ::rename(from.c_str(), target.c_str()) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

// Copies the contents of one file over another: the data fork, and the resource fork and the Finder
// information as the extended attributes that hold them
static bool copyOverFile(const std::string& from, const std::string& to)
{
	int in = ::open(from.c_str(), O_RDONLY);
	if (in < 0)
		return false;
	int out = ::open(to.c_str(), O_WRONLY | O_TRUNC);
	if (out < 0)
	{
		::close(in);
		return false;
	}
	char buffer[65536];
	ssize_t n;
	bool ok = true;
	while ((n = ::read(in, buffer, sizeof(buffer))) > 0)
		if (::write(out, buffer, n) != n)
		{
			ok = false;
			break;
		}
	if (n < 0)
		ok = false;
	::close(in);
	::close(out);
	for (const char* attr : { kFinderInfoName, kResourceForkName })
	{
		ssize_t size = getxattr(from.c_str(), attr, nullptr, 0, 0, 0);
		if (size >= 0)
		{
			std::vector<char> data(size);
			if (size == 0 || getxattr(from.c_str(), attr, data.data(), size, 0, 0) == size)
				setxattr(to.c_str(), attr, data.data(), size, 0, 0);
		}
		else
			removexattr(to.c_str(), attr, 0);
	}
	return ok;
}

// Exchanges what two files hold. The two names stay where they are, with the same node (their FSRefs stay
// valid) and trade their contents.
static OSErr exchangeFiles(const std::string& a, const std::string& b)
{
	struct stat sa, sb;
	if (::lstat(a.c_str(), &sa) != 0 || ::lstat(b.c_str(), &sb) != 0)
		return fnfErr;
	if (S_ISDIR(sa.st_mode) || S_ISDIR(sb.st_mode))
		return notAFileErr;
	if (sa.st_dev != sb.st_dev)
		return diffVolErr;
	std::string tmp = a + ".exchange." + std::to_string((long) getpid());
	int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (fd < 0)
		return osErrFromErrno(errno);
	::close(fd);
	bool ok = copyOverFile(a, tmp) && copyOverFile(b, a) && copyOverFile(tmp, b);
	int saved = errno;
	::unlink(tmp.c_str());
	return ok ? (OSErr) noErr : osErrFromErrno(saved ? saved : EIO);
}

// The open access path with this reference number: a fork of the File Manager, or a resource file open in the
// Resource Manager.
static bool accessPathForRefNum(FSIORefNum refNum, ForkSnapshot* snapshot)
{
	if (forkSnapshotForRefNum(refNum, snapshot))
		return true;
	*snapshot = ForkSnapshot();
	int64_t forkLength;
	if (!_ResourceFileForRefNum(refNum, &snapshot->path, &snapshot->resourceFork, &snapshot->permissions, &forkLength))
		return false;
	struct stat st;
	if (forkLength >= 0)
		snapshot->logicalSize = forkLength;
	else if (::stat(snapshot->path.c_str(), &st) == 0)
		snapshot->logicalSize = st.st_size;
	return true;
}

// The volume flush that runs behind FlushVol. 0: none running; 1: one running; 2: one running and another wanted once it
// ends, so any number of requests while one runs cost at most one more flush.
static std::atomic<int> g_volumeFlushState(0);

static void startBackgroundVolumeFlush()
{
	int state = g_volumeFlushState.load();
	for (;;)
	{
		if (state == 2)
			return;
		if (state == 1)
		{
			if (g_volumeFlushState.compare_exchange_weak(state, 2))
				return;
		}
		else if (g_volumeFlushState.compare_exchange_weak(state, 1))
			break;
	}

	try
	{
		std::thread([] {
			for (;;)
			{
				// This thread is the one that waits for the volume's data; the error of a flush nobody waits for has no caller.
				::sync_volume_np("/", SYNC_VOLUME_WAIT);
				int running = 1;
				if (g_volumeFlushState.compare_exchange_strong(running, 0))
					return;
				g_volumeFlushState.store(1);
			}
		}).detach();
	}
	catch (...)
	{
		// No thread could be made: write the volume out here, which is what a waiting flush does.
		::sync_volume_np("/", SYNC_VOLUME_WAIT);
		g_volumeFlushState.store(0);
	}
}

// The FSVolumeRefNum-only form of FlushVol, with the same flush. Unlike FlushVol it takes no default volume: 0 is
// no volume (black-box observation, macOS 26.7.3: noErr for the startup volume, nsvErr for 0 and unknown numbers).
OSStatus FSFlushVolume(FSVolumeRefNum vRefNum)
{
	FSVolume volume;
	if (!fsVolumeByRefNum(vRefNum, volume))
		return nsvErr;
	// other volumes are read-only disk images; see FlushVol for why the startup volume's flush is not waited for
	if (volume.vRefNum == kBootVolumeRefNum)
		startBackgroundVolumeFlush();
	return noErr;
}

#if !__LP64__

// ---- Finder information and catalog information -------------------------------------------------

static void readFinderInfo(const std::string& path, uint8_t raw[32])
{
	memset(raw, 0, 32);
	fsGetxattrOrSidecar(path, kFinderInfoName, raw, 32);
}

static int16_t be16(const uint8_t* p) { return (int16_t) ((p[0] << 8) | p[1]); }
static int32_t be32(const uint8_t* p) { return (int32_t) (((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]); }
static void putBe16(uint8_t* p, int v) { p[0] = (uint8_t) (v >> 8); p[1] = (uint8_t) v; }
static void putBe32(uint8_t* p, int32_t v) { putBe16(p, v >> 16); putBe16(p + 2, v); }

static void decodeFInfo(const uint8_t* raw, FInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->fdType = be32(raw);
	info->fdCreator = be32(raw + 4);
	info->fdFlags = (UInt16) be16(raw + 8);
	info->fdLocation.v = be16(raw + 10);
	info->fdLocation.h = be16(raw + 12);
	info->fdFldr = be16(raw + 14);
}

static void encodeFInfo(const FInfo* info, uint8_t* raw)
{
	putBe32(raw, info->fdType);
	putBe32(raw + 4, info->fdCreator);
	putBe16(raw + 8, info->fdFlags);
	putBe16(raw + 10, info->fdLocation.v);
	putBe16(raw + 12, info->fdLocation.h);
	putBe16(raw + 14, info->fdFldr);
}

static void decodeDInfo(const uint8_t* raw, DInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->frRect.top = be16(raw);
	info->frRect.left = be16(raw + 2);
	info->frRect.bottom = be16(raw + 4);
	info->frRect.right = be16(raw + 6);
	info->frFlags = (UInt16) be16(raw + 8);
	info->frLocation.v = be16(raw + 10);
	info->frLocation.h = be16(raw + 12);
	info->frView = be16(raw + 14);
}

static void encodeDInfo(const DInfo* info, uint8_t* raw)
{
	putBe16(raw, info->frRect.top);
	putBe16(raw + 2, info->frRect.left);
	putBe16(raw + 4, info->frRect.bottom);
	putBe16(raw + 6, info->frRect.right);
	putBe16(raw + 8, info->frFlags);
	putBe16(raw + 10, info->frLocation.v);
	putBe16(raw + 12, info->frLocation.h);
	putBe16(raw + 14, info->frView);
}

static void decodeFXInfo(const uint8_t* raw, FXInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->fdIconID = be16(raw);
	info->fdScript = (SInt8) raw[8];
	info->fdXFlags = (SInt8) raw[9];
	info->fdComment = be16(raw + 10);
	info->fdPutAway = be32(raw + 12);
}

static void decodeDXInfo(const uint8_t* raw, DXInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->frScroll.v = be16(raw);
	info->frScroll.h = be16(raw + 2);
	info->frOpenChain = be32(raw + 4);
	info->frScript = (SInt8) raw[8];
	info->frXFlags = (SInt8) raw[9];
	info->frComment = be16(raw + 10);
	info->frPutAway = be32(raw + 12);
}

static SInt32 resourceForkSize(const std::string& path)
{
	ssize_t size = fsGetxattrOrSidecar(path, kResourceForkName, nullptr, 0);
	return size < 0 ? 0 : (SInt32) size;
}

static std::vector<std::string> directoryEntries(const std::string& dir)
{
	std::vector<std::string> names;
	DIR* d = opendir(dir.c_str());
	if (!d)
		return names;
	while (struct dirent* e = readdir(d))
	{
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		names.push_back(e->d_name);
	}
	closedir(d);
	// The AppleDouble sidecar "._name" of a file holds the resource fork and the Finder information of that file (RFC 1740),
	// which the classic calls show as parts of the file itself, so the sidecar is no item of the directory: the sidecar of an
	// existing item is left out, and one that is all there is of its file (fsSidecarOnly) is listed under the name of that
	// file. A file whose name starts with "._" and that is no AppleDouble file is an ordinary item.
	std::set<std::string> present(names.begin(), names.end());
	std::vector<std::string> items;
	for (const std::string& name : names)
	{
		if (name.size() > 2 && name.compare(0, 2, "._") == 0)
		{
			const std::string base = name.substr(2);
			if (present.count(base))
			{
				if (fsIsAppleDouble(dir + "/" + name))
					continue;
			}
			else if (fsSidecarOnly(dir + "/" + base, nullptr))
			{
				items.push_back(base);
				continue;
			}
		}
		items.push_back(name);
	}
	names.swap(items);
	// QUIRK: the items of a directory are indexed in the order of their node IDs (inode numbers), not by
	// name. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, one directory of
	// two items on APFS), vd-upstream/mac-probes/rl1202-filemgr-probe2.c.
	// Test: tests/src/file_manager_hfs.c (the two index calls return the two items in node ID order)
	std::vector<std::pair<ino_t, std::string>> byNode;
	for (const std::string& name : names)
	{
		struct stat st;
		byNode.push_back({fsStatOrSidecar(dir + "/" + name, &st) ? st.st_ino : 0, name});
	}
	std::sort(byNode.begin(), byNode.end());
	names.clear();
	for (auto& entry : byNode)
		names.push_back(entry.second);
	return names;
}

static void rememberFile(const std::string& path, const struct stat& st)
{
	if (S_ISDIR(st.st_mode))
		return;
	std::lock_guard<std::mutex> lock(g_hfsLock);
	g_fileIDs[(uint32_t) st.st_ino] = path;
}

// Fills a catalog information parameter block with what is known of an item. The name goes to ioNamePtr when
// that is not nil.
static OSErr fillCatInfo(const std::string& path, CInfoPBRec* pb)
{
	struct stat st;
	uint8_t finder[32];

	if (!fsStatOrSidecar(path, &st))
		return osErrFromErrno(errno);
	readFinderInfo(path, finder);

	uint32_t nodeID, parentID;
	nodeIDsForPath(path, st, &nodeID, &parentID);
	rememberFile(path, st);

	size_t slash = path.find_last_of('/');
	// the root directory of a volume has the volume's name
	FSVolume volume;
	const bool haveVolume = fsVolumeForPath(path, volume);
	std::string leaf = nodeID == (uint32_t) fsRtDirID && haveVolume ? volume.name : path.substr(slash + 1);
	if (pb->hFileInfo.ioNamePtr && !stringToOldPascal(leaf, nodeID, nodeID == (uint32_t) fsRtDirID && haveVolume ? kOldVolumeNameMax : kOldItemNameMax, pb->hFileInfo.ioNamePtr))
		return bdNamErr;
	pb->hFileInfo.ioVRefNum = haveVolume ? volume.vRefNum : kBootVolumeRefNum;

	const uint32_t created = secondsFromUnix(st.st_ctime);
	const uint32_t modified = secondsFromUnix(st.st_mtime);
	if (S_ISDIR(st.st_mode))
	{
		DirInfo* d = &pb->dirInfo;
		d->ioFlAttrib = 0x10;
		d->ioACUser = 0;
		decodeDInfo(finder, &d->ioDrUsrWds);
		d->ioDrDirID = (SInt32) nodeID;
		d->ioDrNmFls = (UInt16) std::min<size_t>(directoryEntries(path).size(), 0xFFFF);
		d->ioDrCrDat = created;
		d->ioDrMdDat = modified;
		d->ioDrBkDat = 0;
		decodeDXInfo(finder + 16, &d->ioDrFndrInfo);
		d->ioDrParID = (SInt32) parentID;
	}
	else
	{
		HFileInfo* f = &pb->hFileInfo;
		// QUIRK: a file of a read-only volume (a disk image) is not locked for being on it: the lock bit follows the
		// permission bits only on a volume that can be written to. Not documented. Evidence: black-box observation on macOS
		// 10.14.4 i386 (tier 2), vd-upstream/mac-probes/vols2.c (a file of a read-only HFS+ disk image has no attributes set).
		// Test: tests/src/file_manager_volumes.c
		f->ioFlAttrib = (isLocked(st) && !(haveVolume && volume.readOnly)) ? 0x01 : 0x00;
		f->ioACUser = 0;
		decodeFInfo(finder, &f->ioFlFndrInfo);
		f->ioDirID = (SInt32) nodeID;
		f->ioFlStBlk = 0;
		const std::string& content = fsContentPath(path);
		struct stat cst = st;
		if (&content != &path)
			::stat(content.c_str(), &cst);
		f->ioFlLgLen = (SInt32) cst.st_size;
		f->ioFlPyLen = (SInt32) (cst.st_blocks * 512);
		f->ioFlRStBlk = 0;
		f->ioFlRLgLen = resourceForkSize(content);
		f->ioFlRPyLen = (f->ioFlRLgLen + 4095) & ~4095;
		f->ioFlCrDat = created;
		f->ioFlMdDat = modified;
		f->ioFlBkDat = 0;
		decodeFXInfo(finder + 16, &f->ioFlXFndrInfo);
		f->ioFlParID = (SInt32) parentID;
		f->ioFlClpSiz = 0;
	}
	return noErr;
}

// The item a catalog information block asks about: by name (index 0), by index in the directory (index > 0) or,
// with a negative index, the directory itself that the directory ID names.
static OSErr catInfoPath(CInfoPBRec* pb, std::string& path, std::string* rootEntryName = nullptr)
{
	const SInt16 index = pb->hFileInfo.ioFDirIndex;
	const SInt32 dirID = pb->hFileInfo.ioDirID; // the same place in a directory block
	const SInt16 vRef = pb->hFileInfo.ioVRefNum;

	if (index > 0)
	{
		// The name is not an input then: the directory is the one the ID names
		std::string dir;
		OSErr err;
		if (dirID == fsRtParID)
		{
			// QUIRK: the items of the parent of the root directory, by index, are the names of the items of the root directory of the
			// volume (the volume number 0 is nsvErr), but the rest of the answer is the root directory's own information, not the item's.
			// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/vols.c (every index
			// answers directory ID 2, parent 1 and the root's item count, with the item's name).
			// Test: tests/src/file_manager_volumes.c
			FSVolume vol;
			if (vRef == 0)
				return nsvErr;
			if ((err = volumeOfRefNum(vRef, vol)) != noErr)
				return err;
			dir = vol.mountPoint;
		}
		else if ((err = hfsPath(vRef, dirID, nullptr, dir)) != noErr)
			return err;
		struct stat st;
		if (::stat(dir.c_str(), &st) != 0)
			return osErrFromErrno(errno);
		if (!S_ISDIR(st.st_mode))
			return dirNFErr;
		std::vector<std::string> names = directoryEntries(dir);
		if ((size_t) index > names.size())
			return fnfErr;
		if (dirID == fsRtParID && rootEntryName)
		{
			// the answer is the root directory's own information under the item's name (see the QUIRK above)
			*rootEntryName = names[index - 1];
			path = normalizePath(dir);
			return noErr;
		}
		path = normalizePath(dir + "/" + names[index - 1]);
		return noErr;
	}
	if (index < 0)
		return hfsPath(vRef, dirID, nullptr, path);
	return hfsPath(vRef, dirID, pb->hFileInfo.ioNamePtr, path);
}

// QUIRK: with ioFDirIndex 0 the call only reads the name that ioNamePtr points to (the item is the one the name and ioDirID specify) and leaves
// the buffer as it was; the name of the item is returned for any other index. Not documented as such: Files.h lists ioNamePtr as input and output.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): PBGetCatInfoSync of a file by a partial pathname with ioFDirIndex 0 left the
// buffer unchanged; confirmed with four names (a partial pathname, a name with a leading colon, a short name and a 31-character name), the name
// buffer of each unchanged byte for byte (vd-upstream/mac-probes/pb-verify/pbnames.c, pbnames.148.txt). A NULL ioNamePtr is accepted.
// Test: tests/src/file_manager_catinfo_name.c (quirk_catinfo_index_0_leaves_the_name)
OSErr PBGetCatInfoSync(CInfoPBPtr paramBlock)
{
	std::string path;
	if (!paramBlock)
		return paramErr;
	std::string rootEntryName;
	OSErr err = catInfoPath(paramBlock, path, &rootEntryName);
	StringPtr nameOut = paramBlock->hFileInfo.ioFDirIndex == 0 ? nullptr : paramBlock->hFileInfo.ioNamePtr;
	if (err == noErr)
	{
		StringPtr given = paramBlock->hFileInfo.ioNamePtr;
		paramBlock->hFileInfo.ioNamePtr = nameOut;
		err = fillCatInfo(path, paramBlock);
		paramBlock->hFileInfo.ioNamePtr = given;
	}
	if (err == noErr && !rootEntryName.empty() && nameOut && !stringToOldPascal(rootEntryName, fsRtDirID, kOldItemNameMax, nameOut))
		err = bdNamErr;
	return paramBlock->hFileInfo.ioResult = err;
}

// QUIRK: the old catalog search fails with paramErr on the volume, whatever the search bits, the match buffer
// and the volume reference (a volume number that does not exist included), and finds nothing. The volume has no
// catalog search (it is presented as an APFS one, whose volume parameters lack the bHasCatSearch bit); on an
// HFS+ volume macOS 10.14.4 finds the items whose names contain the search string, directories included, and
// answers eofErr when the search reaches the end of the volume. Evidence: black-box observation on macOS 10.14.4
// i386 (tier 2), vd-upstream/mac-probes/rl1205-host5/cs1.c (APFS volume and a scratch HFS+ disk image).
// Test: tests/src/file_manager_catalog_search.c
OSErr PBCatSearchSync(CSParamPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	paramBlock->ioActMatchCount = 0;
	return paramBlock->ioResult = paramErr;
}

OSErr PBCatSearchAsync(CSParamPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = PBCatSearchSync(paramBlock);
	if (paramBlock->ioCompletion)
		_MixedModeCallableProc((void (*)(void*)) paramBlock->ioCompletion)(paramBlock);
	return err;
}

static OSErr applyDates(const std::string& path, uint32_t modified)
{
	struct timeval tv[2];
	struct stat st;
	if (::stat(path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	tv[0].tv_sec = st.st_atime;
	tv[0].tv_usec = 0;
	tv[1].tv_sec = unixFromSeconds(modified);
	tv[1].tv_usec = 0;
	return ::utimes(path.c_str(), tv) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

static OSErr writeFinderInfo(const std::string& path, const uint8_t raw[32])
{
	return ::setxattr(fsContentPath(path).c_str(), kFinderInfoName, raw, 32, 0, 0) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

// The attributes an application can change through the catalog information block: the Finder information, the
// lock bit and the modification date
OSErr PBSetCatInfoSync(CInfoPBPtr paramBlock)
{
	std::string path;
	struct stat st;
	uint8_t raw[32];

	if (!paramBlock)
		return paramErr;
	OSErr err = catInfoPath(paramBlock, path);
	if (err == noErr && ::lstat(path.c_str(), &st) != 0)
		err = osErrFromErrno(errno);
	if (err != noErr)
		return paramBlock->hFileInfo.ioResult = err;

	readFinderInfo(path, raw);
	if (S_ISDIR(st.st_mode))
	{
		encodeDInfo(&paramBlock->dirInfo.ioDrUsrWds, raw);
		err = writeFinderInfo(path, raw);
		if (err == noErr)
			err = applyDates(path, paramBlock->dirInfo.ioDrMdDat);
	}
	else
	{
		encodeFInfo(&paramBlock->hFileInfo.ioFlFndrInfo, raw);
		err = writeFinderInfo(path, raw);
		if (err == noErr && paramBlock->hFileInfo.ioFlMdDat)
			err = applyDates(path, paramBlock->hFileInfo.ioFlMdDat);
		if (err == noErr)
		{
			bool lock = (paramBlock->hFileInfo.ioFlAttrib & 0x01) != 0;
			if (lock != isLocked(st))
				err = ::chmod(path.c_str(), lock ? (st.st_mode & ~0222) : (st.st_mode | 0200)) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
		}
	}
	return paramBlock->hFileInfo.ioResult = err;
}

// ---- Files and directories ----------------------------------------------------------------------

static OSErr openPathFork(const std::string& path, bool resourceFork, SInt8 permission, FSIORefNum* refNum)
{
	FSRef ref;
	HFSUniStr255 forkName;

	if (!refNum)
		return paramErr;
	*refNum = 0;
	fsMakeFileOfSidecar(path);
	OSStatus status = fsRefOfItem((const uint8_t*) path.c_str(), &ref, nullptr);
	if (status != noErr)
		return fnfErr;
	// QUIRK: opening a folder with the old File Manager open calls is fnfErr: a folder has no data fork and no resource fork. Not
	// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, FSpOpenDF and FSpOpenRF on a folder; FSOpenFork,
	// which is not this call, answers for a folder as before).
	// Test: test_quirk_open_folder_is_fnfErr in tests/src/file_manager_open_directory.c
	struct stat openStat;
	if (::stat(path.c_str(), &openStat) == 0 && S_ISDIR(openStat.st_mode))
		return fnfErr;
	if (resourceFork)
	{
		FSGetResourceForkName(&forkName);
	}
	else
		forkName.length = 0;
	if (permission == fsRdWrShPerm)
		permission = fsRdWrPerm;
	if (permission == fsCurPerm)
	{
		OSErr err = FSOpenFork(&ref, forkName.length, forkName.unicode, fsRdWrPerm, refNum);
		return err == noErr ? err : FSOpenFork(&ref, forkName.length, forkName.unicode, fsRdPerm, refNum);
	}
	return FSOpenFork(&ref, forkName.length, forkName.unicode, permission, refNum);
}

static OSErr hfsOpen(HParmBlkPtr pb, bool resourceFork, bool useDirID, bool deny)
{
	std::string path;
	SInt32 dirID = useDirID ? pb->fileParam.ioDirID : 0;
	OSErr err = hfsPath(pb->ioParam.ioVRefNum, dirID, pb->ioParam.ioNamePtr, path);
	// The deny modes (0x10 and 0x20 of the access mode) are not enforced against other openers
	SInt8 permission = deny ? (SInt8) (pb->accessParam.ioDenyModes & 7) : pb->ioParam.ioPermssn;
	if (err == noErr)
		err = openPathFork(path, resourceFork, permission, &pb->ioParam.ioRefNum);
	return pb->ioParam.ioResult = err;
}

OSErr PBHOpenSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsOpen(paramBlock, false, true, false) : (OSErr) paramErr; }
OSErr PBHOpenDFSync(HParmBlkPtr paramBlock) { return PBHOpenSync(paramBlock); }
OSErr PBHOpenRFSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsOpen(paramBlock, true, true, false) : (OSErr) paramErr; }
OSErr PBHOpenDenySync(HParmBlkPtr paramBlock) { return paramBlock ? hfsOpen(paramBlock, false, true, true) : (OSErr) paramErr; }
OSErr PBHOpenRFDenySync(HParmBlkPtr paramBlock) { return paramBlock ? hfsOpen(paramBlock, true, true, true) : (OSErr) paramErr; }

static OSErr hfsCreate(HFileParam* p, bool useDirID)
{
	std::string path;
	OSErr err = hfsPath(p->ioVRefNum, useDirID ? p->ioDirID : 0, p->ioNamePtr, path);
	if (err == noErr)
	{
		int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
		if (fd < 0)
			err = (errno == ENOENT) ? (OSErr) dirNFErr : osErrFromErrno(errno);
		else
			::close(fd);
	}
	return p->ioResult = err;
}

OSErr PBHCreateSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsCreate(&paramBlock->fileParam, true) : (OSErr) paramErr; }

static OSErr hfsDelete(HFileParam* p, bool useDirID)
{
	std::string path;
	OSErr err = hfsPath(p->ioVRefNum, useDirID ? p->ioDirID : 0, p->ioNamePtr, path);
	if (err == noErr)
		err = removeItem(path);
	return p->ioResult = err;
}

OSErr PBHDeleteSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsDelete(&paramBlock->fileParam, true) : (OSErr) paramErr; }

OSErr PBDirCreateSync(HParmBlkPtr paramBlock)
{
	std::string path;
	if (!paramBlock)
		return paramErr;
	HFileParam* p = &paramBlock->fileParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioDirID, p->ioNamePtr, path);
	if (err == noErr)
	{
		struct stat st;
		if (::mkdir(path.c_str(), 0777) != 0)
			err = (errno == ENOENT) ? (OSErr) dirNFErr : osErrFromErrno(errno);
		else if (::stat(path.c_str(), &st) == 0)
		{
			uint32_t nodeID, parentID;
			nodeIDsForPath(path, st, &nodeID, &parentID);
			p->ioDirID = (SInt32) nodeID;
		}
	}
	return p->ioResult = err;
}

static OSErr setLocked(const std::string& path, bool lock)
{
	struct stat st;
	if (::stat(path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	mode_t mode = lock ? (st.st_mode & ~0222) : (st.st_mode | 0200);
	return ::chmod(path.c_str(), mode) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

static OSErr hfsLock(HFileParam* p, bool useDirID, bool lock)
{
	std::string path;
	OSErr err = hfsPath(p->ioVRefNum, useDirID ? p->ioDirID : 0, p->ioNamePtr, path);
	if (err == noErr)
		err = setLocked(path, lock);
	return p->ioResult = err;
}

OSErr PBHSetFLockSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsLock(&paramBlock->fileParam, true, true) : (OSErr) paramErr; }
OSErr PBHRstFLockSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsLock(&paramBlock->fileParam, true, false) : (OSErr) paramErr; }

// The new name is in ioMisc
static OSErr hfsRename(HIOParam* p, SInt32 dirID)
{
	std::string path;
	OSErr err = hfsPath(p->ioVRefNum, dirID, p->ioNamePtr, path);
	if (err != noErr)
		return p->ioResult = err;
	std::string newName = pascalToString((ConstStr255Param) p->ioMisc);
	if (newName.empty() || newName.find_first_of(":/") != std::string::npos)
		return p->ioResult = bdNamErr;
	size_t slash = path.find_last_of('/');
	std::string target = (slash == 0 ? std::string() : path.substr(0, slash)) + "/" + newName;
	struct stat st;
	if (::lstat(target.c_str(), &st) == 0)
		return p->ioResult = dupFNErr;
	return p->ioResult = (::rename(path.c_str(), target.c_str()) == 0 ? (OSErr) noErr : osErrFromErrno(errno));
}

OSErr PBHRenameSync(HParmBlkPtr paramBlock) { return paramBlock ? hfsRename(&paramBlock->ioParam, paramBlock->fileParam.ioDirID) : (OSErr) paramErr; }

OSErr PBCatMoveSync(CMovePBPtr paramBlock)
{
	std::string from, destDir;
	if (!paramBlock)
		return paramErr;
	OSErr err = hfsPath(paramBlock->ioVRefNum, paramBlock->ioDirID, paramBlock->ioNamePtr, from);
	if (err == noErr)
		err = hfsPath(paramBlock->ioVRefNum, paramBlock->ioNewDirID, paramBlock->ioNewName, destDir);
	if (err == noErr)
		err = moveItem(from, destDir, std::string());
	return paramBlock->ioResult = err;
}

// The parameter block of PBHMoveRename and PBHCopyFile is the copy block: ioNewName names the destination
// directory (in ioNewDirID) and ioCopyName, when it is not nil, the name of the new item.
OSErr PBHMoveRenameSync(HParmBlkPtr paramBlock)
{
	std::string from, destDir;
	if (!paramBlock)
		return paramErr;
	CopyParam* p = &paramBlock->copyParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioDirID, p->ioNamePtr, from);
	if (err == noErr)
		err = hfsPath(p->ioDstVRefNum ? p->ioDstVRefNum : p->ioVRefNum, p->ioNewDirID, p->ioNewName, destDir);
	if (err == noErr)
		err = moveItem(from, destDir, pascalToString(p->ioCopyName));
	return p->ioResult = err;
}

static bool copyOneFile(const std::string& from, const std::string& to)
{
	int in = ::open(from.c_str(), O_RDONLY);
	if (in < 0)
		return false;
	struct stat st;
	::fstat(in, &st);
	int out = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL, st.st_mode & 07777);
	if (out < 0)
	{
		::close(in);
		return false;
	}
	char buffer[65536];
	ssize_t n;
	bool ok = true;
	while ((n = ::read(in, buffer, sizeof(buffer))) > 0)
		if (::write(out, buffer, n) != n)
		{
			ok = false;
			break;
		}
	if (n < 0)
		ok = false;
	::close(in);
	::close(out);
	// Both forks and the Finder information belong to the file
	for (const char* attr : { kFinderInfoName, kResourceForkName })
	{
		ssize_t size = getxattr(from.c_str(), attr, nullptr, 0, 0, 0);
		if (size > 0)
		{
			std::vector<char> data(size);
			if (getxattr(from.c_str(), attr, data.data(), size, 0, 0) == size)
				setxattr(to.c_str(), attr, data.data(), size, 0, 0);
		}
	}
	return ok;
}

// Copies a file; a directory cannot be copied by this call
OSErr PBHCopyFileSync(HParmBlkPtr paramBlock)
{
	std::string from, destDir;
	if (!paramBlock)
		return paramErr;
	CopyParam* p = &paramBlock->copyParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioDirID, p->ioNamePtr, from);
	if (err == noErr)
		err = hfsPath(p->ioDstVRefNum ? p->ioDstVRefNum : p->ioVRefNum, p->ioNewDirID, p->ioNewName, destDir);
	struct stat st;
	if (err == noErr && ::stat(from.c_str(), &st) != 0)
		err = osErrFromErrno(errno);
	if (err == noErr && S_ISDIR(st.st_mode))
		err = notAFileErr;
	if (err == noErr)
	{
		std::string name = pascalToString(p->ioCopyName);
		if (name.empty())
			name = from.substr(from.find_last_of('/') + 1);
		std::string target = normalizePath(destDir + "/" + name);
		if (::lstat(target.c_str(), &st) == 0)
			err = dupFNErr;
		else if (!copyOneFile(from, target))
			err = osErrFromErrno(errno ? errno : EIO);
	}
	return p->ioResult = err;
}

OSErr PBExchangeFilesSync(HParmBlkPtr paramBlock)
{
	std::string a, b;
	if (!paramBlock)
		return paramErr;
	FIDParam* p = &paramBlock->fidParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioSrcDirID, p->ioNamePtr, a);
	if (err == noErr)
		err = hfsPath(p->ioVRefNum, p->ioDestDirID, p->ioDestNamePtr, b);
	if (err == noErr)
		err = exchangeFiles(a, b);
	return p->ioResult = err;
}

// Finder information of a file: by name, by index among the files of the directory, or (the directory ID
// of the H calls aside) in the default directory.
static OSErr fileInfoCall(HFileParam* p, bool useDirID, bool set)
{
	CInfoPBRec info;
	std::string path;

	memset(&info, 0, sizeof(info));
	info.hFileInfo.ioNamePtr = p->ioNamePtr;
	info.hFileInfo.ioVRefNum = p->ioVRefNum;
	info.hFileInfo.ioDirID = useDirID ? p->ioDirID : 0;
	info.hFileInfo.ioFDirIndex = 0;

	OSErr err;
	if (p->ioFDirIndex > 0)
	{
		// The index counts the files only
		std::string dir;
		err = hfsPath(p->ioVRefNum, info.hFileInfo.ioDirID, nullptr, dir);
		if (err == noErr)
		{
			int seen = 0;
			err = fnfErr;
			for (const std::string& name : directoryEntries(dir))
			{
				struct stat st;
				std::string candidate = normalizePath(dir + "/" + name);
				if (!fsStatOrSidecar(candidate, &st) || S_ISDIR(st.st_mode))
					continue;
				if (++seen == p->ioFDirIndex)
				{
					path = candidate;
					err = noErr;
					break;
				}
			}
		}
	}
	else
		err = hfsPath(p->ioVRefNum, info.hFileInfo.ioDirID, p->ioNamePtr, path);
	if (err != noErr)
		return p->ioResult = err;

	struct stat st;
	if (::stat(path.c_str(), &st) != 0 && !fsStatOrSidecar(path, &st))
		return p->ioResult = osErrFromErrno(errno);
	// QUIRK: the Finder information calls (PBHGetFInfo, HGetFInfo and the others that go through here) answer fnfErr for a
	// directory, not notAFileErr. The documented result for these calls is fnfErr (file not found) and there is none for
	// a directory, so a directory is a name with no file. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
	// vd-upstream/mac-probes/pp598c/nav_filter_folders.c (PBHGetFInfoSync and FSpGetFInfo of an existing folder both
	// answered -43). Test: tests/src/file_manager_finfo_folder.c (quirk_finfo_of_a_folder_is_fnfErr)
	if (S_ISDIR(st.st_mode))
		return p->ioResult = fnfErr;

	if (set)
	{
		uint8_t raw[32];
		readFinderInfo(path, raw);
		encodeFInfo(&p->ioFlFndrInfo, raw);
		err = writeFinderInfo(path, raw);
		if (err == noErr && p->ioFlMdDat)
			err = applyDates(path, p->ioFlMdDat);
		return p->ioResult = err;
	}
	info.hFileInfo.ioNamePtr = p->ioFDirIndex > 0 ? p->ioNamePtr : nullptr;
	err = fillCatInfo(path, &info);
	if (err == noErr)
	{
		p->ioFRefNum = 0;
		p->ioFlAttrib = info.hFileInfo.ioFlAttrib;
		p->ioFlFndrInfo = info.hFileInfo.ioFlFndrInfo;
		p->ioDirID = info.hFileInfo.ioDirID;
		p->ioFlStBlk = 0;
		p->ioFlLgLen = info.hFileInfo.ioFlLgLen;
		p->ioFlPyLen = info.hFileInfo.ioFlPyLen;
		p->ioFlRStBlk = 0;
		p->ioFlRLgLen = info.hFileInfo.ioFlRLgLen;
		p->ioFlRPyLen = info.hFileInfo.ioFlRPyLen;
		p->ioFlCrDat = info.hFileInfo.ioFlCrDat;
		p->ioFlMdDat = info.hFileInfo.ioFlMdDat;
	}
	return p->ioResult = err;
}

OSErr PBHGetFInfoSync(HParmBlkPtr paramBlock) { return paramBlock ? fileInfoCall(&paramBlock->fileParam, true, false) : (OSErr) paramErr; }
OSErr PBHSetFInfoSync(HParmBlkPtr paramBlock) { return paramBlock ? fileInfoCall(&paramBlock->fileParam, true, true) : (OSErr) paramErr; }

// ---- The calls with the arguments spelled out ----------------------------------------------------

OSErr HOpen(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioNamePtr = (StringPtr) fileName;
	pb.ioParam.ioVRefNum = vRefNum;
	pb.ioParam.ioPermssn = permission;
	pb.fileParam.ioDirID = dirID;
	OSErr err = PBHOpenSync(&pb);
	if (refNum)
		*refNum = err == noErr ? pb.ioParam.ioRefNum : 0;
	return err;
}

OSErr HOpenDF(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum)
{
	return HOpen(vRefNum, dirID, fileName, permission, refNum);
}

OSErr HOpenRF(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioNamePtr = (StringPtr) fileName;
	pb.ioParam.ioVRefNum = vRefNum;
	pb.ioParam.ioPermssn = permission;
	pb.fileParam.ioDirID = dirID;
	OSErr err = PBHOpenRFSync(&pb);
	if (refNum)
		*refNum = err == noErr ? pb.ioParam.ioRefNum : 0;
	return err;
}

static OSErr plainHCall(OSErr (*call)(HParmBlkPtr), FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = (StringPtr) fileName;
	pb.fileParam.ioVRefNum = vRefNum;
	pb.fileParam.ioDirID = dirID;
	return call(&pb);
}

OSErr HCreate(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, OSType creator, OSType fileType)
{
	OSErr err = plainHCall(PBHCreateSync, vRefNum, dirID, fileName);
	if (err != noErr)
		return err;
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = (StringPtr) fileName;
	pb.fileParam.ioVRefNum = vRefNum;
	pb.fileParam.ioDirID = dirID;
	pb.fileParam.ioFlFndrInfo.fdType = fileType;
	pb.fileParam.ioFlFndrInfo.fdCreator = creator;
	return PBHSetFInfoSync(&pb);
}

OSErr DirCreate(FSVolumeRefNum vRefNum, SInt32 parentDirID, ConstStr255Param directoryName, SInt32* createdDirID)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = (StringPtr) directoryName;
	pb.fileParam.ioVRefNum = vRefNum;
	pb.fileParam.ioDirID = parentDirID;
	OSErr err = PBDirCreateSync(&pb);
	if (createdDirID)
		*createdDirID = err == noErr ? pb.fileParam.ioDirID : 0;
	return err;
}

OSErr HDelete(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName) { return plainHCall(PBHDeleteSync, vRefNum, dirID, fileName); }
OSErr HSetFLock(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName) { return plainHCall(PBHSetFLockSync, vRefNum, dirID, fileName); }
OSErr HRstFLock(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName) { return plainHCall(PBHRstFLockSync, vRefNum, dirID, fileName); }

OSErr HGetFInfo(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, FInfo* fndrInfo)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = (StringPtr) fileName;
	pb.fileParam.ioVRefNum = vRefNum;
	pb.fileParam.ioDirID = dirID;
	pb.fileParam.ioFDirIndex = 0;
	OSErr err = PBHGetFInfoSync(&pb);
	if (err == noErr && fndrInfo)
		*fndrInfo = pb.fileParam.ioFlFndrInfo;
	return err;
}

OSErr HSetFInfo(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, const FInfo* fndrInfo)
{
	if (!fndrInfo)
		return paramErr;
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.fileParam.ioNamePtr = (StringPtr) fileName;
	pb.fileParam.ioVRefNum = vRefNum;
	pb.fileParam.ioDirID = dirID;
	pb.fileParam.ioFlFndrInfo = *fndrInfo;
	return PBHSetFInfoSync(&pb);
}

OSErr HRename(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param oldName, ConstStr255Param newName)
{
	HParamBlockRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioParam.ioNamePtr = (StringPtr) oldName;
	pb.ioParam.ioVRefNum = vRefNum;
	pb.ioParam.ioMisc = (Ptr) newName;
	pb.fileParam.ioDirID = dirID;
	return PBHRenameSync(&pb);
}

OSErr CatMove(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param oldName, SInt32 newDirID, ConstStr255Param newName)
{
	CMovePBRec pb;
	memset(&pb, 0, sizeof(pb));
	pb.ioNamePtr = (StringPtr) oldName;
	pb.ioVRefNum = vRefNum;
	pb.ioDirID = dirID;
	pb.ioNewDirID = newDirID;
	pb.ioNewName = (StringPtr) newName;
	return PBCatMoveSync(&pb);
}

// ---- The FSSpec calls that go with them ------------------------------------------------------------

OSErr FSpDirCreate(const FSSpec* spec, ScriptCode scriptTag, SInt32* createdDirID)
{
	return DirCreate(spec->vRefNum, spec->parID, spec->name, createdDirID);
}

OSErr FSpSetFLock(const FSSpec* spec) { return HSetFLock(spec->vRefNum, spec->parID, spec->name); }
OSErr FSpRstFLock(const FSSpec* spec) { return HRstFLock(spec->vRefNum, spec->parID, spec->name); }
OSErr FSpRename(const FSSpec* spec, ConstStr255Param newName) { return HRename(spec->vRefNum, spec->parID, spec->name, newName); }

// The destination is the specification of a directory
OSErr FSpCatMove(const FSSpec* source, const FSSpec* dest)
{
	std::string destDir;
	if (!fsSpecPath(dest, destDir))
		return dirNFErr;
	struct stat st;
	uint32_t nodeID, parentID;
	if (::stat(destDir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
		return dirNFErr;
	nodeIDsForPath(destDir, st, &nodeID, &parentID);
	return CatMove(source->vRefNum, source->parID, source->name, (SInt32) nodeID, (ConstStr255Param) kEmptyName);
}

OSErr FSpExchangeFiles(const FSSpec* source, const FSSpec* dest)
{
	std::string a, b;
	if (!fsSpecPath(source, a) || !fsSpecPath(dest, b))
		return fnfErr;
	return exchangeFiles(a, b);
}

// ---- Volumes and the default directory -------------------------------------------------------------------

// The volume a call names by a volume name or a volume reference number. A name with a colon is a path whose first
// component is the volume's name (a colon at the start makes it a partial path, which is on the default volume), and a name
// without one counts when it is the name of a volume. Without a name, the number decides: 0 is the default volume, the
// volume of the default directory (as are the positive numbers, the working directories that the classic layer has resolved by now).
static bool findVolume(SInt16 vRefNum, ConstStr255Param name, FSVolume& vol)
{
	if (name && name[0])
	{
		const std::string n = pascalToString(name);
		const size_t colon = n.find(':');
		if (colon == std::string::npos)
			return fsVolumeByName(bsdNameOfHFSName(n), vol);
		if (colon > 0)
			return fsVolumeByName(bsdNameOfHFSName(n.substr(0, colon)), vol);
	}
	return volumeOfRefNum(vRefNum, vol) == noErr;
}

static uint32_t directoryNodeID(const std::string& path)
{
	struct stat st;
	uint32_t nodeID = fsRtDirID, parentID;
	if (::stat(path.c_str(), &st) == 0)
		nodeIDsForPath(path, st, &nodeID, &parentID);
	return nodeID;
}

// The default volume and directory: the directory HSetVol made the default and the volume it is on
OSErr HGetVol(StringPtr volName, FSVolumeRefNum* vRefNum, SInt32* dirID)
{
	const std::string directory = hfsDefaultDirectory();
	FSVolume vol;
	const bool haveVolume = fsVolumeForPath(directory, vol);
	if (volName)
		stringToPascal(haveVolume ? vol.name : std::string(kBootVolumeName), volName);
	if (vRefNum)
		*vRefNum = haveVolume ? vol.vRefNum : kBootVolumeRefNum;
	if (dirID)
		*dirID = (SInt32) directoryNodeID(directory);
	return noErr;
}

OSErr HSetVol(ConstStr63Param volName, FSVolumeRefNum vRefNum, SInt32 dirID)
{
	std::string path;
	struct stat st;

	OSErr err = hfsPath(vRefNum, dirID, volName, path);
	if (err != noErr)
		return err;
	if (::stat(path.c_str(), &st) != 0)
		return errno == ENOENT ? (OSErr) dirNFErr : osErrFromErrno(errno);
	if (!S_ISDIR(st.st_mode))
		return dirNFErr;
	std::lock_guard<std::mutex> lock(g_hfsLock);
	g_defaultDirectoryPath = path;
	return noErr;
}



OSErr FlushVol(ConstStr63Param volName, FSVolumeRefNum vRefNum)
{
	FSVolume vol;
	if (!findVolume(vRefNum, volName, vol))
		return nsvErr;
	// A volume other than the startup volume is a disk image, which is read-only: nothing is written out for it.
	if (vol.vRefNum != kBootVolumeRefNum)
		return noErr;
	// QUIRK: FlushVol returns before the volume's data is on disk; the flush runs on a background thread, one at a time
	// with at most one more queued. The volume is the host file system holding the prefix, which the kernel writes back
	// on its own, and a waiting flush makes every save wait for all other writes of the host (a save of about a second
	// took tens of seconds on a busy host). Given up: durability for the few seconds after a save if the host crashes.
	// Evidence: the maintainer's decision, plus timings of a classic program's Save As on a busy host. Per-file flushes
	// (FSFlushFork, PBFlushFile) still wait for fsync. Test: tests/src/carboncore_flush_vol_async.c
	startBackgroundVolumeFlush();
	return noErr;
}

OSErr PBFlushVolSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = FlushVol(paramBlock->ioParam.ioNamePtr, paramBlock->ioParam.ioVRefNum);
}



OSErr PBHGetVolSync(WDPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	paramBlock->ioWDProcID = 0;
	paramBlock->ioWDVRefNum = fsVolumeRefNumForPath(hfsDefaultDirectory());
	return paramBlock->ioResult = HGetVol(paramBlock->ioNamePtr, &paramBlock->ioVRefNum, &paramBlock->ioWDDirID);
}

OSErr PBHSetVolSync(WDPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = HSetVol(paramBlock->ioNamePtr, paramBlock->ioVRefNum, paramBlock->ioWDDirID);
}




// Volume information in the three block layouts. The allocation block figures of the 16 bit fields are
// scaled so that the volume fits in them, as the 16 bit counts of the original interface require.
static OSErr volumeInfo(SInt16 vRefNum, SInt16 index, StringPtr name, FSVolumeInfo* info, FSVolumeRefNum* actual)
{
	FSVolume vol;
	if (index > 0)
	{
		// The index counts the volumes; the volume reference number and the name are no input then
		std::vector<FSVolume> all;
		if (!fsVolumeList(all) || (size_t) index > all.size())
			return nsvErr;
		vol = all[index - 1];
	}
	else if (index < 0)
	{
		// By name. QUIRK: when the name is not that of a volume but a name that could be a partial pathname (no colon), the volume
		// reference number decides (0 is the default volume), also when it is 0, and also when the name is that of a volume: the
		// bare name of a volume is not looked for, as on the Mac. The name of a program's own folder reaches the call this way. A path that starts with a volume's name and a colon names that volume. Evidence: black-box observation on macOS 10.14.4
		// i386 (tier 2), vd-upstream/mac-probes/vols2.c: a name without a colon is not looked for, whatever the number is (a volume's own name or an unknown
		// one with number 0 answers the default volume); the 64-bit File Manager has no such call.
		// Test: file_manager_hfs (the PBHGetVInfoSync checks), file_manager_volumes
		const bool partialName = name && name[0] && pascalToString(name).find(':') == std::string::npos;
		// (only a name with a colon is looked for as a volume)
		const bool named = name && name[0] && !partialName && findVolume(vRefNum, name, vol);
		if (!named)
		{
			if (!partialName || volumeOfRefNum(vRefNum, vol) != noErr)
				return nsvErr;
		}
	}
	else if (volumeOfRefNum(vRefNum, vol) != noErr)
		return nsvErr;

	OSErr err = FSGetVolumeInfo(vol.vRefNum, 0, actual, kFSVolInfoGettableInfo, info, nullptr, nullptr);
	if (err == noErr && name)
		stringToOldPascal(vol.name, fsRtDirID, kOldVolumeNameMax, name);
	return err;
}

static void fillAllocationBlocks(const FSVolumeInfo& info, UInt16* numBlocks, UInt32* blockSize, UInt16* freeBlocks)
{
	// the smallest multiple of 512 bytes with which the volume's blocks fit in 16 bits: more than the volume's size over 65536
	uint64_t blockBytes = ((info.totalBytes / 0x10000 + 1 + 511) / 512) * 512;
	if (blockBytes < 512)
		blockBytes = 512;
	*blockSize = (UInt32) blockBytes;
	// QUIRK: the volume is reported as at most 2 GB: the number of blocks and the number of free blocks are cut so that each times the
	// block size stays below 2^31, which a program that multiplies them in a signed long (the old calls' own arithmetic) needs. The
	// block size is the one for 16-bit block counts all the same, so a volume of 270 GB has 512 blocks of about 4 MB, all of them free
	// when 2 GB are. Not documented beyond the 2 GB limit of the old calls. Evidence: black-box observation on macOS 10.14.4 i386
	// (tier 2), vd-upstream/mac-probes/vols.c and vols2.c (a 274 GB volume: 512 blocks of 4191232 bytes, 512 free).
	// Test: tests/src/file_manager_volumes.c (file_manager_quirk_volume_size_below_2gb)
	uint64_t limit = 0x7FFFFFFFull / blockBytes;
	*numBlocks = (UInt16) std::min<uint64_t>(std::min<uint64_t>(info.totalBytes / blockBytes, 0xFFFF), limit);
	*freeBlocks = (UInt16) std::min<uint64_t>(std::min<uint64_t>(info.freeBytes / blockBytes, 0xFFFF), limit);
}

static uint32_t utcToHfsSeconds(const UTCDateTime& t)
{
	return t.lowSeconds;
}

OSErr PBHGetVInfoSync(HParmBlkPtr paramBlock)
{
	FSVolumeInfo info;
	if (!paramBlock)
		return paramErr;
	HVolumeParam* p = &paramBlock->volumeParam;
	FSVolumeRefNum actualVolume = kBootVolumeRefNum;
	// A positive number names a drive (Inside Macintosh: Files, "Naming volumes")
	SInt16 vRefNum = fsClassicVolumeOfDrive(p->ioVRefNum);
	OSErr err = volumeInfo(vRefNum, p->ioVolIndex, p->ioNamePtr, &info, &actualVolume);
	if (err == noErr)
	{
		p->ioVRefNum = actualVolume;
		p->ioVCrDate = utcToHfsSeconds(info.createDate);
		p->ioVLsMod = utcToHfsSeconds(info.modifyDate);
		p->ioVAtrb = (SInt16) (info.flags & 0xE0F0);
		// QUIRK: the number of files in the root directory (ioVNmFls) is 0 for every volume, however many files it has (the files of the whole
		// volume are in ioVFilCnt). Documented as the number of files in the root directory. Evidence: black-box observation on macOS 10.14.4
		// i386 (tier 2), vd-upstream/mac-probes/vols.c: 0 on volumes of 4 and of 39703 files, vinfo-written-ranges.c and vinfo_vals.
		// Test: tests/src/file_manager_volumes.c (nmfls)
		p->ioVNmFls = 0;
		p->ioVBitMap = 0;
		p->ioAllocPtr = 0;
		fillAllocationBlocks(info, &p->ioVNmAlBlks, &p->ioVAlBlkSiz, &p->ioVFrBlk);
		p->ioVClpSiz = info.dataClumpSize;
		p->ioAlBlSt = 0;
		p->ioVNxtCNID = info.nextCatalogID;
		// QUIRK: the signature of the volume parameter blocks is 0x4244 ('BD') for every volume, that of an HFS+ volume too (whose
		// FSGetVolumeInfo signature is 0x482b). Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
		// vd-upstream/mac-probes/vols.c (a mounted HFS+ disk image).
		// Test: tests/src/file_manager_volumes.c
		p->ioVSigWord = 0x4244;
		p->ioVDrvInfo = (SInt16) info.driveNumber;
		p->ioVDRefNum = info.driverRefNum;
		p->ioVFSID = (SInt16) info.filesystemID;
		p->ioVBkUp = utcToHfsSeconds(info.backupDate);
		p->ioVSeqNum = 0;
		p->ioVWrCnt = 0;
		p->ioVFilCnt = info.fileCount;
		p->ioVDirCnt = info.folderCount;
		memcpy(p->ioVFndrInfo, info.finderInfo, sizeof(p->ioVFndrInfo));
	}
	return p->ioResult = err;
}

OSErr PBXGetVolInfoSync(XVolumeParamPtr paramBlock)
{
	FSVolumeInfo info;
	if (!paramBlock)
		return paramErr;
	FSVolumeRefNum actualVolume = kBootVolumeRefNum;
	OSErr err = volumeInfo(paramBlock->ioVRefNum, paramBlock->ioVolIndex, paramBlock->ioNamePtr, &info, &actualVolume);
	if (err == noErr)
	{
		HParamBlockRec h;
		memset(&h, 0, sizeof(h));
		h.volumeParam.ioNamePtr = paramBlock->ioNamePtr;
		h.volumeParam.ioVRefNum = paramBlock->ioVRefNum;
		h.volumeParam.ioVolIndex = paramBlock->ioVolIndex;
		err = PBHGetVInfoSync(&h);
		if (err == noErr)
		{
			// The two layouts agree up to the Finder information
			paramBlock->ioVRefNum = h.volumeParam.ioVRefNum;
			paramBlock->ioVCrDate = h.volumeParam.ioVCrDate;
			paramBlock->ioVLsMod = h.volumeParam.ioVLsMod;
			paramBlock->ioVAtrb = h.volumeParam.ioVAtrb;
			paramBlock->ioVNmFls = h.volumeParam.ioVNmFls;
			paramBlock->ioVBitMap = 0;
			paramBlock->ioAllocPtr = 0;
			paramBlock->ioVNmAlBlks = h.volumeParam.ioVNmAlBlks;
			paramBlock->ioVAlBlkSiz = h.volumeParam.ioVAlBlkSiz;
			paramBlock->ioVClpSiz = h.volumeParam.ioVClpSiz;
			paramBlock->ioAlBlSt = 0;
			paramBlock->ioVNxtCNID = h.volumeParam.ioVNxtCNID;
			paramBlock->ioVFrBlk = h.volumeParam.ioVFrBlk;
			paramBlock->ioVSigWord = h.volumeParam.ioVSigWord;
			paramBlock->ioVDrvInfo = h.volumeParam.ioVDrvInfo;
			paramBlock->ioVDRefNum = (SInt16) h.volumeParam.ioVDRefNum;
			paramBlock->ioVFSID = h.volumeParam.ioVFSID;
			paramBlock->ioVBkUp = h.volumeParam.ioVBkUp;
			paramBlock->ioVSeqNum = 0;
			paramBlock->ioVWrCnt = 0;
			paramBlock->ioVFilCnt = h.volumeParam.ioVFilCnt;
			paramBlock->ioVDirCnt = h.volumeParam.ioVDirCnt;
			memcpy(paramBlock->ioVFndrInfo, h.volumeParam.ioVFndrInfo, sizeof(paramBlock->ioVFndrInfo));
			paramBlock->ioVTotalBytes = info.totalBytes;
			paramBlock->ioVFreeBytes = info.freeBytes;
		}
	}
	return paramBlock->ioResult = err;
}

// QUIRK: PBGetVInfoSync (the call without the H) answers paramErr for every volume, by number, by name and by index, and writes
// nothing into the parameter block or the name buffer, where PBHGetVInfoSync answers. Not documented (Files.h lists the call).
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/pp17b/vinfo17.c; a classic program's call is
// answered by the classic layer, which uses PBHGetVInfoSync (Classic/classic_files.c).
// Test: tests/src/file_manager_volumes.c (file_manager_quirk_pbgetvinfo_param_err)
OSErr PBGetVInfoSync(ParmBlkPtr paramBlock)
{
	(void) paramBlock;
	return paramErr;
}

// The startup volume cannot be taken away while the system runs from it; another volume is unmounted and its disk is ejected
// (FSEjectVolumeSync, which is what NSWorkspace does too)
OSErr PBUnmountVol(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	FSVolume vol;
	if (!findVolume(fsClassicVolumeOfDrive(paramBlock->ioParam.ioVRefNum), paramBlock->ioParam.ioNamePtr, vol))
		return paramBlock->ioParam.ioResult = nsvErr;
	return paramBlock->ioParam.ioResult = (OSErr) FSEjectVolumeSync(vol.vRefNum, 0, nullptr);
}

// File Manager Reference: PBUnmountVol with the arguments spelled out
OSErr UnmountVol(ConstStr63Param volName, FSVolumeRefNum vRefNum)
{
	ParamBlockRec pb = {};
	pb.ioParam.ioNamePtr = const_cast<StringPtr>(volName);
	pb.ioParam.ioVRefNum = vRefNum;
	return PBUnmountVol(&pb);
}

// Mounting a volume from the description an AppleShare client keeps is not available
OSErr PBVolumeMount(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = unimpErr;
}

// QUIRK: PBGetVolMountInfoSize and PBGetVolMountInfo answer paramErr for a local volume, which has no
// mount information. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1202-filemgr-probe.c.
// Test: tests/src/file_manager_hfs.c (hfs_quirk_vol_mount_info_param_err)
OSErr PBGetVolMountInfoSize(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = paramErr;
}

OSErr PBGetVolMountInfo(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = paramErr;
}

// ---- Access paths: reading, writing, the mark and the end of file ------------------------------

static const SInt16 kNewLineMask = 0x0080;

OSErr PBReadSync(ParmBlkPtr paramBlock)
{
	ByteCount actual = 0;
	if (!paramBlock)
		return paramErr;
	IOParam* p = &paramBlock->ioParam;
	OSErr err = FSReadFork(p->ioRefNum, (UInt16) p->ioPosMode, p->ioPosOffset, (ByteCount) p->ioReqCount, p->ioBuffer, &actual);
	if ((p->ioPosMode & kNewLineMask) && actual > 0)
	{
		// Reading stops after the newline character (the high byte of the mode)
		const char newline = (char) ((p->ioPosMode >> 8) & 0xFF);
		for (ByteCount i = 0; i < actual; i++)
		{
			if (p->ioBuffer[i] == newline)
			{
				SInt64 mark;
				if (FSGetForkPosition(p->ioRefNum, &mark) == noErr)
					FSSetForkPosition(p->ioRefNum, fsFromStart, mark - (SInt64) (actual - (i + 1)));
				actual = i + 1;
				err = noErr;
				break;
			}
		}
	}
	p->ioActCount = (SInt32) actual;
	SInt64 mark;
	if (FSGetForkPosition(p->ioRefNum, &mark) == noErr)
		p->ioPosOffset = (SInt32) mark;
	return p->ioResult = err;
}

OSErr PBWriteSync(ParmBlkPtr paramBlock)
{
	ByteCount actual = 0;
	if (!paramBlock)
		return paramErr;
	IOParam* p = &paramBlock->ioParam;
	OSErr err = FSWriteFork(p->ioRefNum, (UInt16) p->ioPosMode, p->ioPosOffset, (ByteCount) p->ioReqCount, p->ioBuffer, &actual);
	p->ioActCount = (SInt32) actual;
	SInt64 mark;
	if (FSGetForkPosition(p->ioRefNum, &mark) == noErr)
		p->ioPosOffset = (SInt32) mark;
	return p->ioResult = err;
}

OSErr PBGetEOFSync(ParmBlkPtr paramBlock)
{
	SInt64 size;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSGetForkSize(paramBlock->ioParam.ioRefNum, &size);
	if (err == noErr)
		paramBlock->ioParam.ioMisc = (Ptr) (intptr_t) size;
	return paramBlock->ioParam.ioResult = err;
}

OSErr PBSetEOFSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = FSSetForkSize(paramBlock->ioParam.ioRefNum, fsFromStart, (SInt64) (intptr_t) paramBlock->ioParam.ioMisc);
}

OSErr PBGetFPosSync(ParmBlkPtr paramBlock)
{
	SInt64 mark;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSGetForkPosition(paramBlock->ioParam.ioRefNum, &mark);
	if (err == noErr)
	{
		paramBlock->ioParam.ioPosOffset = (SInt32) mark;
		paramBlock->ioParam.ioReqCount = paramBlock->ioParam.ioActCount = 0;
	}
	return paramBlock->ioParam.ioResult = err;
}

OSErr PBSetFPosSync(ParmBlkPtr paramBlock)
{
	SInt64 mark;
	if (!paramBlock)
		return paramErr;
	OSErr err = FSSetForkPosition(paramBlock->ioParam.ioRefNum, (UInt16) paramBlock->ioParam.ioPosMode, paramBlock->ioParam.ioPosOffset);
	if (err == noErr && FSGetForkPosition(paramBlock->ioParam.ioRefNum, &mark) == noErr)
		paramBlock->ioParam.ioPosOffset = (SInt32) mark;
	return paramBlock->ioParam.ioResult = err;
}

OSErr PBFlushFileSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = FSFlushFork(paramBlock->ioParam.ioRefNum);
}

OSErr PBCloseSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = FSCloseFork(paramBlock->ioParam.ioRefNum);
}

// Space is advisory: the file system extends a file when it is written
static OSErr allocateSpace(FSIORefNum refNum, SInt32* count, bool contiguous)
{
	ForkSnapshot snapshot;
	if (!count || *count < 0)
		return paramErr;
	if (!forkSnapshotForRefNum(refNum, &snapshot))
		return rfNumErr;
	int fd = openForkDescriptor(refNum);
	if (fd >= 0)
	{
		fstore_t store;
		memset(&store, 0, sizeof(store));
		store.fst_flags = contiguous ? (F_ALLOCATECONTIG | F_ALLOCATEALL) : F_ALLOCATEALL;
		store.fst_posmode = F_PEOFPOSMODE;
		store.fst_length = *count;
		if (::fcntl(fd, F_PREALLOCATE, &store) == -1 && contiguous)
			return dskFulErr;
	}
	return noErr;
}

OSErr Allocate(FSIORefNum refNum, SInt32* count) { return allocateSpace(refNum, count, false); }
OSErr AllocContig(FSIORefNum refNum, SInt32* count) { return allocateSpace(refNum, count, true); }

OSErr PBAllocateSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	SInt32 count = paramBlock->ioParam.ioReqCount;
	OSErr err = Allocate(paramBlock->ioParam.ioRefNum, &count);
	if (err == noErr)
		paramBlock->ioParam.ioActCount = count;
	return paramBlock->ioParam.ioResult = err;
}

OSErr PBAllocContigSync(ParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	SInt32 count = paramBlock->ioParam.ioReqCount;
	OSErr err = AllocContig(paramBlock->ioParam.ioRefNum, &count);
	if (err == noErr)
		paramBlock->ioParam.ioActCount = count;
	return paramBlock->ioParam.ioResult = err;
}

// Byte range locks are advisory record locks of the file
static OSErr lockRange(ParmBlkPtr paramBlock, bool lock)
{
	ForkSnapshot snapshot;
	if (!paramBlock)
		return paramErr;
	IOParam* p = &paramBlock->ioParam;
	if (!forkSnapshotForRefNum(p->ioRefNum, &snapshot))
		return p->ioResult = rfNumErr;
	int fd = openForkDescriptor(p->ioRefNum);
	if (fd < 0)
		return p->ioResult = paramErr;
	struct flock fl;
	memset(&fl, 0, sizeof(fl));
	fl.l_type = lock ? F_WRLCK : F_UNLCK;
	fl.l_whence = SEEK_SET;
	fl.l_start = (p->ioPosMode & 3) == fsFromStart ? p->ioPosOffset : snapshot.position + p->ioPosOffset;
	fl.l_len = p->ioReqCount;
	if (::fcntl(fd, F_SETLK, &fl) == -1)
		return p->ioResult = (errno == EAGAIN || errno == EACCES) ? (OSErr) afpLockErr : osErrFromErrno(errno);
	return p->ioResult = noErr;
}

OSErr PBLockRangeSync(ParmBlkPtr paramBlock) { return lockRange(paramBlock, true); }
OSErr PBUnlockRangeSync(ParmBlkPtr paramBlock) { return lockRange(paramBlock, false); }

// Describes an open access path. With an index above 0 the paths are counted in the order of their
// reference numbers.
OSErr PBGetFCBInfoSync(FCBPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	FSIORefNum refNum = paramBlock->ioRefNum;
	if (paramBlock->ioFCBIndx > 0)
	{
		std::vector<FSIORefNum> all = openForkRefNums();
		if ((size_t) paramBlock->ioFCBIndx > all.size())
			return paramBlock->ioResult = rfNumErr;
		refNum = all[paramBlock->ioFCBIndx - 1];
	}
	ForkSnapshot snapshot;
	if (!accessPathForRefNum(refNum, &snapshot))
		return paramBlock->ioResult = rfNumErr;
	struct stat st;
	if (::stat(snapshot.path.c_str(), &st) != 0)
		return paramBlock->ioResult = osErrFromErrno(errno);
	uint32_t nodeID, parentID;
	nodeIDsForPath(snapshot.path, st, &nodeID, &parentID);

	paramBlock->ioRefNum = refNum;
	if (paramBlock->ioNamePtr)
	{
		size_t slash = snapshot.path.find_last_of('/');
		stringToOldPascal(snapshot.path.substr(slash + 1), nodeID, kOldItemNameMax, paramBlock->ioNamePtr);
	}
	paramBlock->ioFCBFlNm = (SInt32) nodeID;
	paramBlock->ioFCBFlags = 0;
	if (snapshot.permissions & fsWrPerm)
		paramBlock->ioFCBFlags |= 0x0100;
	if (snapshot.resourceFork)
		paramBlock->ioFCBFlags |= 0x0200;
	if (isLocked(st))
		paramBlock->ioFCBFlags |= 0x2000;
	paramBlock->ioFCBStBlk = 0;
	paramBlock->ioFCBEOF = (SInt32) snapshot.logicalSize;
	paramBlock->ioFCBPLen = (SInt32) snapshot.logicalSize;
	paramBlock->ioFCBCrPs = (SInt32) snapshot.position;
	paramBlock->ioFCBVRefNum = fsVolumeRefNumForPath(snapshot.path);
	paramBlock->ioFCBClpSiz = 0;
	paramBlock->ioFCBParID = (SInt32) parentID;
	return paramBlock->ioResult = noErr;
}

// The Async calls: the work is done at once, and the result is in ioResult when the call returns.
// If the block has a completion routine, it runs before the call returns.
#define HFS_ASYNC(name, type, resultField) \
	OSErr name##Async(type paramBlock) \
	{ \
		if (!paramBlock) \
			return paramErr; \
		OSErr err = name##Sync(paramBlock); \
		IOCompletionUPP completion = paramBlock->resultField.ioCompletion; \
		if (completion) \
			((void (*)(void*)) completion)(paramBlock); \
		return err; \
	}

HFS_ASYNC(PBRead, ParmBlkPtr, ioParam)
HFS_ASYNC(PBWrite, ParmBlkPtr, ioParam)
HFS_ASYNC(PBGetEOF, ParmBlkPtr, ioParam)
HFS_ASYNC(PBSetEOF, ParmBlkPtr, ioParam)
HFS_ASYNC(PBGetFPos, ParmBlkPtr, ioParam)
HFS_ASYNC(PBSetFPos, ParmBlkPtr, ioParam)
HFS_ASYNC(PBFlushFile, ParmBlkPtr, ioParam)
HFS_ASYNC(PBClose, ParmBlkPtr, ioParam)

OSErr PBGetFCBInfoAsync(FCBPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = PBGetFCBInfoSync(paramBlock);
	if (paramBlock->ioCompletion)
		_MixedModeCallableProc((void (*)(void*)) paramBlock->ioCompletion)(paramBlock);
	return err;
}

OSErr PBGetCatInfoAsync(CInfoPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = PBGetCatInfoSync(paramBlock);
	if (paramBlock->hFileInfo.ioCompletion)
		_MixedModeCallableProc((void (*)(void*)) paramBlock->hFileInfo.ioCompletion)(paramBlock);
	return err;
}

OSErr PBSetCatInfoAsync(CInfoPBPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	OSErr err = PBSetCatInfoSync(paramBlock);
	if (paramBlock->hFileInfo.ioCompletion)
		_MixedModeCallableProc((void (*)(void*)) paramBlock->hFileInfo.ioCompletion)(paramBlock);
	return err;
}

// ---- Calls of the AppleShare and desktop database interfaces -----------------------------------------
// The volume is a local one, so the calls that need a file server have nothing to work with.

// QUIRK: these calls answer paramErr (PBGetUGEntrySync, PBGetForeignPrivsSync, PBSetForeignPrivsSync),
// unimpErr (PBHGetLogInInfoSync) and, for the desktop database, extFSErr (PBDTGetPath, PBDTOpenInform) and
// rfNumErr (the Get and Set calls on a database that is not open). PBHGetDirAccessSync answers noErr and
// PBHMapNameSync answers noErr on a block without a name pointer. Not documented. Evidence: black-box observation on macOS
// 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-filemgr-probe.c.
// Test: tests/src/file_manager_hfs.c (hfs_quirk_server_calls)
OSErr PBGetUGEntrySync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = paramErr) : (OSErr) paramErr; }
OSErr PBGetForeignPrivsSync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = paramErr) : (OSErr) paramErr; }
OSErr PBSetForeignPrivsSync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = paramErr) : (OSErr) paramErr; }
OSErr PBHGetLogInInfoSync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = unimpErr) : (OSErr) paramErr; }
OSErr PBShareSync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = unimpErr) : (OSErr) paramErr; }
OSErr PBUnshareSync(HParmBlkPtr paramBlock) { return paramBlock ? (paramBlock->ioParam.ioResult = unimpErr) : (OSErr) paramErr; }
// The owner, the group and the access of a directory are those of its file system permissions
OSErr PBHGetDirAccessSync(HParmBlkPtr paramBlock)
{
	std::string path;
	struct stat st;
	if (!paramBlock)
		return paramErr;
	AccessParam* p = &paramBlock->accessParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioDirID, p->ioNamePtr, path);
	if (err == noErr && ::stat(path.c_str(), &st) != 0)
		err = osErrFromErrno(errno);
	if (err == noErr)
	{
		p->ioACOwnerID = (SInt32) st.st_uid;
		p->ioACGroupID = (SInt32) st.st_gid;
		p->ioACAccess = (SInt32) (st.st_mode & 0777);
	}
	return p->ioResult = err;
}

// Sets the access of a directory: the permission bits of the directory become ioACAccess & 0777, the
// inverse of PBHGetDirAccessSync, so that a Get after a Set answers what was set. The owner and group IDs
// are not applied (nothing is chown'ed). A directory that cannot be found gives the error the lookup gave.
// Safety choice: the owner's read, write and search bits are always kept, so that a Set can never lock the
// owner out of the directory.
// QUIRK: the call answers noErr even when the directory's mode could not be changed (for instance a directory
// that belongs to another user), so that a caller that sets the access of a directory it cannot chmod
// carries on; the change is limited to what chmod allows. Not documented. Evidence: black-box observation
// on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-filemgr-probe.c, where Set on a local
// directory changed its mode and answered noErr.
// Test: tests/src/file_manager_hfs.c (hfs_quirk_set_dir_access)
OSErr PBHSetDirAccessSync(HParmBlkPtr paramBlock)
{
	std::string path;
	struct stat st;
	if (!paramBlock)
		return paramErr;
	AccessParam* p = &paramBlock->accessParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioDirID, p->ioNamePtr, path);
	if (err == noErr && ::stat(path.c_str(), &st) != 0)
		err = osErrFromErrno(errno);
	if (err == noErr)
	{
		mode_t mode = (mode_t) (p->ioACAccess & 0777) | S_IRWXU;
		(void) ::chmod(path.c_str(), mode);
	}
	return p->ioResult = err;
}

// Maps a user or group name to its ID in the system's databases (ioObjType 2 is a group, anything else a
// user), and back. A block without a name pointer has nothing to map and is left as it is.
OSErr PBHMapNameSync(HParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	ObjParam* p = &paramBlock->objParam;
	if (!p->ioObjNamePtr)
		return p->ioResult = noErr;
	std::string name = pascalToString(p->ioObjNamePtr);
	if (p->ioObjType == 2)
	{
		struct group* g = getgrnam(name.c_str());
		if (!g)
			return p->ioResult = paramErr;
		p->ioObjID = (SInt32) g->gr_gid;
	}
	else
	{
		struct passwd* u = getpwnam(name.c_str());
		if (!u)
			return p->ioResult = paramErr;
		p->ioObjID = (SInt32) u->pw_uid;
	}
	return p->ioResult = noErr;
}

OSErr PBHMapIDSync(HParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	ObjParam* p = &paramBlock->objParam;
	if (!p->ioObjNamePtr)
		return p->ioResult = paramErr;
	const char* name = nullptr;
	if (p->ioObjType == 2)
	{
		struct group* g = getgrgid((gid_t) p->ioObjID);
		name = g ? g->gr_name : nullptr;
	}
	else
	{
		struct passwd* u = getpwuid((uid_t) p->ioObjID);
		name = u ? u->pw_name : nullptr;
	}
	if (!name || !stringToPascal(name, p->ioObjNamePtr))
		return p->ioResult = paramErr;
	return p->ioResult = noErr;
}

OSErr PBDTGetPath(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = extFSErr) : (OSErr) paramErr; }
OSErr PBDTOpenInform(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = extFSErr) : (OSErr) paramErr; }
OSErr PBDTGetIconSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTGetIconInfoSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTGetAPPLSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTGetCommentSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTSetCommentSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
// The calls that change a database (and PBDTCloseDown) find none open either; PBDTDelete names a volume, which has no
// database to remove (extFSErr, as PBDTGetPath answers).
OSErr PBDTAddAPPLSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTAddIconSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTCloseDown(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTDeleteSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = extFSErr) : (OSErr) paramErr; }
OSErr PBDTFlushSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTGetInfoSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTRemoveAPPLSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTRemoveCommentSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }
OSErr PBDTResetSync(DTPBPtr paramBlock) { return paramBlock ? (paramBlock->ioResult = rfNumErr) : (OSErr) paramErr; }

// ---- File ID references ------------------------------------------------------------------------------
// A file's ID is its inode number; the references are kept for the files that were asked about.

static std::set<uint32_t> g_createdFileIDs;

OSErr PBCreateFileIDRefSync(HParmBlkPtr paramBlock)
{
	std::string path;
	struct stat st;
	if (!paramBlock)
		return paramErr;
	FIDParam* p = &paramBlock->fidParam;
	OSErr err = hfsPath(p->ioVRefNum, p->ioSrcDirID, p->ioNamePtr, path);
	if (err == noErr && ::lstat(path.c_str(), &st) != 0)
		err = osErrFromErrno(errno);
	if (err == noErr && S_ISDIR(st.st_mode))
		err = notAFileErr;
	if (err == noErr)
	{
		p->ioFileID = (SInt32) st.st_ino;
		std::lock_guard<std::mutex> lock(g_hfsLock);
		g_fileIDs[(uint32_t) st.st_ino] = path;
		if (!g_createdFileIDs.insert((uint32_t) st.st_ino).second)
			err = fidExists;
	}
	return p->ioResult = err;
}

OSErr PBResolveFileIDRefSync(HParmBlkPtr paramBlock)
{
	std::string path;
	struct stat st;
	if (!paramBlock)
		return paramErr;
	FIDParam* p = &paramBlock->fidParam;
	{
		std::lock_guard<std::mutex> lock(g_hfsLock);
		auto it = g_fileIDs.find((uint32_t) p->ioFileID);
		if (it != g_fileIDs.end())
			path = it->second;
	}
	if (path.empty() || ::lstat(path.c_str(), &st) != 0 || (uint32_t) st.st_ino != (uint32_t) p->ioFileID)
		return p->ioResult = fidNotFound;
	uint32_t nodeID, parentID;
	nodeIDsForPath(path, st, &nodeID, &parentID);
	if (p->ioNamePtr)
		stringToOldPascal(path.substr(path.find_last_of('/') + 1), nodeID, kOldItemNameMax, p->ioNamePtr);
	p->ioSrcDirID = (SInt32) parentID;
	return p->ioResult = noErr;
}

OSErr PBDeleteFileIDRefSync(HParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	FIDParam* p = &paramBlock->fidParam;
	std::lock_guard<std::mutex> lock(g_hfsLock);
	if (!g_createdFileIDs.erase((uint32_t) p->ioFileID))
		return p->ioResult = fidNotFound;
	g_fileIDs.erase((uint32_t) p->ioFileID);
	return p->ioResult = noErr;
}

#endif // !__LP64__

OSErr FSFlushFork(FSIORefNum forkRefNum)
{
	ForkSnapshot snapshot;
	if (!forkSnapshotForRefNum(forkRefNum, &snapshot))
		return fnOpnErr;
	int fd = openForkDescriptor(forkRefNum);
	if (fd >= 0 && ::fsync(fd) != 0)
		return osErrFromErrno(errno);
	// a resource fork is in memory until it is stored
	return fsFlushResourceFork(forkRefNum);
}

// ---- Calls on FSRefs ------------------------------------------------------------------------------------

static bool refPath(const FSRef* ref, std::string& path)
{
	return ref && FSRefMakePath(ref, path);
}

static bool nameToUTF8(UniCharCount length, const UniChar* name, std::string& out)
{
	if (length > 255 || (length && !name))
		return false;
	CFStringRef s = CFStringCreateWithCharacters(nullptr, name, length);
	if (!s)
		return false;
	char buffer[1024];
	bool ok = CFStringGetCString(s, buffer, sizeof(buffer), kCFStringEncodingUTF8);
	CFRelease(s);
	if (ok)
		out = buffer;
	return ok;
}

OSErr FSCreateDirectoryUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name, FSCatalogInfoBitmap whichInfo,
	const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec, UInt32* newDirID)
{
	std::string parent, leaf;
	if (!refPath(parentRef, parent))
		return nsvErr;
	// QUIRK: an HFS name: a slash is a colon in the BSD name, a colon is bdNamErr. Not documented. Evidence: black-box
	// observation on macOS 10.14.4 (tier 2). Test: tests/src/file_manager_unicode.c (test_quirk_names_swap_slash_and_colon)
	if (!nameToUTF8(nameLength, name, leaf) || leaf.empty() || leaf.find(':') != std::string::npos)
		return bdNamErr;
	leaf = bsdNameOfHFSName(leaf);
	std::string path = normalizePath(parent + "/" + leaf);
	mode_t mode = 0777;
	if (catalogInfo && (whichInfo & kFSCatInfoPermissions))
		mode = catalogInfo->permissions.mode & 07777;
	if (::mkdir(path.c_str(), mode) != 0)
		return osErrFromErrno(errno);
	if (newRef)
		fsRefOfItem((const uint8_t*) path.c_str(), newRef, nullptr);
#if !__LP64__
	if (newSpec)
		fsSpecForPath(path, newSpec);
#endif
	if (newDirID)
	{
		struct stat st;
		uint32_t nodeID = 0, parentID;
		if (::stat(path.c_str(), &st) == 0)
			nodeIDsForPath(path, st, &nodeID, &parentID);
		*newDirID = nodeID;
	}
	return noErr;
}

OSErr FSMoveObject(const FSRef* ref, const FSRef* destDirectory, FSRef* newRef)
{
	std::string from, destDir;
	if (!refPath(ref, from))
		return fnfErr;
	if (!refPath(destDirectory, destDir))
		return nsvErr;
	OSErr err = moveItem(from, destDir, std::string());
	if (err == noErr && newRef)
	{
		std::string target = normalizePath(destDir + "/" + from.substr(from.find_last_of('/') + 1));
		fsRefOfItem((const uint8_t*) target.c_str(), newRef, nullptr);
	}
	return err;
}

OSErr FSExchangeObjects(const FSRef* ref, const FSRef* destRef)
{
	std::string a, b;
	if (!refPath(ref, a) || !refPath(destRef, b))
		return fnfErr;
	return exchangeFiles(a, b);
}

OSErr FSRenameUnicode(const FSRef* ref, UniCharCount nameLength, const UniChar* name, TextEncoding textEncodingHint, FSRef* newRef)
{
	std::string path, leaf;
	if (!refPath(ref, path))
		return fnfErr;
	// QUIRK: an HFS name: a slash is a colon in the BSD name, a colon is bdNamErr. Not documented. Evidence: black-box
	// observation on macOS 10.14.4 (tier 2). Test: tests/src/file_manager_unicode.c (test_quirk_names_swap_slash_and_colon)
	if (!nameToUTF8(nameLength, name, leaf) || leaf.empty() || leaf.find(':') != std::string::npos)
		return bdNamErr;
	leaf = bsdNameOfHFSName(leaf);
	size_t slash = path.find_last_of('/');
	std::string target = (slash == 0 ? std::string() : path.substr(0, slash)) + "/" + leaf;
	struct stat st;
	if (::lstat(target.c_str(), &st) == 0)
		return dupFNErr;
	if (::rename(path.c_str(), target.c_str()) != 0)
		return osErrFromErrno(errno);
	if (newRef)
		fsRefOfItem((const uint8_t*) target.c_str(), newRef, nullptr);
	return noErr;
}

static bool isResourceForkName(UniCharCount length, const UniChar* name)
{
	HFSUniStr255 rsrc;
	FSGetResourceForkName(&rsrc);
	return length == rsrc.length && memcmp(name, rsrc.unicode, 2 * length) == 0;
}

// The forks of a file are its data fork and its resource fork.
// QUIRK: FSCreateFork on a fork that exists already succeeds (the resource fork counts as existing whether or not
// it holds anything), FSDeleteFork succeeds for a resource fork that is not there, and FSIterateForks gives
// the data fork and then the resource fork of every file, with the size 0 for an empty resource fork. Not
// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, APFS),
// vd-upstream/mac-probes/rl1202-filemgr-probe2.c.
// Test: tests/src/file_manager_hfs.c (the fork calls)
OSErr FSCreateFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName)
{
	std::string path;
	struct stat st;
	if (!refPath(ref, path))
		return fnfErr;
	if (::stat(path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	if (forkNameLength == 0)
		return noErr;
	if (!isResourceForkName(forkNameLength, forkName))
		return errFSBadForkName;
	if (getxattr(path.c_str(), kResourceForkName, nullptr, 0, 0, 0) >= 0)
		return noErr;
	return ::setxattr(path.c_str(), kResourceForkName, "", 0, 0, 0) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
}

OSErr FSDeleteFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName)
{
	std::string path;
	if (!refPath(ref, path))
		return fnfErr;
	if (forkNameLength == 0)
	{
		// The data fork goes by being emptied
		return ::truncate(path.c_str(), 0) == 0 ? (OSErr) noErr : osErrFromErrno(errno);
	}
	if (!isResourceForkName(forkNameLength, forkName))
		return errFSBadForkName;
	if (::removexattr(path.c_str(), kResourceForkName, 0) != 0 && errno != ENOATTR)
		return osErrFromErrno(errno);
	return noErr;
}

// Gives the forks one by one; the iterator remembers how far it got
OSErr FSIterateForks(const FSRef* ref, CatPositionRec* forkIterator, HFSUniStr255* forkName, SInt64* forkSize, UInt64* forkPhysicalSize)
{
	std::string path;
	struct stat st;
	if (!refPath(ref, path))
		return fnfErr;
	if (!forkIterator)
		return paramErr;
	if (::stat(path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	if (S_ISDIR(st.st_mode))
		return errFSNoMoreItems;

	// priv[0]: forks given so far
	int slot = forkIterator->initialize == 0 ? 0 : forkIterator->priv[0];
	if (slot >= 2)
		return errFSNoMoreItems;
	if (slot == 0)
	{
		if (forkName)
			FSGetDataForkName(forkName);
		if (forkSize)
			*forkSize = st.st_size;
		if (forkPhysicalSize)
			*forkPhysicalSize = (UInt64) st.st_blocks * 512;
	}
	else
	{
		ssize_t size = getxattr(path.c_str(), kResourceForkName, nullptr, 0, 0, 0);
		if (size < 0)
			size = 0;
		if (forkName)
			FSGetResourceForkName(forkName);
		if (forkSize)
			*forkSize = size;
		if (forkPhysicalSize)
			*forkPhysicalSize = ((UInt64) size + 4095) & ~(UInt64) 4095;
	}
	forkIterator->initialize = 1;
	forkIterator->priv[0] = (SInt16) (slot + 1);
	return noErr;
}

// The volume of the file an open fork belongs to.
OSErr GetVRefNum(FSIORefNum fileRefNum, FSVolumeRefNum* vRefNum)
{
	if (!vRefNum)
		return paramErr;
	// (0 would make FSGetForkCBInfo iterate over the open forks instead)
	if (fileRefNum == 0)
		return fnOpnErr;

	FSRef ref;
	OSErr err = FSGetForkCBInfo(fileRefNum, 0, nullptr, nullptr, nullptr, &ref, nullptr);
	if (err != noErr)
		return err;

	FSCatalogInfo info;
	err = FSGetCatalogInfo(&ref, kFSCatInfoVolume, &info, nullptr, nullptr, nullptr);
	if (err == noErr)
		*vRefNum = info.volume;
	return err;
}

// Describes an open fork: the one that desiredRefNum names or, with 0, the next of the open forks after
// the one the iterator remembers.
OSErr FSGetForkCBInfo(FSIORefNum desiredRefNum, FSVolumeRefNum volume, short* iterator, FSIORefNum* actualRefNum,
	FSForkInfo* forkInfo, FSRef* ref, HFSUniStr255* outForkName)
{
	FSIORefNum refNum = desiredRefNum;
	if (refNum == 0)
	{
		std::vector<FSIORefNum> all = openForkRefNums();
		short index = iterator ? *iterator : 0;
		if (index < 0 || (size_t) index >= all.size())
			return errFSNoMoreItems;
		refNum = all[index];
		if (iterator)
			*iterator = index + 1;
	}
	// QUIRK: a reference number that is not open gives fnOpnErr (not rfNumErr). Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-filemgr-probe2.c.
	// Test: tests/src/file_manager_hfs.c (FSGetForkCBInfo of a closed fork)
	ForkSnapshot snapshot;
	if (!accessPathForRefNum(refNum, &snapshot))
		return fnOpnErr;
	struct stat st;
	if (::stat(snapshot.path.c_str(), &st) != 0)
		return osErrFromErrno(errno);
	uint32_t nodeID, parentID;
	nodeIDsForPath(snapshot.path, st, &nodeID, &parentID);

	if (actualRefNum)
		*actualRefNum = refNum;
	if (forkInfo)
	{
		memset(forkInfo, 0, sizeof(*forkInfo));
		if (snapshot.permissions & fsWrPerm)
			forkInfo->flags |= 0x01;
		if (snapshot.resourceFork)
			forkInfo->flags |= 0x02;
		if (isLocked(st))
			forkInfo->flags |= 0x20;
		forkInfo->permissions = snapshot.permissions;
		forkInfo->volume = fsVolumeRefNumForPath(snapshot.path);
		forkInfo->nodeID = nodeID;
		forkInfo->forkID = snapshot.resourceFork ? 1 : 0;
		forkInfo->currentPosition = (UInt64) snapshot.position;
		forkInfo->logicalEOF = (UInt64) snapshot.logicalSize;
		forkInfo->physicalEOF = (UInt64) snapshot.logicalSize;
		forkInfo->process = (UInt64) getpid();
	}
	if (ref)
		fsRefOfItem((const uint8_t*) snapshot.path.c_str(), ref, nullptr);
	if (outForkName)
	{
		if (snapshot.resourceFork)
			FSGetResourceForkName(outForkName);
		else
			FSGetDataForkName(outForkName);
	}
	return noErr;
}

OSErr PBDeleteObjectSync(FSRefParam* paramBlock)
{
	std::string path;
	if (!paramBlock)
		return paramErr;
	OSErr err = refPath(paramBlock->ref, path) ? removeItem(path) : (OSErr) fnfErr;
	return paramBlock->ioResult = err;
}

OSErr PBMoveObjectSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSMoveObject(paramBlock->ref, paramBlock->parentRef, paramBlock->newRef);
}

OSErr PBExchangeObjectsSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSExchangeObjects(paramBlock->ref, paramBlock->parentRef);
}

OSErr PBRenameUnicodeSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSRenameUnicode(paramBlock->ref, paramBlock->nameLength, paramBlock->name, paramBlock->textEncodingHint, paramBlock->newRef);
}

OSErr PBSetCatalogInfoSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSSetCatalogInfo(paramBlock->ref, paramBlock->whichInfo, paramBlock->catInfo);
}

// ---- Finder notifications --------------------------------------------------------------------------------
// Subscriptions are the process's own: FNNotify reaches the subscribers of the directory in this process, on
// the run loop of the thread that subscribed.

struct FNSubscription
{
	std::string directory;
	FNSubscriptionUPP callback;
	void* refcon;
	OptionBits flags;
	CFRunLoopRef runLoop;
};

static std::mutex g_fnLock;
static std::set<FNSubscription*> g_subscriptions;

static OSStatus fnSubscribe(const std::string& directory, FNSubscriptionUPP callback, void* refcon, OptionBits flags, FNSubscriptionRef* out)
{
	struct stat st;
	if (!callback || !out)
		return paramErr;
	if (::stat(directory.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
		return fnfErr;
	FNSubscription* sub = new FNSubscription{normalizePath(directory), callback, refcon, flags, (CFRunLoopRef) CFRetain(CFRunLoopGetCurrent())};
	std::lock_guard<std::mutex> lock(g_fnLock);
	g_subscriptions.insert(sub);
	*out = (FNSubscriptionRef) sub;
	return noErr;
}

OSStatus FNSubscribe(const FSRef* directoryRef, FNSubscriptionUPP callback, void* refcon, OptionBits flags, FNSubscriptionRef* subscription)
{
	std::string path;
	if (!refPath(directoryRef, path))
		return paramErr;
	return fnSubscribe(path, callback, refcon, flags, subscription);
}

OSStatus FNSubscribeByPath(const UInt8* directoryPath, FNSubscriptionUPP callback, void* refcon, OptionBits flags, FNSubscriptionRef* subscription)
{
	if (!directoryPath)
		return paramErr;
	return fnSubscribe((const char*) directoryPath, callback, refcon, flags, subscription);
}

OSStatus FNUnsubscribe(FNSubscriptionRef subscription)
{
	FNSubscription* sub = (FNSubscription*) subscription;
	{
		std::lock_guard<std::mutex> lock(g_fnLock);
		if (!g_subscriptions.erase(sub))
			return paramErr;
	}
	CFRelease(sub->runLoop);
	delete sub;
	return noErr;
}

OSStatus FNGetDirectoryForSubscription(FNSubscriptionRef subscription, FSRef* ref)
{
	std::lock_guard<std::mutex> lock(g_fnLock);
	if (!g_subscriptions.count((FNSubscription*) subscription) || !ref)
		return paramErr;
	return fsRefOfItem((const uint8_t*) ((FNSubscription*) subscription)->directory.c_str(), ref, nullptr);
}

#ifdef __BLOCKS__
static void deliver(FNSubscription* sub, FNMessage message, OptionBits flags)
{
	FNSubscriptionUPP callback = sub->callback;
	void* refcon = sub->refcon;
	CFRunLoopPerformBlock(sub->runLoop, kCFRunLoopCommonModes, ^{
		{
			std::lock_guard<std::mutex> lock(g_fnLock);
			if (!g_subscriptions.count(sub))
				return;
		}
		InvokeFNSubscriptionUPP(message, flags, refcon, (FNSubscriptionRef) sub, callback);
	});
	CFRunLoopWakeUp(sub->runLoop);
}
#else
// Without Blocks (the ppc slice), the notification is a timer of the subscription's run loop that fires once, now
struct FNDelivery
{
	FNSubscription* sub;
	FNSubscriptionUPP callback;
	void* refcon;
	FNMessage message;
	OptionBits flags;
};

static void deliverNow(CFRunLoopTimerRef timer, void* info)
{
	FNDelivery* d = (FNDelivery*) info;
	{
		std::lock_guard<std::mutex> lock(g_fnLock);
		if (!g_subscriptions.count(d->sub))
			return;
	}
	InvokeFNSubscriptionUPP(d->message, d->flags, d->refcon, (FNSubscriptionRef) d->sub, d->callback);
}

static void releaseDelivery(const void* info)
{
	delete (FNDelivery*) info;
}

static void deliver(FNSubscription* sub, FNMessage message, OptionBits flags)
{
	FNDelivery* d = new FNDelivery { sub, sub->callback, sub->refcon, message, flags };
	CFRunLoopTimerContext context = { 0, d, nullptr, releaseDelivery, nullptr };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(nullptr, CFAbsoluteTimeGetCurrent(), 0, 0, 0, deliverNow, &context);
	CFRunLoopAddTimer(sub->runLoop, timer, kCFRunLoopCommonModes);
	CFRelease(timer);
	CFRunLoopWakeUp(sub->runLoop);
}
#endif

static OSStatus fnNotifyPath(const std::string& directory, FNMessage message, OptionBits flags)
{
	std::string dir = normalizePath(directory);
	std::lock_guard<std::mutex> lock(g_fnLock);
	for (FNSubscription* sub : g_subscriptions)
		if (sub->directory == dir)
			deliver(sub, message, flags);
	return noErr;
}

// The notification names the directory whose contents changed
OSStatus FNNotify(const FSRef* ref, FNMessage message, OptionBits flags)
{
	std::string path;
	struct stat st;
	if (!refPath(ref, path))
		return paramErr;
	if (::stat(path.c_str(), &st) != 0)
		return fnfErr;
	if (!S_ISDIR(st.st_mode))
		return paramErr;
	return fnNotifyPath(path, message, flags);
}

OSStatus FNNotifyByPath(const UInt8* path, FNMessage message, OptionBits flags)
{
	if (!path)
		return paramErr;
	return fnNotifyPath((const char*) path, message, flags);
}

OSStatus FNNotifyAll(FNMessage message, OptionBits flags)
{
	std::lock_guard<std::mutex> lock(g_fnLock);
	for (FNSubscription* sub : g_subscriptions)
		deliver(sub, message, flags);
	return noErr;
}

FNSubscriptionUPP NewFNSubscriptionUPP(FNSubscriptionProcPtr userRoutine) { return userRoutine; }
void DisposeFNSubscriptionUPP(FNSubscriptionUPP userUPP) { (void) userUPP; }
void InvokeFNSubscriptionUPP(FNMessage message, OptionBits flags, void* refcon, FNSubscriptionRef subscription, FNSubscriptionUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(message, flags, refcon, subscription);
}

#if !__LP64__

// ---- The file control block table and the volume control block ------------------------------------------------
//
// Programs of the classic system read the table that FCBSPtr points to (Inside Macintosh: Files, "File Control Blocks": the first
// word is the table's length; the block of an open fork is at the fork's reference number) and the volume control block the block
// names, in the queue VCBQHdr heads (Inside Macintosh: Files, "Volume Control Blocks"). The blocks are made from the same state as
// PBGetFCBInfo, so that both answer alike.

static const int kFCBTableSize = kFirstForkRefNum + kFCBSize * kForkRefNumCount;
static const int kVCBSize = 178;
static std::mutex g_fcbLock;
static uint8_t* g_fcbTable;
static uint8_t* g_vcb;
static uint8_t* g_vcbQueue;

static void putBE16(uint8_t* p, uint32_t v) { p[0] = (uint8_t) (v >> 8); p[1] = (uint8_t) v; }
static void putBE32(uint8_t* p, uint32_t v) { putBE16(p, v >> 16); putBE16(p + 2, v); }

// The blocks are made in the heap of the records (MacRecordHeap.h), where a program that addresses 24 bits reaches them. Blocks made
// before the program's heap was installed (the launcher asks for the tables while it sets itself up) are made again there; the old ones
// are left as they are, since low memory that was given them earlier may still point to them.
static void ensureFCBStructures()
{
	if (g_fcbTable && _RecordPtrInCurrentHeap(g_fcbTable) && _RecordPtrInCurrentHeap(g_vcb) && _RecordPtrInCurrentHeap(g_vcbQueue))
		return;
	g_fcbTable = (uint8_t*) _RecordNewPtr(kFCBTableSize);
	g_vcb = (uint8_t*) _RecordNewPtr(kVCBSize);
	g_vcbQueue = (uint8_t*) _RecordNewPtr(10);
	if (!g_fcbTable || !g_vcb || !g_vcbQueue)
	{
		_RecordDisposePtr(g_fcbTable);
		_RecordDisposePtr(g_vcb);
		_RecordDisposePtr(g_vcbQueue);
		g_fcbTable = g_vcb = g_vcbQueue = nullptr;
		return;
	}
	memset(g_fcbTable, 0, kFCBTableSize);
	putBE16(g_fcbTable, kFCBTableSize);
	// the volume: HFS, named, the startup volume
	memset(g_vcb, 0, kVCBSize);
	putBE16(g_vcb + 8, 0x4244);                      // vcbSigWord, 'BD': an HFS volume
	putBE32(g_vcb + 28, 512);                        // vcbAlBlkSiz
	g_vcb[44] = (uint8_t) strlen(kBootVolumeName);   // vcbVN
	memcpy(g_vcb + 45, kBootVolumeName, strlen(kBootVolumeName));
	putBE16(g_vcb + 72, kClassicFirstDrive);  // vcbDrvNum
	putBE16(g_vcb + 74, (uint16_t) kClassicDiskDriverRefNum);    // vcbDRefNum
	putBE16(g_vcb + 78, (uint16_t) kBootVolumeRefNum);  // vcbVRefNum
	// the queue header: qFlags, qHead, qTail
	memset(g_vcbQueue, 0, 10);
	putBE32(g_vcbQueue + 2, (uint32_t) (uintptr_t) g_vcb);
	putBE32(g_vcbQueue + 6, (uint32_t) (uintptr_t) g_vcb);
}

static void fillFCB(FSIORefNum refNum)
{
	if (!g_fcbTable || refNum < 2 || refNum + kFCBSize > kFCBTableSize)
		return;

	uint8_t* fcb = g_fcbTable + refNum;
	FCBPBRec pb;
	Str255 name;

	memset(fcb, 0, kFCBSize);
	memset(&pb, 0, sizeof pb);
	pb.ioNamePtr = name;
	pb.ioRefNum = refNum;
	if (PBGetFCBInfoSync(&pb) != noErr)
		return;
	putBE32(fcb + 0, (uint32_t) pb.ioFCBFlNm);        // fcbFlNm
	putBE16(fcb + 4, (uint16_t) pb.ioFCBFlags);       // fcbFlags
	putBE16(fcb + 6, (uint16_t) pb.ioFCBStBlk);       // fcbSBlk
	putBE32(fcb + 8, (uint32_t) pb.ioFCBEOF);         // fcbEOF
	putBE32(fcb + 12, (uint32_t) pb.ioFCBPLen);       // fcbPLen
	putBE32(fcb + 16, (uint32_t) pb.ioFCBCrPs);       // fcbCrPs
	putBE32(fcb + 20, (uint32_t) (uintptr_t) g_vcb);  // fcbVPtr
	putBE32(fcb + 30, (uint32_t) pb.ioFCBClpSiz);     // fcbClmpSize
	putBE32(fcb + 58, (uint32_t) pb.ioFCBParID);      // fcbDirID
	memcpy(fcb + 62, name, 1 + (name[0] > 31 ? 31 : name[0]));  // fcbCName
	fcb[62] = name[0] > 31 ? 31 : name[0];
}

// (the table is made when a program first asks for it, in the memory a program of its kind gets its records in: forks that are open
// by then are put into it then)
void fcbForkOpened(FSIORefNum refNum)
{
	std::lock_guard<std::mutex> lock(g_fcbLock);
	if (g_fcbTable)
		fillFCB(refNum);
}

void fcbForkClosed(FSIORefNum refNum)
{
	std::lock_guard<std::mutex> lock(g_fcbLock);
	if (g_fcbTable && refNum >= 2 && refNum + kFCBSize <= kFCBTableSize)
		memset(g_fcbTable + refNum, 0, kFCBSize);
}

// The table FCBSPtr points to, with the blocks of the open forks as they are now (the end of file and the mark change as the fork is used)
extern "C" void* _FSGetFCBTable(void)
{
	std::vector<FSIORefNum> all = openForkRefNums();
	std::lock_guard<std::mutex> lock(g_fcbLock);

	ensureFCBStructures();
	for (FSIORefNum refNum : all)
		fillFCB(refNum);
	return g_fcbTable;
}

// The queue header VCBQHdr names, which holds the volume control block of the startup volume (also DefVCBPtr)
extern "C" void* _FSGetVCBQHdr(void)
{
	std::lock_guard<std::mutex> lock(g_fcbLock);

	ensureFCBStructures();
	return g_vcbQueue;
}

// ---- The drive queue ---------------------------------------------------------------------------------------------
//
// The queue that GetDrvQHdr names holds a drive queue element for each volume (Inside Macintosh: Files, "The Drive Queue"): the link, the
// type (1: the size is in two words), the drive number, the driver reference number, the file system ID and the size in 512-byte blocks,
// with four flag bytes before the element. The numbers are those PBHGetVInfo gives the volume (ioVDrvInfo, ioVDRefNum, ioVFSID), so the
// queue and the volume calls describe the same volumes. Floppy drives without a disk are at the end. The queue is made again each time it
// is asked for, in the same memory.

static const int kDrvQElSize = 16;
static const int kDrvQSlotSize = 4 + kDrvQElSize;   // the flag bytes come first
static const int kDrvQMaxDrives = 32;
static uint8_t* g_drvQueue;

static void putDriveQueueElement(uint8_t* slot, uint8_t locked, uint8_t inPlace, uint8_t sides, uint16_t type, SInt16 drive, SInt16 driver, uint64_t blocks)
{
	uint8_t* element = slot + 4;

	slot[0] = locked;                              // bit 7: the volume on the drive is locked
	slot[1] = inPlace;                             // 0: no disk, 1 or 2: a disk, 8: a disk that cannot be ejected
	slot[3] = sides;                               // bit 7: the disk is not single-sided
	putBE16(element + 4, type);                    // qType: 1 if the size is in dQDrvSz and dQDrvSz2, 0 if it is in dQDrvSz alone
	putBE16(element + 6, (uint16_t) drive);        // dQDrive
	putBE16(element + 8, (uint16_t) driver);       // dQRefNum
	putBE16(element + 10, 0);                      // dQFSID: HFS
	putBE16(element + 12, (uint16_t) blocks);      // dQDrvSz: the low word of the block count
	putBE16(element + 14, (uint16_t) (blocks >> 16));     // dQDrvSz2: the high word
}

extern "C" void* _FSGetDrvQHdr(void)
{
	std::lock_guard<std::mutex> lock(g_fcbLock);

	// (made again in the program's heap of records once one is installed, as the file control blocks are, the old block left as it is)
	if (g_drvQueue && !_RecordPtrInCurrentHeap(g_drvQueue))
		g_drvQueue = nullptr;
	if (!g_drvQueue)
		g_drvQueue = (uint8_t*) _RecordNewPtr(10 + kDrvQMaxDrives * kDrvQSlotSize);
	if (!g_drvQueue)
		return nullptr;
	memset(g_drvQueue, 0, 10 + kDrvQMaxDrives * kDrvQSlotSize);

	std::vector<FSVolume> volumes;
	uint8_t* slot = g_drvQueue + 10;
	size_t count = 0;

	if (!fsVolumeList(volumes))
		volumes.clear();
	for (const FSVolume& volume : volumes)
	{
		if (count == kDrvQMaxDrives - kClassicFloppyDrives)
			break;
		FSVolumeInfo info;
		memset(&info, 0, sizeof info);
		if (FSGetVolumeInfo(volume.vRefNum, 0, nullptr, kFSVolInfoSizes, &info,
			nullptr, nullptr) != noErr)
			info = FSVolumeInfo();

		const SInt16 drive = fsClassicDriveNumber(volume.vRefNum);
		FSVolumeRefNum inDrive;
		uint32_t blocks;
		if (drive < kClassicFirstDrive && fsClassicFloppyDrive(drive, &inDrive, &blocks))
			putDriveQueueElement(slot, 0x80, 2, blocks > 800 ? 0x80 : 0, 0, drive, kClassicFloppyDriverRefNum, blocks);
		else
			putDriveQueueElement(slot, volume.readOnly ? 0x80 : 0, 8, 0, 1, drive, kClassicDiskDriverRefNum, info.totalBytes / 512);
		slot += kDrvQSlotSize;
		count++;
	}
	for (SInt16 drive = 1; drive <= kClassicFloppyDrives; drive++)
	{
		FSVolumeRefNum inDrive;
		if (!fsClassicFloppyDrive(drive, &inDrive, nullptr) || inDrive)
			continue;
		putDriveQueueElement(slot, 0, 0, 0, 0, drive, kClassicFloppyDriverRefNum, 0);
		slot += kDrvQSlotSize;
		count++;
	}
	// the links, and the queue header: qFlags, qHead, qTail
	for (size_t i = 0; i < count; i++)
	{
		slot = g_drvQueue + 10 + i * kDrvQSlotSize;
		putBE32(i ? slot - kDrvQSlotSize + 4 : g_drvQueue + 2, (uint32_t) (uintptr_t) (slot + 4));
		putBE32(g_drvQueue + 6, (uint32_t) (uintptr_t) (slot + 4));
	}
	return g_drvQueue;
}

#else
void fcbForkOpened(FSIORefNum) {}
void fcbForkClosed(FSIORefNum) {}
#endif
