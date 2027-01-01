/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <CarbonCore/Aliases.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>

// --- Alias records ---
//
// FSNewAlias remembers where an item is: its name, the volume it is on and its path, plus the
// creation dates and the directory flag when they are known. FSCopyAliasInfo reads that back
// without touching the file system. The record is a handle of the size GetAliasSize reports,
// starting with the user type and the record size as big-endian numbers, followed
// by a private layout.

#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/TextCommon.h>
#include <CoreFoundation/CoreFoundation.h>
#include "FileManagerInternal.h"
#include <sys/stat.h>
#include <unistd.h>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

const uint16_t kAliasVersion = 1;
const uint8_t kAliasHasInfo = 1;
const uint8_t kAliasIsDirectory = 2;
const uint8_t kAliasBootVolume = 4;

// What follows the 6 byte header of the record. The strings are UTF-8, one after the other:
// the target's name, the volume's name and the path.
struct AliasBody {
	uint16_t version;
	uint8_t flags;
	uint8_t reserved;
	UTCDateTime volumeCreateDate;
	UTCDateTime targetCreateDate;
	uint16_t targetNameLength;
	uint16_t volumeNameLength;
	uint16_t pathLength;
} __attribute__((packed));

const size_t kAliasHeaderSize = 6;

bool uniStrFromUTF8(const std::string& text, HFSUniStr255* out)
{
	CFStringRef string = CFStringCreateWithBytes(NULL, (const UInt8*) text.data(), text.size(), kCFStringEncodingUTF8, false);
	if (string == NULL)
		return false;
	out->length = (uint16_t) std::min<CFIndex>(CFStringGetLength(string), 255);
	CFStringGetCharacters(string, CFRangeMake(0, out->length), out->unicode);
	CFRelease(string);
	return true;
}

std::string utf8FromUniStr(const HFSUniStr255& name)
{
	CFStringRef string = CFStringCreateWithCharacters(NULL, name.unicode, name.length);
	if (string == NULL)
		return std::string();
	char buffer[255 * 4 + 1];
	std::string result;
	if (CFStringGetCString(string, buffer, sizeof buffer, kCFStringEncodingUTF8))
		result = buffer;
	CFRelease(string);
	return result;
}

// With missingLeaf (a UTF-8 HFS name) the target is an item of that name that the folder "target" does not have
OSErr makeAlias(const FSRef* target, bool withInfo, AliasHandle* inAlias, const char* missingLeaf = nullptr)
{
	if (inAlias == NULL)
		return paramErr;
	*inAlias = NULL;
	if (target == NULL)
		return paramErr;

	char path[PATH_MAX];
	OSStatus err = FSRefMakePath(target, (UInt8*) path, sizeof path);
	if (err != noErr)
		return err == fnfErr ? (OSErr) errFSBadFSRef : (OSErr) err;
	// The alias keeps the path with symbolic links resolved.
	char resolved[PATH_MAX];
	if (realpath(path, resolved) == NULL)
		return errFSBadFSRef;

	AliasBody body;
	memset(&body, 0, sizeof body);
	body.version = kAliasVersion;

	HFSUniStr255 targetName, volumeName;
	FSCatalogInfo catalog;
	FSVolumeInfo volume;
	FSRef resolvedRef;
	if (fsRefOfItem((const UInt8*) resolved, &resolvedRef, NULL) != noErr)
		return errFSBadFSRef;
	err = FSGetCatalogInfo(&resolvedRef, kFSCatInfoCreateDate | kFSCatInfoNodeFlags | kFSCatInfoVolume, &catalog, &targetName, NULL, NULL);
	if (err != noErr)
		return err;
	FSVolumeRefNum volumeRef = catalog.volume;
	if (FSGetVolumeInfo(volumeRef, 0, NULL, withInfo ? (kFSVolInfoCreateDate | kFSVolInfoFlags) : kFSVolInfoNone, &volume, &volumeName, NULL) != noErr)
		volumeName.length = 0;
	std::string missingName, missingPath;
	if (missingLeaf) {
		missingName = missingLeaf;
		missingPath = std::string(resolved);
		if (missingPath.back() != '/')
			missingPath += '/';
		for (char c : missingName)
			missingPath += c == '/' ? ':' : c;
		catalog.nodeFlags = 0;
		memset(&catalog.createDate, 0, sizeof catalog.createDate);
	}
	if (withInfo) {
		body.flags |= kAliasHasInfo;
		body.volumeCreateDate = volume.createDate;
		body.targetCreateDate = catalog.createDate;
		if (catalog.nodeFlags & kFSNodeIsDirectoryMask)
			body.flags |= kAliasIsDirectory;
		if (volume.flags & kFSVolFlagDefaultVolumeMask)
			body.flags |= kAliasBootVolume;
	}

	std::string name = missingLeaf ? missingName : utf8FromUniStr(targetName);
	std::string volumeNameText = utf8FromUniStr(volumeName);
	std::string pathText = missingLeaf ? missingPath : resolved;
	body.targetNameLength = (uint16_t) name.size();
	body.volumeNameLength = (uint16_t) volumeNameText.size();
	body.pathLength = (uint16_t) pathText.size();

	size_t size = kAliasHeaderSize + sizeof body + name.size() + volumeNameText.size() + pathText.size();
	if (size > 0xFFFF)
		return paramErr;
	// the handle is the program's to keep, store and dispose of: it is made in the heap of the records (MacRecordHeap.h)
	Handle handle = _RecordNewMMHandle(size);
	if (handle == NULL)
		return memFullErr;
	uint8_t* bytes = (uint8_t*) *handle;
	memset(bytes, 0, 4);
	bytes[4] = (uint8_t) (size >> 8);
	bytes[5] = (uint8_t) size;
	uint8_t* cursor = bytes + kAliasHeaderSize;
	memcpy(cursor, &body, sizeof body);
	cursor += sizeof body;
	memcpy(cursor, name.data(), name.size());
	cursor += name.size();
	memcpy(cursor, volumeNameText.data(), volumeNameText.size());
	cursor += volumeNameText.size();
	memcpy(cursor, pathText.data(), pathText.size());
	*inAlias = (AliasHandle) handle;
	return noErr;
}

// The parts of an alias record, or false when the handle holds something else.
bool parseAlias(AliasHandle alias, AliasBody* body, std::string* name, std::string* volume, std::string* path)
{
	if (alias == NULL || *alias == NULL)
		return false;
	// The size in the header is what the record holds; the handle may be larger.
	long handleSize = GetAliasSize(alias);
	const uint8_t* bytes = (const uint8_t*) *alias;
	if (handleSize < (long) (kAliasHeaderSize + sizeof *body))
		return false;
	memcpy(body, bytes + kAliasHeaderSize, sizeof *body);
	size_t strings = (size_t) body->targetNameLength + body->volumeNameLength + body->pathLength;
	if (body->version != kAliasVersion || kAliasHeaderSize + sizeof *body + strings > (size_t) handleSize)
		return false;
	const char* text = (const char*) bytes + kAliasHeaderSize + sizeof *body;
	name->assign(text, body->targetNameLength);
	volume->assign(text + body->targetNameLength, body->volumeNameLength);
	path->assign(text + body->targetNameLength + body->volumeNameLength, body->pathLength);
	return true;
}

struct ClassicAliasBody {
	std::string targetName;
	std::string carbonPath;
	std::string posixPath;
	int16_t levelsFrom;
	int16_t levelsTo;
};

static uint16_t aliasBE16(const uint8_t* bytes)
{
	return (uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
}

// Classic Mac OS writes Mac OS Roman, macOS the name so and the path in UTF-8, other writers UTF-8 for both. Mac OS Roman
// text that happens to be valid UTF-8 (rare, e.g. a curly apostrophe before an accented letter) is read as UTF-8.
static std::string utf8OfAliasText(const uint8_t* bytes, size_t length)
{
	return isUTF8(bytes, length) ? std::string((const char*)bytes, length) : hfsNameToUTF8(bytes, length);
}

// QUIRK: ResolveAlias accepts the opaque version-2 Alias Manager records made by
// classic Mac OS, including their relative from/to levels when the recorded volume
// and absolute path no longer exist. The public API treats AliasRecord as opaque.
// Evidence: the independently documented binary format and relative-level fields at
// https://mac-alias.readthedocs.io/en/stable/ (tier 1 public write-up).
// Test: carboncore_classic_alias_test.
bool parseClassicAlias(AliasHandle alias, ClassicAliasBody* out)
{
	if (!alias || !*alias || !out)
		return false;
	const uint8_t* bytes = (const uint8_t*)*alias;
	const Size handleSize = GetHandleSize((Handle)alias);
	if (handleSize < 150)
		return false;
	const uint16_t recordSize = aliasBE16(bytes + 4);
	if (recordSize < 150 || recordSize > (uint16_t)handleSize || aliasBE16(bytes + 6) != 2)
		return false;
	const size_t nameLength = bytes[50];
	if (nameLength > 63)
		return false;
	out->targetName = utf8OfAliasText(bytes + 51, nameLength);
	out->carbonPath.clear();
	out->posixPath.clear();
	out->levelsFrom = (int16_t)aliasBE16(bytes + 130);
	out->levelsTo = (int16_t)aliasBE16(bytes + 132);
	for (size_t offset = 150; offset + 4 <= recordSize; ) {
		const int16_t tag = (int16_t)aliasBE16(bytes + offset);
		const uint16_t length = aliasBE16(bytes + offset + 2);
		offset += 4;
		if (tag == -1)
			return length == 0;
		if (length > recordSize - offset)
			return false;
		if (tag == 2)
			out->carbonPath = utf8OfAliasText(bytes + offset, length);
		else if (tag == 18)
			out->posixPath.assign((const char*)bytes + offset, length);
		offset += ((size_t)length + 1) & ~(size_t)1;
		if (offset > recordSize)
			return false;
	}
	return true;
}

static bool resolveClassicPath(const std::string& path, FSRef* target)
{
	// zero bytes may end a stored path; one with more after it would cut the path short and name another item
	return !path.empty() && path.find_first_not_of('\0', path.find('\0')) == std::string::npos && fsRefOfItem((const UInt8*)path.c_str(), target, NULL) == noErr;
}

static std::vector<std::string> carbonPathComponents(const std::string& path)
{
	std::vector<std::string> parts;
	for (size_t offset = 0; offset <= path.size(); ) {
		size_t colon = path.find(':', offset);
		std::string part = path.substr(offset, colon == std::string::npos ? std::string::npos : colon - offset);
		// the mac_alias library writes a zero byte after the colons between the names
		if (!part.empty() && part[0] == '\0')
			part.erase(0, 1);
		if (!part.empty())
			parts.push_back(part);
		if (colon == std::string::npos)
			break;
		offset = colon + 1;
	}
	return parts;
}

static OSErr resolveClassicAlias(const FSRef* fromFile, const ClassicAliasBody& body, FSRef* target)
{
	const std::vector<std::string> parts = carbonPathComponents(body.carbonPath);
	// "Volume:" alone names the root of the volume
	if (parts.size() > 1 || (parts.size() == 1 && body.carbonPath.front() != ':' && body.carbonPath.find(':') != std::string::npos)) {
		FSVolume volume;
		if (fsVolumeByName(bsdNameOfHFSName(parts.front()), volume)) {
			std::string absolute = volume.mountPoint;
			for (size_t i = 1; i < parts.size(); i++)
				absolute += "/" + bsdNameOfHFSName(parts[i]);
			if (resolveClassicPath(absolute, target))
				return noErr;
		}
	}

	char sourceBytes[PATH_MAX];
	std::string source;
	if (fromFile && FSRefMakePath(fromFile, (UInt8*)sourceBytes, sizeof sourceBytes) == noErr)
		source = sourceBytes;
	if (!source.empty() && !body.posixPath.empty()) {
		FSVolume volume;
		if (fsVolumeForPath(source, volume)) {
			std::string absolute = volume.mountPoint;
			if (body.posixPath.front() != '/')
				absolute += '/';
			absolute += body.posixPath;
			if (resolveClassicPath(absolute, target))
				return noErr;
		}
	}

	if (!source.empty() && body.levelsFrom >= 0 && body.levelsTo >= 0) {
		std::string relative = source;
		for (int i = 0; i < body.levelsFrom; i++) {
			size_t slash = relative.find_last_of('/');
			if (slash == std::string::npos)
				return fnfErr;
			relative = slash == 0 ? std::string("/") : relative.substr(0, slash);
		}
		if (body.levelsTo > 0 && (size_t)body.levelsTo <= parts.size()) {
			for (size_t i = parts.size() - (size_t)body.levelsTo; i < parts.size(); i++)
				relative += (relative == "/" ? "" : "/") + bsdNameOfHFSName(parts[i]);
		} else if (body.levelsTo == 1 && !body.targetName.empty()) {
			relative += (relative == "/" ? "" : "/") + bsdNameOfHFSName(body.targetName);
		} else if (body.levelsTo != 0) {
			return fnfErr;
		}
		if (resolveClassicPath(relative, target))
			return noErr;
	}
	return fnfErr;
}

}

OSErr FSNewAlias(const FSRef* fromFile, const FSRef* target, AliasHandle* inAlias)
{
	// The alias holds the absolute path of the target, so the file it is made from has no effect.
	return makeAlias(target, true, inAlias);
}

OSErr FSNewAliasMinimal(const FSRef* target, AliasHandle* inAlias)
{
	return makeAlias(target, false, inAlias);
}

static OSErr newAliasUnicode(const FSRef* targetParentRef, UniCharCount targetNameLength, const UniChar* targetName,
	AliasHandle* inAlias, Boolean* isDirectory, bool withInfo)
{
	if (!inAlias)
		return paramErr;
	*inAlias = nullptr;

	FSRef target;
	OSStatus result = FSMakeFSRefUnicode(targetParentRef, targetNameLength, targetName, kTextEncodingUnknown, &target);
	// QUIRK: for a target that does not exist the alias is made all the same, and the result stays fnfErr. Observed with
	// FSNewAliasUnicode on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_alias_accessors.
	if (result == fnfErr && targetParentRef && targetName && targetNameLength && targetNameLength <= 255)
	{
		if (isDirectory)
			*isDirectory = false;
		char leaf[255 * 4 + 1];
		CFStringRef string = CFStringCreateWithCharacters(nullptr, targetName, targetNameLength);
		const bool converted = string && CFStringGetCString(string, leaf, sizeof leaf, kCFStringEncodingUTF8);
		if (string)
			CFRelease(string);
		if (converted)
		{
			const OSErr made = makeAlias(targetParentRef, withInfo, inAlias, leaf);
			return made != noErr ? made : (OSErr) fnfErr;
		}
	}
	if (result != noErr)
		return (OSErr) result;

	FSCatalogInfo info;
	if (isDirectory)
	{
		result = FSGetCatalogInfo(&target, kFSCatInfoNodeFlags, &info, nullptr, nullptr, nullptr);
		if (result != noErr)
			return (OSErr) result;
	}
	result = makeAlias(&target, withInfo, inAlias);
	if (result == noErr && isDirectory)
		*isDirectory = (info.nodeFlags & kFSNodeIsDirectoryMask) != 0;
	return (OSErr) result;
}

OSErr FSNewAliasUnicode(const FSRef* fromFile, const FSRef* targetParentRef, UniCharCount targetNameLength,
	const UniChar* targetName, AliasHandle* inAlias, Boolean* isDirectory)
{
	(void) fromFile;
	return newAliasUnicode(targetParentRef, targetNameLength, targetName, inAlias, isDirectory, true);
}

OSErr FSNewAliasMinimalUnicode(const FSRef* targetParentRef, UniCharCount targetNameLength, const UniChar* targetName,
	AliasHandle* inAlias, Boolean* isDirectory)
{
	return newAliasUnicode(targetParentRef, targetNameLength, targetName, inAlias, isDirectory, false);
}

OSStatus FSCopyAliasInfo(AliasHandle inAlias, HFSUniStr255* targetName, HFSUniStr255* volumeName,
	CFStringRef* pathString, FSAliasInfoBitmap* whichInfo, FSAliasInfo* info)
{
	AliasBody body;
	std::string name, volume, path;
	if (!parseAlias(inAlias, &body, &name, &volume, &path))
		return paramErr;

	if (targetName && !uniStrFromUTF8(name, targetName))
		return paramErr;
	if (volumeName && !uniStrFromUTF8(volume, volumeName))
		return paramErr;
	if (pathString)
		*pathString = CFStringCreateWithBytes(NULL, (const UInt8*) path.data(), path.size(), kCFStringEncodingUTF8, false);

	FSAliasInfoBitmap available = kFSAliasInfoNone;
	if (body.flags & kAliasHasInfo)
		available = kFSAliasInfoVolumeCreateDate | kFSAliasInfoTargetCreateDate | kFSAliasInfoIsDirectory | kFSAliasInfoVolumeFlags;
	if (whichInfo)
		*whichInfo = available;
	if (info) {
		memset(info, 0, sizeof *info);
		if (available) {
			info->volumeCreateDate = body.volumeCreateDate;
			info->targetCreateDate = body.targetCreateDate;
			info->isDirectory = (body.flags & kAliasIsDirectory) != 0;
			info->volumeIsBootVolume = (body.flags & kAliasBootVolume) != 0;
		}
	}
	return noErr;
}

// Finds the item an alias record remembers. The record holds the item's path, so it is found where it
// was (whether it was moved is not tracked).
OSErr FSResolveAlias(const FSRef* fromFile, AliasHandle alias, FSRef* target, Boolean* wasChanged)
{
	AliasBody body;
	std::string name, volume, path;

	if (wasChanged)
		*wasChanged = false;
	if (!target)
		return paramErr;
	if (parseAlias(alias, &body, &name, &volume, &path)) {
		OSStatus err = fsRefOfItem((const UInt8*) path.c_str(), target, NULL);
		return err == noErr ? (OSErr) noErr : (OSErr) fnfErr;
	}
	ClassicAliasBody classic;
	return parseClassicAlias(alias, &classic) ? resolveClassicAlias(fromFile, classic, target) : (OSErr)paramErr;
}

OSErr FSResolveAliasWithMountFlags(const FSRef* fromFile, AliasHandle inAlias, FSRef* target, Boolean* wasChanged,
	unsigned long mountFlags)
{
	// The alias resolver has no volume-mount service.
	(void) mountFlags;
	return FSResolveAlias(fromFile, inAlias, target, wasChanged);
}

OSErr FSFollowFinderAlias(FSRef* fromFile, AliasHandle alias, Boolean logon, FSRef* target, Boolean* wasChanged)
{
	(void) logon;
	return FSResolveAlias(fromFile, alias, target, wasChanged);
}

// Records the item again in an existing alias, which is how an alias is brought up to date
OSErr FSUpdateAlias(const FSRef* fromFile, const FSRef* target, AliasHandle alias, Boolean* wasChanged)
{
	AliasHandle fresh = NULL;
	if (wasChanged)
		*wasChanged = false;
	if (!target || !alias || !*alias || GetHandleSize((Handle) alias) < (Size) kAliasHeaderSize)
		return paramErr;
	OSErr err = makeAlias(target, true, &fresh);
	if (err != noErr)
		return err;
	SetAliasUserTypeWithPtr(*fresh, GetAliasUserTypeFromPtr(*alias));
	Size oldSize = GetAliasSize(alias), newSize = GetAliasSize(fresh);
	bool changed = oldSize != newSize || GetHandleSize((Handle) alias) < newSize
		|| memcmp(*alias, *fresh, (size_t) newSize) != 0;
	if (changed)
	{
		err = _RecordSetMMHandleSize((Handle) alias, (size_t) newSize) == 0 ? (OSErr) noErr : (OSErr) memFullErr;
		if (err == noErr)
			memcpy(*alias, *fresh, (size_t) newSize);
	}
	_RecordDisposeMMHandle((Handle) fresh);
	if (err == noErr && wasChanged)
		*wasChanged = changed;
	return err;
}

Size GetAliasSize(AliasHandle alias)
{
	return GetAliasSizeFromPtr(alias ? *alias : nullptr);
}

Size GetAliasSizeFromPtr(const AliasRecord* alias)
{
	return alias ? (Size) (((unsigned) alias->hidden[4] << 8) | alias->hidden[5]) : 0;
}

OSType GetAliasUserTypeFromPtr(const AliasRecord* alias)
{
	if (!alias)
		return 0;
	const UInt8* bytes = alias->hidden;
	return (UInt32) bytes[0] << 24 | (UInt32) bytes[1] << 16 | (UInt32) bytes[2] << 8 | bytes[3];
}

void SetAliasUserTypeWithPtr(AliasPtr alias, OSType userType)
{
	if (alias)
	{
		for (unsigned i = 0; i < 4; ++i)
			alias->hidden[i] = (UInt8) (userType >> (24 - 8 * i));
	}
}

OSType GetAliasUserType(AliasHandle alias)
{
	if (!alias || GetHandleSize((Handle) alias) < (Size) kAliasHeaderSize)
		return 0;
	return GetAliasUserTypeFromPtr(*alias);
}

void SetAliasUserType(AliasHandle alias, OSType userType)
{
	if (alias && GetHandleSize((Handle) alias) >= (Size) kAliasHeaderSize)
		SetAliasUserTypeWithPtr(*alias, userType);
}

// --- Alias files ---
//
// An alias file is a file whose Finder flags have the alias bit; it holds bookmark data, or (classic ones) has the
// alias record as its 'alis' resource with ID 0.
// A symbolic link counts as an alias file too, one whose target is the item the link names.

namespace {

const UInt16 kFinderAliasFlag = 0x8000;
const int kMaxAliasHops = 32;

bool pathOfRef(const FSRef* ref, std::string* path)
{
	char buffer[PATH_MAX];
	if (FSRefMakePath(ref, (UInt8*) buffer, sizeof buffer) != noErr)
		return false;
	path->assign(buffer);
	return true;
}

bool refIsFolder(const FSRef* ref)
{
	FSCatalogInfo info;
	if (FSGetCatalogInfo(ref, kFSCatInfoNodeFlags, &info, NULL, NULL, NULL) != noErr)
		return false;
	return (info.nodeFlags & kFSNodeIsDirectoryMask) != 0;
}

// Whether the item is an alias file and whether it is a symbolic link; a missing item is an error
OSErr aliasFileKind(const FSRef* ref, bool* isAlias, bool* isLink)
{
	std::string path;
	struct stat st;

	*isAlias = *isLink = false;
	if (!pathOfRef(ref, &path))
		return fnfErr;
	if (lstat(path.c_str(), &st) != 0)
		return fnfErr;
	if (S_ISLNK(st.st_mode))
	{
		*isAlias = *isLink = true;
		return noErr;
	}
	if (S_ISDIR(st.st_mode))
		return noErr;

	FSCatalogInfo info;
	OSErr err = FSGetCatalogInfo(ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL);
	if (err != noErr)
		return err;
	// the Finder flags of a file are the 2 bytes after the file type and the creator
	UInt16 flags;
	memcpy(&flags, &info.finderInfo[8], sizeof(flags));
	*isAlias = (flags & kFinderAliasFlag) != 0;
	return noErr;
}

// Follows one alias file. The target is made when the item the alias names exists; when it does not,
// the result is fnfErr and, for an alias file, missingPath says where the item was expected.
OSErr followAliasFile(const FSRef* ref, bool isLink, FSRef* target, std::string* missingPath)
{
	if (isLink)
	{
		std::string path;
		char resolved[PATH_MAX];
		if (!pathOfRef(ref, &path) || realpath(path.c_str(), resolved) == NULL)
			return fnfErr;
		return fsRefOfItem((const UInt8*) resolved, target, NULL) == noErr ? (OSErr) noErr : (OSErr) fnfErr;
	}

	// An alias file made by the Finder or CFURLWriteBookmarkDataToFile holds bookmark data
	std::string aliasPath;
	if (!pathOfRef(ref, &aliasPath))
		return fnfErr;
	CFURLRef fileURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) aliasPath.c_str(), aliasPath.size(), false);
	CFDataRef bookmark = fileURL ? CFURLCreateBookmarkDataFromFile(NULL, fileURL, NULL) : NULL;
	if (fileURL)
		CFRelease(fileURL);
	if (bookmark)
	{
		CFURLRef url = CFURLCreateByResolvingBookmarkData(NULL, bookmark, 0, NULL, NULL, NULL, NULL);
		CFRelease(bookmark);
		if (url == NULL)
			return fnfErr;
		Boolean made = CFURLGetFSRef(url, target);
		CFRelease(url);
		return made ? (OSErr) noErr : (OSErr) fnfErr;
	}

	// The alias record is the 'alis' resource 0 of the file
	HFSUniStr255 forkName;
	ResFileRefNum refNum;
	ResFileRefNum saved = CurResFile();

	FSGetResourceForkName(&forkName);
	OSErr err = FSOpenResourceFile(ref, forkName.length, forkName.unicode, fsRdPerm, &refNum);
	if (err != noErr)
		return eofErr;
	Handle record = Get1Resource('alis', 0);
	if (record == NULL)
	{
		CloseResFile(refNum);
		UseResFile(saved);
		// QUIRK: an alias file with no 'alis' resource 0 gives -1, not resNotFound. Not documented.
		// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2).
		// Test: tests/src/carboncore_resolve_alias_file.c (resolve_alias_file_quirk_no_alias_resource)
		return (OSErr) -1;
	}
	DetachResource(record);
	CloseResFile(refNum);
	UseResFile(saved);

	Boolean changed;
	err = FSResolveAlias(ref, (AliasHandle) record, target, &changed);
	if (err != noErr && missingPath)
	{
		CFStringRef pathString = NULL;
		if (FSCopyAliasInfo((AliasHandle) record, NULL, NULL, &pathString, NULL, NULL) == noErr && pathString)
		{
			char buffer[PATH_MAX];
			if (CFStringGetCString(pathString, buffer, sizeof buffer, kCFStringEncodingUTF8))
				missingPath->assign(buffer);
			CFRelease(pathString);
		}
	}
	DisposeHandle(record);
	return err;
}

// The resolution of FSResolveAliasFile and of its FSSpec forms. missingPath is set when the last alias
// file followed named an item that does not exist.
OSErr resolveAliasFiles(FSRef* theRef, Boolean chains, Boolean* targetIsFolder, Boolean* wasAliased, std::string* missingPath)
{
	if (targetIsFolder == NULL || wasAliased == NULL)
		return paramErr;

	FSRef current = *theRef;
	bool aliased = false;
	for (int hop = 0; ; hop++)
	{
		bool isAlias, isLink;
		OSErr err = aliasFileKind(&current, &isAlias, &isLink);
		if (err != noErr)
			return err;
		if (!isAlias)
			break;
		if (hop >= kMaxAliasHops)
		{
			*targetIsFolder = false;
			*wasAliased = aliased;
			return fnfErr;
		}

		FSRef next;
		err = followAliasFile(&current, isLink, &next, missingPath);
		if (err != noErr)
		{
			*targetIsFolder = false;
			// QUIRK: a symbolic link whose target is missing counts as followed (wasAliased is true), the
			// alias file whose target is missing does not. Not documented. Evidence: black-box observation
			// on macOS 10.14.4 i386 (tier 2).
			// Test: tests/src/carboncore_resolve_alias_file.c (resolve_alias_file_quirk_dangling_link_counts)
			*wasAliased = aliased || isLink;
			return err == fnfErr || err == eofErr || err == -1 ? err : (OSErr) fnfErr;
		}
		current = next;
		aliased = true;
		if (!chains)
			break;
	}
	*theRef = current;
	*targetIsFolder = refIsFolder(&current);
	*wasAliased = aliased;
	return noErr;
}

}

OSErr FSIsAliasFile(const FSRef* fileRef, Boolean* aliasFileFlag, Boolean* folderFlag)
{
	bool isAlias, isLink;

	if (fileRef == NULL || aliasFileFlag == NULL || folderFlag == NULL)
		return paramErr;
	OSErr err = aliasFileKind(fileRef, &isAlias, &isLink);
	if (err != noErr)
		return err;
	*aliasFileFlag = isAlias;
	*folderFlag = !isAlias && refIsFolder(fileRef);
	return noErr;
}

OSErr FSResolveAliasFileWithMountFlags(FSRef* theRef, Boolean resolveAliasChains, Boolean* targetIsFolder,
	Boolean* wasAliased, unsigned long mountFlags)
{
	// No volume is ever mounted to find an alias target, so the flags have no effect
	(void) mountFlags;
	if (theRef == NULL)
		return paramErr;
	return resolveAliasFiles(theRef, resolveAliasChains, targetIsFolder, wasAliased, NULL);
}

OSErr FSResolveAliasFile(FSRef* theRef, Boolean resolveAliasChains, Boolean* targetIsFolder, Boolean* wasAliased)
{
	return FSResolveAliasFileWithMountFlags(theRef, resolveAliasChains, targetIsFolder, wasAliased, 0);
}

// --- Matching ---

// The only search is FSResolveAlias's: the recorded path, and the relative one of a classic record. Nothing
// exhaustive or multiple-volume is searched and nothing mounted, so there is at most one match.
//
// QUIRK: observed by black-box test on macOS 10.14.4 and 26.7.3 (tier 2) with an item at its recorded path:
// the call needs kARMSearch or kARMSearchMore, kARMSearchRelFirst alone is paramErr and nothing is written; the
// filter is not called for that match; needsUpdate may be NULL and is false on 10.14.4, also when a file has
// taken the place of a folder (26.7.3 reports true; the older behaviour is followed). A target that is gone is
// fnfErr with a count of 0.
// Test: tests/src/carboncore_match_alias.c
OSStatus FSMatchAliasBulk(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, FSAliasFilterProcPtr aliasFilter, void* yourDataPtr)
{
	if (inAlias == NULL || aliasCount == NULL || aliasList == NULL || !(rulesMask & (kARMSearch | kARMSearchMore)))
		return paramErr;
	if (*aliasCount < 1)
	{
		*aliasCount = 0;
		return paramErr;
	}
	*aliasCount = 0;
	if (needsUpdate != NULL)
		*needsUpdate = false;

	FSRef match;
	Boolean changed;
	OSErr err = FSResolveAlias(fromFile, inAlias, &match, &changed);
	if (err != noErr)
		return err;
	aliasList[0] = match;
	*aliasCount = 1;
	return noErr;
}

#ifndef __LP64__
#include <CarbonCore/Aliases.h>

AliasFilterUPP NewAliasFilterUPP(AliasFilterProcPtr userRoutine) { return userRoutine; }
void DisposeAliasFilterUPP(AliasFilterUPP userUPP) { (void) userUPP; }
Boolean InvokeAliasFilterUPP(CInfoPBPtr cpbPtr, Boolean* quitFlag, Ptr myDataPtr, AliasFilterUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(cpbPtr, quitFlag, myDataPtr);
}

OSErr FSMatchAlias(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr)
{
	// The shared search returns the direct match. There are no additional candidates to filter.
	(void) aliasFilter;
	(void) yourDataPtr;
	return (OSErr) FSMatchAliasBulk(fromFile, rulesMask, inAlias, aliasCount, aliasList, needsUpdate, nullptr, nullptr);
}

OSErr FSMatchAliasNoUI(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr)
{
	return FSMatchAlias(fromFile, rulesMask | kARMNoUI, inAlias, aliasCount, aliasList, needsUpdate, aliasFilter, yourDataPtr);
}

#ifdef __cplusplus
extern "C"
#endif
OSErr NewAlias(
    const FSSpec* fromFile,
    const FSSpec* target,
    AliasHandle* result)
{
    if (!result)
        return paramErr;

    *result=0;

    if (!target)
        return paramErr;

    FSRef targetRef;
    OSErr err=FSpMakeFSRef(target,&targetRef);

    if (err!=noErr)
        return err;

    FSRef fromRef;
    const FSRef* origin=0;

    if (fromFile) {
        err=FSpMakeFSRef(fromFile,&fromRef);

        if (err!=noErr)
            return err;

        origin=&fromRef;
    }

    return FSNewAlias(origin,&targetRef,result);
}


// The same alias calls on file specifications and on HFS paths. An HFS path starts with the volume's name
// and has colons between the names.
static OSErr aliasTargetPath(const FSSpec* spec, FSRef* ref)
{
    return FSpMakeFSRef(spec, ref);
}

OSErr NewAliasMinimal(const FSSpec* target, AliasHandle* alias)
{
    if (!alias)
        return paramErr;
    *alias = 0;
    if (!target)
        return paramErr;
    FSRef ref;
    OSErr err = aliasTargetPath(target, &ref);
    return err != noErr ? err : FSNewAliasMinimal(&ref, alias);
}

OSErr NewAliasMinimalFromFullPath(short fullPathLength, const void* fullPath, ConstStr32Param zoneName,
    ConstStr31Param serverName, AliasHandle* alias)
{
    if (!alias)
        return paramErr;
    *alias = 0;
    if (!fullPath || fullPathLength <= 0)
        return paramErr;

    std::string hfs = utf8OfAliasText((const uint8_t*) fullPath, (size_t) fullPathLength);
    size_t colon = hfs.find(':');
    // The volume comes first; Darling has the one, named like the startup volume
    std::string rest = colon == std::string::npos ? std::string() : hfs.substr(colon + 1);
    std::string path = "/";
    size_t pos = 0;
    while (pos < rest.size())
    {
        size_t next = rest.find(':', pos);
        std::string part = rest.substr(pos, next == std::string::npos ? std::string::npos : next - pos);
        if (!part.empty())
            path += (path.back() == '/' ? "" : "/") + bsdNameOfHFSName(part);
        if (next == std::string::npos)
            break;
        pos = next + 1;
    }
    FSRef ref;
    if (!resolveClassicPath(path, &ref))
        return fnfErr;
    return FSNewAliasMinimal(&ref, alias);
}

// What ResolveAlias finds, for an alias that a Finder alias file holds. The alias record is not updated (Inside Macintosh: Files,
// "Alias Manager"): wasChanged only says whether it could be.
OSErr FollowFinderAlias(const FSSpec* fromFile, AliasHandle alias, Boolean logon, FSSpec* target, Boolean* wasChanged)
{
	(void) logon;
	return ResolveAlias(fromFile, alias, target, wasChanged);
}

// The FSSpec form of FSUpdateAlias (Inside Macintosh: Files, "Alias Manager"): the record is made again from the target.
OSErr UpdateAlias(const FSSpec* fromFile, const FSSpec* target, AliasHandle alias, Boolean* wasChanged)
{
	FSRef targetRef, fromRef;
	if (wasChanged)
		*wasChanged = false;
	if (!target)
		return paramErr;
	OSErr err = FSpMakeFSRef(target, &targetRef);
	if (err == noErr && fromFile)
		err = FSpMakeFSRef(fromFile, &fromRef);
	return err != noErr ? err : FSUpdateAlias(fromFile ? &fromRef : nullptr, &targetRef, alias, wasChanged);
}

OSErr ResolveAlias(const FSSpec* fromFile, AliasHandle alias, FSSpec* target, Boolean* wasChanged)
{
    FSRef targetRef;
    if (!target)
        return paramErr;
	FSRef sourceRef;
	const FSRef* source = NULL;
	if (fromFile) {
		OSErr sourceErr = FSpMakeFSRef(fromFile, &sourceRef);
		if (sourceErr != noErr)
			return sourceErr;
		source = &sourceRef;
	}
    OSErr err = FSResolveAlias(source, alias, &targetRef, wasChanged);
    if (err != noErr)
        return err;
    return FSGetCatalogInfo(&targetRef, kFSCatInfoNone, NULL, NULL, target, NULL);
}

OSErr ResolveAliasWithMountFlags(const FSSpec* fromFile, AliasHandle alias, FSSpec* target, Boolean* wasChanged,
	unsigned long mountFlags)
{
	(void) mountFlags;
	return ResolveAlias(fromFile, alias, target, wasChanged);
}

// The classic match: FSMatchAliasBulk with file specifications. The filter is not called for the one match
// (see FSMatchAliasBulk), so it is not passed on.
OSErr MatchAlias(const FSSpec* fromFile, unsigned long rulesMask, AliasHandle alias, short* aliasCount,
	FSSpecArrayPtr aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr)
{
	(void) aliasFilter;
	(void) yourDataPtr;
	if (!aliasCount || !aliasList)
		return paramErr;

	FSRef fromRef;
	if (fromFile)
	{
		OSErr err = FSpMakeFSRef(fromFile, &fromRef);
		if (err != noErr)
			return err;
	}

	FSRef match;
	OSStatus status = FSMatchAliasBulk(fromFile ? &fromRef : NULL, rulesMask, alias, aliasCount, &match, needsUpdate, NULL, NULL);
	if (status != noErr)
		return (OSErr) status;
	return FSGetCatalogInfo(&match, kFSCatInfoNone, NULL, NULL, &aliasList[0], NULL);
}

OSErr MatchAliasNoUI(const FSSpec* fromFile, unsigned long rulesMask, AliasHandle alias, short* aliasCount,
	FSSpecArrayPtr aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr)
{
	return MatchAlias(fromFile, rulesMask | kARMNoUI, alias, aliasCount, aliasList, needsUpdate, aliasFilter, yourDataPtr);
}

// QUIRK: the names of the parent folders, of the server and of the zone are empty. Not documented (the Alias
// Manager reference describes parent names). Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2);
// an index below asiZoneName is paramErr and leaves the string alone.
// Test: tests/src/carboncore_alias_info.c
OSErr GetAliasInfo(const AliasHandle alias, AliasInfoType index, Str63 theString)
{
	HFSUniStr255 targetName, volumeName;
	if (index < asiZoneName || !theString
		|| FSCopyAliasInfo(alias, &targetName, &volumeName, NULL, NULL, NULL) != noErr)
		return paramErr;

	std::string text;
	if (index == asiAliasName)
		text = utf8ToHFSName(utf8FromUniStr(targetName));
	else if (index == asiVolumeName)
		text = utf8ToHFSName(utf8FromUniStr(volumeName));

	theString[0] = (unsigned char) std::min<size_t>(text.size(), 63);
	memcpy(theString + 1, text.data(), theString[0]);
	return noErr;
}

OSErr IsAliasFile(const FSSpec* fileFSSpec, Boolean* aliasFileFlag, Boolean* folderFlag)
{
	FSRef ref;
	if (fileFSSpec == NULL)
		return paramErr;
	OSErr err = FSpMakeFSRef(fileFSSpec, &ref);
	if (err != noErr)
		return err;
	return FSIsAliasFile(&ref, aliasFileFlag, folderFlag);
}

OSErr ResolveAliasFileWithMountFlags(FSSpec* theSpec, Boolean resolveAliasChains, Boolean* targetIsFolder,
	Boolean* wasAliased, unsigned long mountFlags)
{
	FSRef ref;
	std::string missing;

	(void) mountFlags;
	if (theSpec == NULL || targetIsFolder == NULL || wasAliased == NULL)
		return paramErr;
	OSErr err = FSpMakeFSRef(theSpec, &ref);
	if (err != noErr)
		return err;
	err = resolveAliasFiles(&ref, resolveAliasChains, targetIsFolder, wasAliased, &missing);
	if (err == noErr)
		return FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, theSpec, NULL);
	// QUIRK: when the item an alias file names is missing the FSSpec is changed to name that missing item,
	// and the error is still fnfErr. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2).
	// Test: tests/src/carboncore_resolve_alias_file.c (resolve_alias_file_quirk_missing_target_spec)
	if (err == fnfErr && !missing.empty())
	{
		FSSpec named;
		if (fsSpecForPath(missing, &named) == noErr)
			*theSpec = named;
	}
	return err;
}

OSErr ResolveAliasFile(FSSpec* theSpec, Boolean resolveAliasChains, Boolean* targetIsFolder, Boolean* wasAliased)
{
	return ResolveAliasFileWithMountFlags(theSpec, resolveAliasChains, targetIsFolder, wasAliased, 0);
}

OSErr ResolveAliasFileWithMountFlagsNoUI(FSSpec* theSpec, Boolean resolveAliasChains, Boolean* targetIsFolder,
	Boolean* wasAliased, unsigned long mountFlags)
{
	return ResolveAliasFileWithMountFlags(theSpec, resolveAliasChains, targetIsFolder, wasAliased, mountFlags | kResolveAliasFileNoUI);
}

#endif
