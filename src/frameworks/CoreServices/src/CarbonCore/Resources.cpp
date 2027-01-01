/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#include <CarbonCore/Resources.h>
#include <CarbonCore/LowMem.h>
#include <CarbonCore/MixedModeCallable.h>
#include <sys/xattr.h>
#include <CoreServices/FileManager.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFBundlePriv.h>
#include <CoreFoundation/CFURL.h>
#include <climits>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <limits>
#include <set>
#include <algorithm>
#include "FileManagerInternal.h"
#include "ResourcesImpl.h"

// Documentation:
// http://web.archive.org/web/20040603192835/http://developer.apple.com/documentation/Carbon/Reference/Resource_Manager/index.html
// https://developer.apple.com/library/archive/documentation/mac/pdf/MoreMacintoshToolbox.pdf

// Usage example:
// https://github.com/nathanday/ndalias/blob/master/Classes/NDResourceFork.m

static std::unordered_map<ResFileRefNum, Resources*> g_resources;

namespace
{
	// recursive: loading a compressed resource runs its decompressor, which the Resource Manager finds for itself
	class ResourcesLock
	{
	public:
		void lock()
		{
			m_mutex.lock();
			++m_depth;
		}

		void unlock()
		{
			--m_depth;
			m_mutex.unlock();
		}

		// Lets go of the lock, which the calling thread holds, however often it took it, and says how often that was
		unsigned release()
		{
			const unsigned depth = m_depth;
			for (unsigned i = 0; i < depth; i++)
				unlock();
			return depth;
		}

		void acquire(unsigned depth)
		{
			for (unsigned i = 0; i < depth; i++)
				lock();
		}

	private:
		std::recursive_mutex m_mutex;
		unsigned m_depth = 0;  // guarded by m_mutex
	};
}

static ResourcesLock g_resourcesLock;

// The resource chain: the open files the lookups search, topmost first. A file that is open but not in the chain
// (after DetachResourceFile) stays in g_resources only.
static std::vector<ResFileRefNum> g_chain;
// The application's own resource file (see ensureAppResourceFile), the anchor of the application-relative locations of
// InsertResourceFile.
static ResFileRefNum g_appResFile = kResFileNotOpened;

static Resources* g_currentResources = nullptr;
static ResFileRefNum g_currentResFile = kResFileNotOpened;
static ResFileRefNum g_nextRefNum = 1;

static OSErr g_lastError = noErr;

static void clearCaches();

// For the File Manager: the file that a Resource Manager reference number stands for. An open resource file is an open access path to
// that file as well (Inside Macintosh: More Macintosh Toolbox, Resource Manager; Files, PBGetFCBInfo), so the File Manager can describe it.
// A resource file that stands for the fork of another file (__ResourceFileStandsFor) is described as that file's resource fork, with
// the length of what was read; *forkLength is -1 for every other resource file, whose length is the length of its file.
bool _ResourceFileForRefNum(ResFileRefNum refNum, std::string* path, bool* resourceFork, SInt8* permissions, int64_t* forkLength)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (it == g_resources.end())
		return false;
	if (!it->second->standsFor().empty())
	{
		*path = it->second->standsFor();
		*resourceFork = true;
		*forkLength = (int64_t) it->second->forkLength();
	}
	else
	{
		*path = it->second->file();
		*resourceFork = it->second->isResourceFork();
		*forkLength = -1;
	}
	*permissions = it->second->openMode();
	return true;
}

bool _ResourceFileForkContents(ResFileRefNum refNum, std::vector<uint8_t>* contents)
{
	std::string file;
	bool resourceFork;
	{
		std::unique_lock<ResourcesLock> l(g_resourcesLock);
		auto it = g_resources.find(refNum);

		if (it == g_resources.end())
			return false;
		file = it->second->file();
		resourceFork = it->second->isResourceFork();
	}
	file = fsContentPath(file);
	if (resourceFork)
	{
		ssize_t size = ::getxattr(file.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
		if (size < 0)
			return false;
		contents->resize((size_t) size);
		return size == 0 || ::getxattr(file.c_str(), "com.apple.ResourceFork", contents->data(), (size_t) size, 0, 0) == size;
	}
	int fd = ::open(file.c_str(), O_RDONLY);
	if (fd < 0)
		return false;
	struct stat st;
	bool ok = ::fstat(fd, &st) == 0 && st.st_size >= 0;
	if (ok)
	{
		contents->resize((size_t) st.st_size);
		size_t done = 0;
		while (ok && done < contents->size())
		{
			ssize_t n = ::read(fd, contents->data() + done, contents->size() - done);
			if (n <= 0)
				ok = false;
			else
				done += (size_t) n;
		}
	}
	::close(fd);
	return ok;
}

// Private, for the launcher of classic programs: the open resource file refNum was read from a file that is not the program's own (the
// resource fork of an application can arrive as a sidecar file next to it or inside a MacBinary file, and the launcher opens a copy of
// it). An application finds out what its resource file is with PBGetFCBInfo on CurApRefNum (Inside Macintosh: Files) and expects the
// name and the folder of its own file, to open its data fork, so the File Manager describes the open file as the resource fork of
// path instead. resFNotFound for a reference number that is not an open resource file, paramErr for no path.
extern "C" OSErr __ResourceFileStandsFor(ResFileRefNum refNum, const char* path)
{
	if (!path || !*path)
		return paramErr;

	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (it == g_resources.end())
		return resFNotFound;
	it->second->setStandsFor(path);
	return noErr;
}

// The files of the chain in chain order, for the searches that cover the whole chain.
static std::vector<std::pair<ResFileRefNum, Resources*>> chainSnapshot()
{
	std::vector<std::pair<ResFileRefNum, Resources*>> rv;

	rv.reserve(g_chain.size());
	for (ResFileRefNum refNum : g_chain)
	{
		auto it = g_resources.find(refNum);
		if (it != g_resources.end())
			rv.emplace_back(refNum, it->second);
	}
	return rv;
}

static OSErr registerResourceFile(std::unique_ptr<Resources>& resources, ResFileRefNum& refNum, bool inChain = true);

// The Localized.rsrc of the preferred localization of a bundle's Resources directory that has one, opened with `open`.
template <typename Open>
static std::unique_ptr<Resources> openLocalizedResourceFile(CFBundleRef bundle, CFURLRef directory, Open open)
{
	std::unique_ptr<Resources> localized;
	CFArrayRef available = CFBundleCopyBundleLocalizations(bundle);
	CFArrayRef preferred = available ? CFBundleCopyPreferredLocalizationsFromArray(available) : nullptr;
	for (CFIndex index = 0; preferred && index < CFArrayGetCount(preferred) && !localized; ++index)
	{
		auto language = static_cast<CFStringRef>(CFArrayGetValueAtIndex(preferred, index));
		CFStringRef lprojName = CFStringCreateWithFormat(nullptr, nullptr, CFSTR("%@.lproj"), language);
		if (!lprojName)
			break;
		CFURLRef lproj = CFURLCreateCopyAppendingPathComponent(nullptr, directory, lprojName, true);
		CFRelease(lprojName);
		if (lproj)
		{
			CFURLRef resource = CFURLCreateCopyAppendingPathComponent(nullptr, lproj, CFSTR("Localized.rsrc"), false);
			CFRelease(lproj);
			localized = open(resource);
		}
	}
	if (preferred)
		CFRelease(preferred);
	if (available)
		CFRelease(available);
	return localized;
}

// The resource file of an application bundle: the Resource Manager has it open, and current, from the start (an
// application does not open its own 'name.rsrc' of the Resources directory). It is named after the executable, or
// after the bundle's name. Opened when the first call that reads resources is made; a program that is not in a
// bundle, or whose bundle has no such file, starts with no resource file open.
static std::mutex g_appResourceFileLock;
static std::atomic<bool> g_appResourceFileDone;
static thread_local bool g_openingAppResourceFile;

static void openAppResourceFile()
{
	CFBundleRef main = CFBundleGetMainBundle();
	CFURLRef directory = main ? CFBundleCopyResourcesDirectoryURL(main) : nullptr;

	if (!directory)
		return;

	static const CFStringRef keys[] = { CFSTR("CFBundleExecutable"), CFSTR("CFBundleName") };

	for (CFStringRef key : keys)
	{
		CFTypeRef value = CFBundleGetValueForInfoDictionaryKey(main, key);

		if (!value || CFGetTypeID(value) != CFStringGetTypeID() || CFStringGetLength((CFStringRef) value) == 0)
			continue;

		CFStringRef fileName = CFStringCreateWithFormat(nullptr, nullptr, CFSTR("%@.rsrc"), value);
		CFURLRef url = CFURLCreateCopyAppendingPathComponent(nullptr, directory, fileName, false);
		char path[PATH_MAX];
		FSRef ref;
		struct stat st;
		bool opened = false;

		if (url && CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path)) && stat(path, &st) == 0 &&
			S_ISREG(st.st_mode) && FSPathMakeRef((const UInt8*) path, &ref, nullptr) == noErr)
		{
			// 'name.rsrc' keeps its resources in the data fork
			HFSUniStr255 dataFork;
			FSGetDataForkName(&dataFork);
			ResFileRefNum refNum = kResFileNotOpened;

			if (FSOpenResourceFile(&ref, dataFork.length, dataFork.unicode, fsRdPerm, &refNum) == noErr)
			{
				{
					std::unique_lock<ResourcesLock> l(g_resourcesLock);
					g_appResFile = refNum;
				}
				UseResFile(refNum);
				opened = true;
			}
		}
		if (url)
			CFRelease(url);
		CFRelease(fileName);
		if (opened)
			break;
	}

	// The localized resources are part of the application's resources too, and come before the others (Bundle
	// Programming Guide, "Bundles and the Resource Manager"; a bundle with no other resource file has these only).
	// QUIRK: they take precedence for a type and ID that both files have. Not documented. Evidence: black-box
	// observation on macOS 26.7.3 x86_64 (tier 2).
	// Test: tests/src/carboncore_app_localized_resources.c
	std::unique_ptr<Resources> localized = openLocalizedResourceFile(main, directory,
		[](CFURLRef url) -> std::unique_ptr<Resources> {
			char path[PATH_MAX];
			bool hasPath = url && CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path));

			if (url)
				CFRelease(url);
			try
			{
				return hasPath ? std::make_unique<Resources>(path, fsRdPerm, false) : nullptr;
			}
			catch (OSErr)
			{
				return nullptr;
			}
		});
	if (localized)
	{
		ResFileRefNum refNum = kResFileNotOpened;
		{
			std::unique_lock<ResourcesLock> l(g_resourcesLock);
			auto global = g_resources.find(g_appResFile);

			if (global != g_resources.end())
				localized->addMissingResourcesFrom(*global->second);
			if (registerResourceFile(localized, refNum) == noErr)
				g_appResFile = refNum;
			else
				refNum = kResFileNotOpened;
		}
		if (refNum != kResFileNotOpened)
			UseResFile(refNum);
	}
	CFRelease(directory);
}

static void ensureAppResourceFile(bool preserveResError = false)
{
	// (the opening itself uses the calls that come here)
	if (g_appResourceFileDone || g_openingAppResourceFile)
		return;

	std::unique_lock<std::mutex> l(g_appResourceFileLock);

	if (!g_appResourceFileDone)
	{
		OSErr error = g_lastError;

		g_openingAppResourceFile = true;
		openAppResourceFile();
		if (preserveResError)
			g_lastError = error;
		g_openingAppResourceFile = false;
		g_appResourceFileDone = true;
	}
}

// Reads a resource prefix from one map without selecting the map or loading a handle.
// kResFileNotOpened selects the application's own map.
extern "C" Boolean _ResourceManagerReadResourcePrefix(ResFileRefNum refNum, ResType type, ResID id, UInt8* bytes, size_t length)
{
	if (refNum == kResFileNotOpened)
		ensureAppResourceFile(true);
	std::unique_lock<ResourcesLock> lock(g_resourcesLock);
	auto file = g_resources.find(refNum == kResFileNotOpened ? g_appResFile : refNum);
	if (file == g_resources.end())
		return false;
	auto& resources = file->second->data();
	auto matchingType = resources.find(type);
	if (matchingType == resources.end())
		return false;
	auto resource = matchingType->second.idMap.find(id);
	if (resource == matchingType->second.idMap.end() || resource->second->dataBacking.size() < length)
		return false;
	memcpy(bytes, resource->second->dataBacking.data(), length);
	return true;
}

// Like FSpOpenResFile, opens the resource fork (data-fork resource files are opened with
// FSOpenResourceFile and the data fork name), makes the file the current resource file and
// leaves the result in ResError().
ResFileRefNum FSOpenResFile(const FSRef* ref, SInt8 permissions)
{
	HFSUniStr255 forkName;
	FSGetResourceForkName(&forkName);

	ResFileRefNum refNum;
	OSErr err = FSOpenResourceFile(ref, forkName.length, forkName.unicode, permissions, &refNum);

	g_lastError = err;
	return err == noErr ? refNum : kResFileNotOpened;
}

// Called with g_resourcesLock held. The caller retains ownership if insertion fails.
static OSErr registerResourceFile(std::unique_ptr<Resources>& resources, ResFileRefNum& refNum, bool inChain)
{
	const auto maximum = std::numeric_limits<ResFileRefNum>::max();
	if (g_resources.size() >= static_cast<size_t>(maximum))
		return tmfoErr;

	while (g_resources.count(g_nextRefNum))
		g_nextRefNum = g_nextRefNum == maximum ? 1 : g_nextRefNum + 1;

	if (inChain && g_chain.size() == g_chain.capacity())
		g_chain.reserve(g_chain.size() * 2 + 1);
	g_resources.emplace(g_nextRefNum, resources.get());
	if (inChain)
		g_chain.insert(g_chain.begin(), g_nextRefNum);
	resources.release();
	refNum = g_nextRefNum;
	g_nextRefNum = g_nextRefNum == maximum ? 1 : g_nextRefNum + 1;
	clearCaches();
	return noErr;
}

// Should return eofErr if given fork doesn't exist / is empty
static OSErr openResourceFile(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, SInt8 permissions,
	ResFileRefNum* refNum, bool inChain)
{
	ensureAppResourceFile();
	bool resourceFork = false;

	if (forkNameLength != 0)
	{
		HFSUniStr255 rsrcForkName;
		FSGetResourceForkName(&rsrcForkName);

		if (rsrcForkName.length == forkNameLength && memcmp(forkName, rsrcForkName.unicode, 2 * forkNameLength) == 0)
			resourceFork = true;
	}

	try
	{
		char path[4096];

		OSErr rv = FSRefMakePath(ref, (UInt8*) path, sizeof(path) - 1);
		if (rv != noErr)
			throw rv;
		// Asking to write a file that may not be written fails at the open
		if (permissions >= fsWrPerm && ::access(path, W_OK) != 0)
			throw fsSpecError(errno);

		auto resources = std::make_unique<Resources>(path, permissions, resourceFork);
		{
			std::unique_lock<ResourcesLock> l(g_resourcesLock);
			*refNum = kResFileNotOpened;
			rv = registerResourceFile(resources, *refNum, inChain);
		}
		// The file becomes the current resource file, as with FSOpenResFile (macOS 10.14.4, i386; test: carbonlib_legacy_calls)
		if (rv == noErr && inChain)
			UseResFile(*refNum);
		g_lastError = rv;
		return rv;
	}
	catch (OSErr e)
	{
		*refNum = kResFileNotOpened;
		// QUIRK: the result is in ResError() too (eofErr for an empty fork), which is documented for the calls built on
		// this one only. Evidence: black-box observation on macOS 10.14.4 (tier 2).
		// Test: tests/src/resource_manager_written_on_close.c
		g_lastError = e;
		return e;
	}
}

OSErr FSOpenResourceFile(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, SInt8 permissions, ResFileRefNum* refNum)
{
	return openResourceFile(ref, forkNameLength, forkName, permissions, refNum, true);
}

struct BundleResourceFiles
{
	std::unique_ptr<Resources> global;
	std::unique_ptr<Resources> localized;
	OSErr error = resFNotFound;

	std::unique_ptr<Resources> open(CFURLRef url)
	{
		if (!url)
			return nullptr;

		char path[PATH_MAX];
		bool hasPath = CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(path), sizeof(path));
		CFRelease(url);
		if (!hasPath)
			return nullptr;

		try
		{
			return std::make_unique<Resources>(path, fsRdPerm, false);
		}
		catch (OSErr failure)
		{
			if (failure != fnfErr)
				error = failure;
			return nullptr;
		}
	}

	explicit BundleResourceFiles(CFBundleRef bundle)
	{
		// See Apple's Bundle Programming Guide, “Bundles and the Resource Manager”.
		CFURLRef directory = CFBundleCopyResourcesDirectoryURL(bundle);
		if (!directory)
			return;

		CFTypeRef executableName = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleExecutableKey);
		if (executableName && CFGetTypeID(executableName) == CFStringGetTypeID())
		{
			CFURLRef executable = CFURLCreateCopyAppendingPathComponent(
				nullptr, directory, static_cast<CFStringRef>(executableName), false);
			if (executable)
			{
				CFURLRef resource = CFURLCreateCopyAppendingPathExtension(nullptr, executable, CFSTR("rsrc"));
				CFRelease(executable);
				global = open(resource);
			}
		}

		localized = openLocalizedResourceFile(bundle, directory,
			[this](CFURLRef url) { return open(url); });
		CFRelease(directory);
	}
};

static void makeBundleResourceCurrent(ResFileRefNum refNum)
{
	g_currentResFile = refNum;
	g_currentResources = g_resources.at(refNum);
	g_lastError = noErr;
}

static CFBundleRefNum openBundleResourceMap(CFBundleRef bundle)
{
	try
	{
		ensureAppResourceFile();
		BundleResourceFiles files(bundle);
		if (files.localized && files.global)
		{
			// QUIRK: localized resources take precedence for duplicate type and ID pairs.
			// Evidence: public API observation on macOS 10.14.4 i386 (tier 2).
			// Test: carboncore_bundle_resource_maps.
			files.localized->addMissingResourcesFrom(*files.global);
		}

		auto& resources = files.localized ? files.localized : files.global;
		if (!resources)
			return kResFileNotOpened;

		std::unique_lock<ResourcesLock> lock(g_resourcesLock);
		ResFileRefNum refNum;
		if (registerResourceFile(resources, refNum) != noErr)
			return kResFileNotOpened;
		makeBundleResourceCurrent(refNum);
		return refNum;
	}
	catch (const std::bad_alloc&)
	{
		return kResFileNotOpened;
	}
}

static SInt32 openBundleResourceFiles(CFBundleRef bundle, CFBundleRefNum* globalRef, CFBundleRefNum* localizedRef)
{
	try
	{
		ensureAppResourceFile();
		BundleResourceFiles files(bundle);
		if (!files.global && !files.localized)
			return files.error;

		std::unique_lock<ResourcesLock> lock(g_resourcesLock);
		bool succeeded = false;
		auto openFile = [&](std::unique_ptr<Resources>& resource, CFBundleRefNum* result) {
			if (!resource)
				return;
			if (result)
			{
				ResFileRefNum refNum;
				OSErr status = registerResourceFile(resource, refNum);
				if (status != noErr)
				{
					files.error = status;
					return;
				}
				*result = refNum;
				makeBundleResourceCurrent(refNum);
			}
			succeeded = true;
		};
		openFile(files.global, globalRef);
		openFile(files.localized, localizedRef);
		return succeeded ? noErr : files.error;
	}
	catch (const std::bad_alloc&)
	{
		return (globalRef && *globalRef != kResFileNotOpened) ? noErr : memFullErr;
	}
}

static void closeBundleResourceMap(CFBundleRefNum refNum)
{
	if (refNum <= std::numeric_limits<ResFileRefNum>::max())
		CloseResFile(static_cast<ResFileRefNum>(refNum));
}

const _CFBundleResourceMapProvider* _DarlingCarbonCoreBundleResourceMapProvider(void)
{
	static const _CFBundleResourceMapProvider provider = {
		openBundleResourceMap, openBundleResourceFiles, closeBundleResourceMap
	};
	return &provider;
}

OSErr FSOpenResourceFileMapped(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, void** mappedData, ResFileRefNum* refNum)
{
	if (mappedData)
		*mappedData = nullptr;

	return FSOpenResourceFile(ref, forkNameLength, forkName, fsRdPerm, refNum);
}

// Mapped resource-fork SPI. Forks are not mapped here, so these report no resources.
OSErr RMNewMappedRefFromMappedFork(const void* forkData, UInt64 forkSize, RMMappedFileRef* mappedRef)
{
	if (mappedRef)
		*mappedRef = nullptr;
	return unimpErr;
}

ResourceCount RMGetResourceCount(RMMappedFileRef mappedRef, ResType type)
{
	return 0;
}

void* RMGetIndexedResource(RMMappedFileRef mappedRef, ResType type, ResourceIndex index, void** resourceData, ResID* resourceID, StringPtr resourceName)
{
	if (resourceData)
		*resourceData = nullptr;
	return nullptr;
}

UInt64 RMGetResourceSize(void* resource)
{
	return 0;
}

void RMDisposeMappedFileRef(RMMappedFileRef mappedRef)
{
}

OSErr ResError(void)
{
	return g_lastError;
}

// The ResErr low-memory global as a getter and a setter (Carbon's LowMem.h spelling, as LMSetMemErr is for MemErr): what ResError reports
// next, for code that stores the global itself.
SInt16 LMGetResErr(void)
{
	return g_lastError;
}

void LMSetResErr(SInt16 value)
{
	g_lastError = value;
}

// The content of a resource file without resources: a header of 256 bytes and a map of no types
static const size_t kEmptyResourceForkSize = 286;

static void makeEmptyResourceFork(uint8_t (&fork)[kEmptyResourceForkSize])
{
	memset(fork, 0, sizeof(fork));
	// header: offset of the data (256), offset of the map (256), length of the data (0), length of the map (30)
	fork[2] = 1;
	fork[6] = 1;
	fork[15] = 30;
	// the map: a copy of the header, then the next map, the file reference and the attributes (all 0), the
	// offset of the type list (28) and of the name list (30) from the start of the map, and the count of
	// types less one (-1)
	memcpy(fork + 256, fork, 16);
	fork[281] = 28;
	fork[283] = 30;
	fork[284] = fork[285] = 0xFF;
}

// Gives a file that has no resource fork the fork of a resource file without resources
static OSErr writeEmptyResourceFork(const char* named)
{
	const std::string content = fsContentPath(named);
	const char* path = content.c_str();
	if (getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0) >= 0)
		return noErr;

	uint8_t fork[kEmptyResourceForkSize];
	makeEmptyResourceFork(fork);
	if (setxattr(path, "com.apple.ResourceFork", fork, sizeof(fork), 0, 0) != 0)
		return ioErr;
	return noErr;
}

// Which fork a fork name stands for: no name is the data fork
static OSErr forkFromName(UniCharCount forkNameLength, const UniChar* forkName, bool& resourceFork)
{
	resourceFork = false;
	if (forkNameLength == 0)
		return noErr;
	if (!forkName)
		return paramErr;

	HFSUniStr255 rsrcForkName;
	FSGetResourceForkName(&rsrcForkName);
	if (rsrcForkName.length != forkNameLength || memcmp(forkName, rsrcForkName.unicode, 2 * forkNameLength) != 0)
		return errFSBadForkName;
	resourceFork = true;
	return noErr;
}

// Writes the empty resource map into the named fork of an existing file, which must not have data in it
static OSErr createResourceMapInFork(const char* named, bool resourceFork)
{
	const std::string content = fsContentPath(named);
	const char* path = content.c_str();
	struct stat st;
	if (::stat(path, &st) != 0)
		return errno == ENOENT ? fnfErr : ioErr;
	// macOS reports a directory, which has no forks to write, as a bad fork name
	if (S_ISDIR(st.st_mode))
		return errFSBadForkName;

	uint8_t fork[kEmptyResourceForkSize];
	makeEmptyResourceFork(fork);
	if (resourceFork)
	{
		if (getxattr(path, "com.apple.ResourceFork", NULL, 0, 0, 0) > 0)
			return errFSForkExists;
		if (setxattr(path, "com.apple.ResourceFork", fork, sizeof(fork), 0, 0) != 0)
			return errno == EACCES || errno == EPERM ? afpAccessDenied : ioErr;
		return noErr;
	}

	if (st.st_size > 0)
		return errFSForkExists;
	int fd = ::open(path, O_WRONLY);
	if (fd < 0)
		return errno == EACCES || errno == EPERM ? afpAccessDenied : ioErr;
	bool written = ::write(fd, fork, sizeof(fork)) == (ssize_t) sizeof(fork);
	::close(fd);
	return written ? noErr : ioErr;
}

// Creates the empty file `name` in `parentDir` and gives its path
static OSErr createNamedFile(const FSRef* parentDir, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, std::string& path)
{
	uint8_t parentPath[PATH_MAX];
	if (FSRefMakePath(parentDir, parentPath, sizeof(parentPath)) != noErr)
		return dirNFErr;

	CFStringRef nameString = CFStringCreateWithCharacters(nullptr, name, nameLength);
	char nameUTF8[PATH_MAX];
	Boolean converted = nameString && CFStringGetFileSystemRepresentation(nameString, nameUTF8, sizeof(nameUTF8));
	if (nameString)
		CFRelease(nameString);
	if (!converted)
	{
		return bdNamErr;
	}

	// The name is a single path component: a '/' in a File Manager name is stored as ':'.
	for (char* p = nameUTF8; *p; p++)
	{
		if (*p == '/')
			*p = ':';
	}
	// QUIRK: "." is reported as errFSBadForkName and ".." as bdNamErr.
	// Not documented. Evidence: black-box observation on macOS 27.0.1 (tier 2),
	// vd-upstream/mac-probes/v122-rescreate-probe.c.
	// Test: tests/src/file_manager_create_res_file.c
	if (strcmp(nameUTF8, ".") == 0)
	{
		return errFSBadForkName;
	}
	if (strcmp(nameUTF8, "..") == 0)
	{
		return bdNamErr;
	}

	path = std::string((const char*) parentPath) + "/" + nameUTF8;
	mode_t mode = 0644;
	if (catalogInfo && (whichInfo & kFSCatInfoPermissions))
		mode = catalogInfo->permissions.mode & 07777;

	int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, mode);
	if (fd < 0)
	{
		switch (errno)
		{
			case EEXIST: return dupFNErr;
			case ENOENT:
			case ENOTDIR: return dirNFErr;
			case EACCES:
			case EPERM: return afpAccessDenied; // as fsSpecError() (FileManager.cpp)
			case ENAMETOOLONG: return bdNamErr;
			default: return ioErr;
		}
	}
	if (catalogInfo && (whichInfo & kFSCatInfoPermissions))
		::fchmod(fd, mode); // not reduced by the umask, like FSSetCatalogInfo
	::close(fd);
	return noErr;
}

// The FSRef and the FSSpec of the new file, where the caller asked for them
static OSErr describeNewFile(const std::string& path, OSErr err, FSRef* newRef, FSSpecPtr newSpec)
{
	FSRef made;
	if (err == noErr && (newRef || newSpec))
		err = (OSErr) FSPathMakeRef((const uint8_t*) path.c_str(), &made, nullptr);
	if (err == noErr && newRef)
		*newRef = made;
	if (newSpec)
	{
		memset(newSpec, 0, sizeof(*newSpec));
		if (err == noErr)
			err = FSGetCatalogInfo(&made, kFSCatInfoNone, nullptr, nullptr, newSpec, nullptr);
	}
	return err;
}

// Creates an empty file named `name` in `parentDir` (its resource fork holds an empty resource map);
// the result is reported through ResError().
void FSCreateResFile(const FSRef* parentDir, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec)
{
	if (!parentDir || !name || nameLength == 0 || nameLength > 255)
	{
		g_lastError = paramErr;
		return;
	}

	std::string path;
	OSErr err = createNamedFile(parentDir, nameLength, name, whichInfo, catalogInfo, path);
	if (err != noErr)
	{
		g_lastError = err;
		return;
	}
	err = writeEmptyResourceFork(path.c_str());
	g_lastError = describeNewFile(path, err, newRef, newSpec);
}

// Like FSCreateResFile, with the resource map in the named fork (no name: the data fork) and the result as the
// return value. ResError() gives it too.
OSErr FSCreateResourceFile(const FSRef* parentDir, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo,
	UniCharCount forkNameLength, const UniChar* forkName, FSRef* newRef, FSSpecPtr newSpec)
{
	bool resourceFork;
	std::string path;
	OSErr err;

	if (nameLength == 0)
		err = errFSMissingName;
	else if (!parentDir || !name || nameLength > 255)
		err = paramErr;
	else
		err = forkFromName(forkNameLength, forkName, resourceFork);
	if (err == noErr)
		err = createNamedFile(parentDir, nameLength, name, whichInfo, catalogInfo, path);
	// QUIRK: an existing file gets the map in the named fork if that fork is empty, with noErr; dupFNErr only for a fork
	// with something in it (createResourceMapInFork says which). Not documented. Evidence: black-box observation on macOS
	// 10.14.4 and 27.3 (tier 2). Test: tests/src/resource_manager_written_on_close.c
	struct stat st;
	if (err == noErr || (err == dupFNErr && ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode)))
	{
		OSErr made = createResourceMapInFork(path.c_str(), resourceFork);
		err = describeNewFile(path, made == errFSForkExists ? dupFNErr : made, newRef, newSpec);
	}
	g_lastError = err;
	return err;
}

// Gives an existing file an empty resource map in the named fork
OSErr FSCreateResourceFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, UInt32 flags)
{
	uint8_t path[PATH_MAX];
	bool resourceFork;
	OSErr err;

	if (!ref || flags != 0)
		err = paramErr;
	else
		err = forkFromName(forkNameLength, forkName, resourceFork);
	if (err == noErr && FSRefMakePath(ref, path, sizeof(path)) != noErr)
		err = fnfErr;
	if (err == noErr)
		err = createResourceMapInFork((const char*) path, resourceFork);
	g_lastError = err;
	return err;
}

ResFileRefNum HomeResFile(Handle resource)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (resource)
	{
		for (auto const& [refNum, resources] : g_resources)
		{
			if (resources->dataByHandle(resource))
			{
				g_lastError = noErr;
				return refNum;
			}
		}
	}

	g_lastError = resNotFound;
	return kResFileNotOpened;
}

ResFileRefNum CurResFile(void)
{
	ensureAppResourceFile();
	return g_currentResFile;
}

void UseResFile(ResFileRefNum ref)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (ref == kResFileNotOpened)
	{
		g_currentResFile = ref;
		g_currentResources = nullptr;
		g_lastError = noErr;
		return;
	}

	if (auto it = g_resources.find(ref); it != g_resources.end())
	{
		g_currentResFile = ref;
		g_currentResources = it->second;
		g_lastError = noErr;
	}
	else
		g_lastError = resFNotFound;
}

// Resource chain management (Resource Manager reference: GetTopResourceFile, GetNextResourceFile, InsertResourceFile,
// DetachResourceFile, FSResourceFileAlreadyOpen).

OSErr GetTopResourceFile(ResFileRefNum* refNum)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!refNum)
		return paramErr;
	// The result is 0 ("no file") when there is none, which callers that do not look at the error rely on to end a
	// walk of the chain.
	if (g_chain.empty())
	{
		*refNum = 0;
		return resFNotFound;
	}
	*refNum = g_chain.front();
	return noErr;
}

OSErr GetNextResourceFile(ResFileRefNum curRefNum, ResFileRefNum* nextRefNum)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!nextRefNum)
		return paramErr;

	auto it = std::find(g_chain.begin(), g_chain.end(), curRefNum);

	if (it == g_chain.end())
	{
		*nextRefNum = 0;
		return resFNotFound;
	}
	// The end of the chain is a success that reports no file
	*nextRefNum = (++it == g_chain.end()) ? 0 : *it;
	return noErr;
}

OSErr InsertResourceFile(ResFileRefNum refNum, RsrcChainLocation where)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (g_resources.find(refNum) == g_resources.end())
		return resFNotFound;

	// QUIRK: kRsrcChainBelowSystemMap is refused with paramErr, like any other unknown location (the constant is
	// documented but not accepted). The file the call was made for stays where it was; the original also drops the
	// file from the Resource Manager on this error, which is not reproduced.
	// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (i386, x86_64) and macOS 26.7.3 (tier 2).
	// Test: tests/src/carboncore_resource_chain.c (InsertResourceFile with kRsrcChainBelowSystemMap)
	if (where != kRsrcChainBelowApplicationMap && where != kRsrcChainAboveApplicationMap && where != kRsrcChainAboveAllMaps)
		return paramErr;

	if (where != kRsrcChainAboveAllMaps)
	{
		if (refNum == g_appResFile)
			return noErr;

		// The locations relative to the application's resource map need that map in the chain
		if (std::find(g_chain.begin(), g_chain.end(), g_appResFile) == g_chain.end())
			return resFNotFound;
	}

	// Moving a file already in the chain removes it first
	g_chain.erase(std::remove(g_chain.begin(), g_chain.end(), refNum), g_chain.end());

	auto app = std::find(g_chain.begin(), g_chain.end(), g_appResFile);

	switch (where)
	{
		case kRsrcChainAboveAllMaps:
			g_chain.insert(g_chain.begin(), refNum);
			break;
		case kRsrcChainAboveApplicationMap:
			g_chain.insert(app, refNum);
			break;
		case kRsrcChainBelowApplicationMap:
			g_chain.insert(app + 1, refNum);
			break;
	}
	clearCaches();
	return noErr;
}

OSErr DetachResourceFile(ResFileRefNum refNum)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = std::find(g_chain.begin(), g_chain.end(), refNum);

	// QUIRK: a file that is not in the chain (a detached one included) gives resFNotFound, not the resNotFound that
	// the reference names.
	// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (i386, x86_64) and macOS 26.7.3 (tier 2).
	// Test: tests/src/carboncore_resource_chain.c (DetachResourceFile of a detached file)
	if (it == g_chain.end())
		return resFNotFound;

	g_chain.erase(it);
	clearCaches();
	return noErr;
}

Boolean FSResourceFileAlreadyOpen(const FSRef* resourceFileRef, Boolean* inChain, ResFileRefNum* refNum)
{
	ensureAppResourceFile();

	char path[4096];

	if (inChain)
		*inChain = false;
	if (refNum)
		*refNum = kResFileNotOpened;
	if (!resourceFileRef || FSRefMakePath(resourceFileRef, (UInt8*) path, sizeof(path) - 1) != noErr)
		return false;

	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	// A file in the chain wins over a detached instance of the same file
	for (ResFileRefNum candidate : g_chain)
	{
		auto it = g_resources.find(candidate);

		if (it != g_resources.end() && it->second->file() == path)
		{
			if (inChain)
				*inChain = true;
			if (refNum)
				*refNum = candidate;
			return true;
		}
	}
	for (auto const& [candidate, resources] : g_resources)
	{
		if (resources->file() == path)
		{
			if (refNum)
				*refNum = candidate;
			return true;
		}
	}
	return false;
}

void CloseResFile(ResFileRefNum refNum)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (g_currentResFile == refNum)
	{
		// Closing the current file makes the next file of the chain (the one opened before it) current, or none
		// when no file is left.
		ResFileRefNum next = kResFileNotOpened;
		auto inChain = std::find(g_chain.begin(), g_chain.end(), refNum);

		if (inChain != g_chain.end() && inChain + 1 != g_chain.end())
			next = *(inChain + 1);
		auto nextIt = g_resources.find(next);

		g_currentResFile = (nextIt != g_resources.end()) ? next : kResFileNotOpened;
		g_currentResources = (nextIt != g_resources.end()) ? nextIt->second : nullptr;
	}

	if (it != g_resources.end())
	{
		// Pending changes are written first (More Macintosh Toolbox, "CloseResFile")
		OSErr written = noErr;
		if (it->second->changed() && it->second->openMode() != fsRdPerm)
			written = it->second->save();
		delete it->second;
		g_resources.erase(it);
		g_chain.erase(std::remove(g_chain.begin(), g_chain.end(), refNum), g_chain.end());
		if (g_appResFile == refNum)
			g_appResFile = kResFileNotOpened;
		g_lastError = written;
		clearCaches();
	}
	else
		g_lastError = resFNotFound;
	if (g_lastError != resFNotFound)
	{
		l.unlock();
		_FSResourceFileClosed(refNum);
	}
}

static std::set<ResType> allTypesCache;
static std::set<ResType>& allTypes()
{
	std::set<ResType>& resTypes = allTypesCache;

	if (resTypes.empty())
	{
		for (auto const& [refNum, resources] : chainSnapshot())
		{
			for (auto const& [type, data] : resources->data())
				resTypes.insert(type);
		}
	}

	return resTypes;
}

ResourceCount CountTypes(void)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	std::set<ResType>& resTypes = allTypes();

	return resTypes.size();
}

ResourceCount Count1Types(void)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return 0;
	}

	g_lastError = noErr;
	return g_currentResources->data().size();
}

bool _ResourceStillThere(const Resources::ResourceData* resource, uint64_t serial, ResType type, Handle handle)
{
	for (auto const& [refNum, resources] : g_resources)
	{
		auto found = resources->data().find(type);
		if (found == resources->data().end())
			continue;
		for (auto const& one : found->second.resources)
		{
			if (one.get() != resource || one->serial != serial)
				continue;
			if (!handle)
				return true;
			auto mapped = resources->handleMap().find(handle);
			return mapped != resources->handleMap().end() && mapped->second == resource;
		}
	}
	return false;
}

static Resources::ResourceData* findResourceDataByHandle(Handle res, Resources** resOut = nullptr)
{
	for (auto const& [refNum, resources] : g_resources)
	{
		Resources::ResourceData* rv = resources->dataByHandle(res);
		if (rv)
		{
			if (resOut)
				*resOut = resources;
			return rv;
		}
	}

	g_lastError = resNotFound;
	return nullptr;
}

// The size the resource has in the file it is read from, which a change made since it was loaded does not
// touch. -1 when the handle is not a resource.
long GetResourceSizeOnDisk(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);
	if (!data)
		return -1;
	g_lastError = noErr;
	return (long) data->size();
}

// For a resource stored compressed both sizes are the unpacked one, which is what a program makes room for.
long GetMaxResourceSize(Handle res)
{
	return GetResourceSizeOnDisk(res);
}

// The heap never purges a resource block, so there is no purge warning procedure to install.
void SetResPurge(Boolean install)
{
	(void) install;
	g_lastError = noErr;
}

#if !__LP64__
long RsrcMapEntry(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);
	if (!data)
		return 0;
	g_lastError = noErr;
	return (long) data->mapEntry;
}
#endif

#if !__LP64__
Boolean FSpResourceFileAlreadyOpen(const FSSpec* resourceFile, Boolean* inChain, SInt16* refNum)
{
	FSRef ref;
	bool valid = resourceFile && FSpMakeFSRef(resourceFile, &ref) == noErr;
	return FSResourceFileAlreadyOpen(valid ? &ref : nullptr, inChain, refNum);
}

OSErr FSpOpenOrphanResFile(const FSSpec* spec, SignedByte permission, SInt16* refNum)
{
	if (!refNum)
		return g_lastError = paramErr;
	*refNum = kResFileNotOpened;

	FSRef ref;
	OSErr error = spec ? FSpMakeFSRef(spec, &ref) : (OSErr) paramErr;
	if (error != noErr)
		return g_lastError = error;

	HFSUniStr255 forkName;
	FSGetResourceForkName(&forkName);
	return openResourceFile(&ref, forkName.length, forkName.unicode, permission, refNum, false);
}

// The resource fork that a call of FSpOpenResFile, HOpenResFile, OpenRFPerm or OpenResFile finds open already (Inside Macintosh: More Macintosh
// Toolbox, Resource Manager): the calls give back its file reference number instead of opening the fork a second time, and do not make it the
// current resource file. Only a request for read-only access to a fork that was opened with other access gets an access path of its own. The
// lowest reference number of the matching forks, or kResFileNotOpened.
static ResFileRefNum openResourceForkOf(const FSRef* ref, SInt8 permission)
{
	char path[PATH_MAX];
	ResFileRefNum found = kResFileNotOpened;

	if (FSRefMakePath(ref, (UInt8*) path, sizeof(path)) != noErr)
		return kResFileNotOpened;

	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	for (auto const& [refNum, resources] : g_resources)
	{
		if (!resources->isResourceFork() || resources->file() != path)
			continue;
		if (permission == fsRdPerm && resources->openMode() != fsRdPerm)
			continue;
		if (found == kResFileNotOpened || refNum < found)
			found = refNum;
	}
	return found;
}

// The 32-bit calls that name a file by specification, or by directory ID and name. They give the result in
// ResError().
ResFileRefNum FSpOpenResFile(const FSSpec* spec, SInt8 permission)
{
	FSRef ref;
	if (!spec)
	{
		g_lastError = paramErr;
		return kResFileNotOpened;
	}
	OSStatus err = FSpMakeFSRef(spec, &ref);
	if (err == fnfErr)
	{
		// A file that is only its AppleDouble sidecar "._name" is a file with an empty data fork (FileManagerHFS.cpp): opening its resource
		// fork makes the empty data file, which the FSRef of the open resource file names.
		SInt16 fork;
		if (FSpOpenRF(spec, fsRdPerm, &fork) == noErr)
		{
			FSClose(fork);
			err = FSpMakeFSRef(spec, &ref);
		}
	}
	if (err != noErr)
	{
		g_lastError = (OSErr) err;
		return kResFileNotOpened;
	}
	ResFileRefNum open = openResourceForkOf(&ref, permission);
	if (open != kResFileNotOpened)
	{
		g_lastError = noErr;
		return open;
	}
	return FSOpenResFile(&ref, permission);
}

ResFileRefNum HOpenResFile(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission)
{
	FSSpec spec;
	OSErr err = FSMakeFSSpec(vRefNum, dirID, fileName, &spec);
	if (err != noErr)
	{
		g_lastError = err;
		return kResFileNotOpened;
	}
	return FSpOpenResFile(&spec, permission);
}


// Makes the file when it is not there, with the creator and file type, and gives it the resource fork of a
// resource file without resources (the 256 byte header and the 30 byte map of no types) so that it opens.
void FSpCreateResFile(const FSSpec* spec, OSType creator, OSType fileType, ScriptCode scriptTag)
{
	FSRef ref;
	char path[PATH_MAX];
	if (!spec)
	{
		g_lastError = paramErr;
		return;
	}
	OSStatus err = FSpMakeFSRef(spec, &ref);
	if (err == fnfErr)
		err = FSpCreate(spec, creator, fileType, scriptTag);
	if (err == noErr)
		err = FSpMakeFSRef(spec, &ref);
	if (err == noErr)
		err = FSRefMakePath(&ref, (UInt8*) path, sizeof(path));
	if (err == noErr)
		err = writeEmptyResourceFork(path);
	g_lastError = (OSErr) err;
}

void HCreateResFile(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName)
{
	FSSpec spec;
	OSErr err = FSMakeFSSpec(vRefNum, dirID, fileName, &spec);
	if (err != noErr && err != fnfErr)
	{
		g_lastError = err;
		return;
	}
	FSpCreateResFile(&spec, 0x3F3F3F3F, 0x3F3F3F3F, 0);
}

// CreateResFile and OpenResFile (Inside Macintosh: More Macintosh Toolbox, Resource Manager): the file is named in the default directory
// (volume 0, directory 0: the same as HCreateResFile and HOpenResFile with those), a new file gets the creator and type '????'
void CreateResFile(ConstStr255Param fileName)
{
	HCreateResFile(0, 0, fileName);
}

// The file is in the default directory, or in the root or working directory that vRefNum stands for (Inside Macintosh: More Macintosh
// Toolbox, Resource Manager)
ResFileRefNum OpenRFPerm(ConstStr255Param fileName, FSVolumeRefNum vRefNum, SInt8 permission)
{
	return HOpenResFile(vRefNum, 0, fileName, permission);
}

ResFileRefNum OpenResFile(ConstStr255Param fileName)
{
	return HOpenResFile(0, 0, fileName, 0);
}

#endif

ResAttributes GetResAttrs(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);

	if (!data)
		return 0;

	g_lastError = noErr;
	return data->attributes;
}

// QUIRK: each of the results may be NULL, and what is not a resource has the ID -1 (the documentation only says that ResError tells it).
// Observed on macOS 10.14.4 (i386), tier 2. Test: tests/src/carboncore_get_res_info.c
void GetResInfo(Handle res, ResID* resId, ResType* type, Str255 name)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);

	g_lastError = data ? noErr : resNotFound;
	if (resId)
		*resId = data ? data->id : -1;
	if (type)
		*type = data ? data->type : 0;
	if (name)
	{
		// Pascal string
		name[0] = data ? std::min<size_t>(255, data->name.length()) : 0;
		if (data)
			memcpy(name + 1, data->name.data(), name[0]);
	}
}

void SetResInfo(Handle res, ResID theID, ConstStr255Param name)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Resources* resources;
	auto data = findResourceDataByHandle(res, &resources);

	if (!data)
	{
		g_lastError = resNotFound;
		return;
	}

	g_lastError = noErr;
	if (data->id != theID)
	{
		auto it = resources->data().find(data->type);
		if (it != resources->data().end())
		{
			Resources::ResourceTypeData& rtd = it->second;
			rtd.idMap.erase(data->id);
			rtd.idMap.insert({ theID, data });
		}

		data->id = theID;
	}

	// Pascal string. QUIRK: a NULL name leaves the name as it is (the reference takes a string; black-box observation of
	// macOS 26.7.3, tier 2). Test: tests/src/resource_manager_null_name.c
	if (name)
		data->name = std::string((const char*) &name[1], name[0]);
	resources->markChanged();
}

void SetResAttrs(Handle res, ResAttributes attrs)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);

	if (!data)
	{
		g_lastError = resNotFound;
		return;
	}

	g_lastError = noErr;
	data->attributes = attrs;
	data->parent->markChanged();
}

void GetIndType(ResType* type, ResourceIndex index)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	std::set<ResType>& resTypes = allTypes();

	if (index < 1 || index > resTypes.size())
	{
		g_lastError = inputOutOfBounds;
		*type = 0;
		return;
	}

	auto it = resTypes.begin();
	std::advance(it, index-1);

	*type = *it;
	g_lastError = noErr;
}

void Get1IndType(ResType* type, ResourceIndex index)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		*type = 0;
		return;
	}

	auto it = g_currentResources->data().begin();
	if (index < 1 || index > g_currentResources->data().size())
	{
		g_lastError = inputOutOfBounds;
		*type = 0;
		return;
	}

	std::advance(it, index-1);

	*type = it->first;
	g_lastError = noErr;
}

static std::vector<Resources::ResourceData*> resourcesOfTypeCache;
static ResType resourcesOfTypeCacheType = -1;
static std::vector<Resources::ResourceData*>& resourcesOfType(ResType type)
{
	std::vector<Resources::ResourceData*>& rv = resourcesOfTypeCache;

	if (resourcesOfTypeCacheType != type)
	{
		rv.clear();
		for (auto const& [refNum, resources] : chainSnapshot())
		{
			auto it = resources->data().find(type);
			if (it == resources->data().end())
				continue;

			for (auto& d : it->second.resources)
				rv.push_back(d.get());
		}
		resourcesOfTypeCacheType = type;
	}

	return rv;
}

static std::unordered_map<ResID,Resources::ResourceData*> resourcesOfTypeMapCache;
static ResType resourcesOfTypeMapCacheType = -1;
static std::unordered_map<ResID,Resources::ResourceData*>& resourcesOfTypeMap(ResType type)
{
	std::unordered_map<ResID,Resources::ResourceData*>& rv = resourcesOfTypeMapCache;

	if (resourcesOfTypeMapCacheType != type)
	{
		rv.clear();
		for (auto const& [refNum, resources] : chainSnapshot())
		{
			auto it = resources->data().find(type);
			if (it == resources->data().end())
				continue;

			rv.insert(it->second.idMap.begin(), it->second.idMap.end());
		}

		resourcesOfTypeMapCacheType = type;
	}

	return rv;
}

// The Resource Manager ignores case when it compares resource names, but not diacritical marks (Inside Macintosh: More Macintosh Toolbox,
// "Resource Manager"), and of several names that are the same in this way the first one of the file is found, even when a later one is
// exactly the name. Observed on macOS 10.14.4 (i386 and x86_64) and 26.7.3, tier 2. Test: tests/src/carboncore_named_resource_case.c

// The Mac Roman letter, in upper case, that a character stands for: the ASCII letters, and the letters of the Latin alphabets
// that Mac Roman has in both cases.
static unsigned char macRomanUpper(unsigned char c)
{
	static const unsigned char pairs[][2] = {
		{ 0x8A, 0x80 }, { 0x8C, 0x81 }, { 0x8D, 0x82 }, { 0x8E, 0x83 }, { 0x96, 0x84 }, { 0x9A, 0x85 }, { 0x9F, 0x86 },
		{ 0x87, 0xE7 }, { 0x88, 0xCB }, { 0x89, 0xE5 }, { 0x8B, 0xCC }, { 0x8F, 0xE9 }, { 0x90, 0xE6 }, { 0x91, 0xE8 },
		{ 0x92, 0xEA }, { 0x93, 0xED }, { 0x94, 0xEB }, { 0x95, 0xEC }, { 0x97, 0xEE }, { 0x98, 0xF1 }, { 0x99, 0xEF },
		{ 0x9B, 0xCD }, { 0x9C, 0xF2 }, { 0x9D, 0xF4 }, { 0x9E, 0xF3 }, { 0xBE, 0xAE }, { 0xBF, 0xAF }, { 0xCF, 0xCE },
		{ 0xD8, 0xD9 }
	};

	if (c >= 'a' && c <= 'z')
		return c - 'a' + 'A';
	for (auto const& p : pairs)
	{
		if (p[0] == c)
			return p[1];
	}
	return c;
}

static bool namesEqualIgnoringCase(const std::string& a, const std::string& b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); i++)
	{
		if (macRomanUpper((unsigned char) a[i]) != macRomanUpper((unsigned char) b[i]))
			return false;
	}
	return true;
}

// The resource of a file with a type and a name, or a null pointer
static Resources::ResourceData* findNamedResource(Resources& file, ResType type, ConstStr255Param name)
{
	const std::string wanted((const char*) &name[1], name[0]);
	auto it = file.data().find(type);

	if (it == file.data().end())
		return nullptr;
	for (auto const& resource : it->second.resources)
	{
		if (namesEqualIgnoringCase(resource->name, wanted))
			return resource.get();
	}
	return nullptr;
}

ResourceCount CountResources(ResType type)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto& allRes = resourcesOfType(type);

	return allRes.size();
}

ResourceCount Count1Resources(ResType type)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	
	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return 0;
	}

	g_lastError = noErr;

	auto it = g_currentResources->data().find(type);
	if (it == g_currentResources->data().end())
		return 0;

	return it->second.resources.size();
}

// The handle of a resource that was found, with ResError() set
static Handle handleOf(Resources::ResourceData* resource)
{
	OSErr error;
	Handle h = resource->getHandle(error);  // the resource may be gone afterwards
	g_lastError = error;
	// QUIRK: a lookup that gives a handle leaves noErr in MemError() too, also when the resource had the handle already and
	// nothing was allocated. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2), with
	// SetResLoad(true) and SetResLoad(false). Test: tests/src/resource_manager_mem_error.c
	if (h)
		LMSetMemErr(noErr);
	return h;
}

Handle GetIndResource(ResType type, ResourceIndex index)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto& allRes = resourcesOfType(type);

	if (index < 1 || index > allRes.size())
	{
		g_lastError = resNotFound;
		return nullptr;
	}

	g_lastError = noErr;
	return handleOf(allRes[index-1]);
}

// The 'FOND' resource that follows the given one in the order GetIndResource counts them in (the resource chain, topmost file
// first), NULL after the last one. resNotFound for a handle that is not a 'FOND' resource.
Handle GetNextFOND(Handle fondHandle)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Resources::ResourceData* given = findResourceDataByHandle(fondHandle);

	if (!given || given->type != 'FOND')
	{
		g_lastError = resNotFound;
		return nullptr;
	}

	auto& all = resourcesOfType('FOND');
	auto it = std::find(all.begin(), all.end(), given);
	g_lastError = noErr;
	return it == all.end() || ++it == all.end() ? nullptr : handleOf(*it);
}

Handle Get1IndResource(ResType type, ResourceIndex index)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return nullptr;
	}

	auto it = g_currentResources->data().find(type);
	if (it == g_currentResources->data().end())
	{
		g_lastError = resNotFound;
		return nullptr;
	}

	if (index < 1 || index > it->second.resources.size())
	{
		g_lastError = resNotFound;
		return nullptr;
	}

	g_lastError = noErr;

	return handleOf(it->second.resources[index-1].get());
}

// Set by the classic launcher for its process (_ResourceManagerSetClassicLookupErrors): classic programs get the Resource Manager
// of the classic Mac OS.
static bool g_classicLookupErrors = false;

extern "C" void _ResourceManagerSetClassicLookupErrors(Boolean classic)
{
	g_classicLookupErrors = classic;
	Resources::setClassic(classic);
}

// The decompressor and the loader run code of the program, which only one thread may do at a time: the launcher makes the thread
// wait until no other runs any. It waits without g_resourcesLock, which the thread that runs code then may be waiting for.
static Resources::Decompressor g_classicDecompressor = nullptr;
static Resources::Loader g_classicLoader = nullptr;

static OSErr decompressUnlocked(SInt16 dcmpID, const uint8_t* packed, size_t packedLength, uint8_t* out, size_t outLength)
{
	const unsigned depth = g_resourcesLock.release();
	const OSErr error = g_classicDecompressor(dcmpID, packed, packedLength, out, outLength);
	g_resourcesLock.acquire(depth);
	return error;
}

// For the launcher of classic programs, which keeps resources of its own behind the Resource Manager's: what it writes into them is
// ordered against the Resource Manager's own reading and writing by this lock.
extern "C" void _ResourceManagerLock(void)
{
	g_resourcesLock.lock();
}

extern "C" void _ResourceManagerUnlock(void)
{
	g_resourcesLock.unlock();
}

// The launcher of classic programs runs the 68K code of the 'dcmp' resources
extern "C" void _ResourceManagerSetDecompressor(Resources::Decompressor decompressor)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	g_classicDecompressor = decompressor;
	Resources::setDecompressor(decompressor ? decompressUnlocked : nullptr);
}

static void loadUnlocked(Handle data)
{
	const unsigned depth = g_resourcesLock.release();
	g_classicLoader(data);
	g_resourcesLock.acquire(depth);
}

// The launcher of classic programs runs the routine that the program put in the check-load vector
extern "C" void _ResourceManagerSetLoader(Resources::Loader loader)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	g_classicLoader = loader;
	Resources::setLoader(loader ? loadUnlocked : nullptr);
}

// What ResError() reports when GetResource or Get1Resource finds nothing.
// Classic programs: resNotFound when the type is there without the ID, noErr when no file searched has the type (Inside Macintosh
// volume I, p. I-119, and More Macintosh Toolbox, pp. 1-73 and 1-74).
// QUIRK: for every other program it is noErr in both cases, so only the handle tells. Not documented: the Carbon Resource
// Manager reference describes the classic rule. Evidence: black-box observation on macOS 10.14.4 (x86_64, i386 for a missing
// type) and 27.3 (tier 2), with SetResLoad(true) and SetResLoad(false). The lookups by name and by index report resNotFound.
// Test: tests/src/resource_manager_lookup_errors.c
static OSErr typedLookupMiss(bool typePresent)
{
	return g_classicLookupErrors && typePresent ? resNotFound : noErr;
}

Handle GetResource(ResType type, ResID resId)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto& allRes = resourcesOfTypeMap(type);

	auto it = allRes.find(resId);
	if (it == allRes.end())
	{
		g_lastError = typedLookupMiss(!allRes.empty());
		return nullptr;
	}

	g_lastError = noErr;
	return handleOf(it->second);
}

Handle Get1Resource(ResType type, ResID resId)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return nullptr;
	}

	auto itType = g_currentResources->data().find(type);
	if (itType == g_currentResources->data().end())
	{
		g_lastError = typedLookupMiss(false);
		return nullptr;
	}

	auto it = itType->second.idMap.find(resId);
	if (it == itType->second.idMap.end())
	{
		g_lastError = typedLookupMiss(!itType->second.idMap.empty());
		return nullptr;
	}

	g_lastError = noErr;
	return handleOf(it->second);
}

Handle GetNamedResource(ResType type, ConstStr255Param name)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	for (auto const& [refNum, resources] : chainSnapshot())
	{
		if (Resources::ResourceData* found = findNamedResource(*resources, type, name))
		{
			g_lastError = noErr;
			return handleOf(found);
		}
	}
	g_lastError = resNotFound;
	return nullptr;
}

Handle Get1NamedResource(ResType type, ConstStr255Param name)
{
	ensureAppResourceFile();
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return nullptr;
	}

	Resources::ResourceData* found = findNamedResource(*g_currentResources, type, name);
	g_lastError = found ? noErr : resNotFound;
	return found ? handleOf(found) : nullptr;
}

ResFileAttributes GetResFileAttrs(ResFileRefNum refNum)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (it == g_resources.end())
	{
		g_lastError = resFNotFound;
		return 0;
	}

	g_lastError = noErr;
	// mapChanged: there is something that UpdateResFile or CloseResFile has to write
	ResFileAttributes attrs = it->second->attributes() & ~mapChanged;
	return it->second->changed() ? attrs | mapChanged : attrs;
}

void SetResFileAttrs(ResFileRefNum refNum, ResFileAttributes attrs)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (it == g_resources.end())
	{
		g_lastError = resFNotFound;
		return;
	}

	g_lastError = noErr;
	it->second->setAttributes(attrs & ~mapChanged);
	// a file marked with mapChanged is written; clearing the bit takes no pending change back
	if (attrs & mapChanged)
		it->second->markChanged();
}

void ChangedResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto data = findResourceDataByHandle(res);
	if (!data)
		return; // g_lastError is resNotFound

	data->dataChanged();
	data->attributes |= resChanged;
	data->parent->markChanged();
	g_lastError = noErr;
}

void SetResourceSize(Handle res, long size)
{
	if (res && !*res)
		ReallocateHandle(res, size);
	else
		SetHandleSize(res, size);
}

static void clearCaches()
{
	resourcesOfTypeMapCache.clear();
	resourcesOfTypeMapCacheType = -1;
	resourcesOfTypeCache.clear();
	resourcesOfTypeCacheType = -1;
	allTypesCache.clear();
}

void WriteResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Resources* resources;
	auto data = findResourceDataByHandle(res, &resources);

	if (!data)
	{
		g_lastError = resNotFound;
		return;
	}

	g_lastError = resources->save();
}

void UpdateResFile(ResFileRefNum refNum)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	auto it = g_resources.find(refNum);

	if (it == g_resources.end())
	{
		g_lastError = resFNotFound;
		return;
	}

	g_lastError = it->second->save();
}

// Reads the resource into its handle when the handle is empty: after SetResLoad(false) made the handle, or after the caller
// emptied it with EmptyHandle(). A handle that already holds its data is left alone. ResError() is noErr for a resource
// handle and resNotFound for any other handle (never a resource, detached, or NULL).
void LoadResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	Resources::ResourceData* rd = findResourceDataByHandle(res);
	if (!rd)
		return; // g_lastError is resNotFound

	g_lastError = rd->load() ? rd->unpackError() : resNotFound;
}

#if !__LP64__
ResErrUPP NewResErrUPP(ResErrProcPtr userRoutine) { return userRoutine; }
void DisposeResErrUPP(ResErrUPP userUPP) { (void) userUPP; }
void InvokeResErrUPP(OSErr thErr, ResErrUPP userUPP) { _MixedModeCallableProc(userUPP)(thErr); }
void MacLoadResource(Handle theResource) { LoadResource(theResource); }
#endif

void DetachResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Resources* resources;
	auto data = findResourceDataByHandle(res, &resources);

	if (!data)
		return; // g_lastError is resNotFound

	if (data->attributes & resChanged)
		data->dataChanged();
	data->releaseHandle(false);
	g_lastError = noErr;
}

void RemoveResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return;
	}

	if (!res)
	{
		g_lastError = rmvResFailed;
		return;
	}

	// A handle that is not a resource of the current file is left alone (Resource Manager Reference: rmvResFailed)
	g_lastError = g_currentResources->remove(res) ? noErr : rmvResFailed;
}

void ReleaseResource(Handle res)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Resources* resources;
	auto data = findResourceDataByHandle(res, &resources);

	if (!data)
		return; // g_lastError is resNotFound

	if (data->attributes & resChanged)
		data->dataChanged();
	data->releaseHandle(true);
	g_lastError = noErr;
}

void SetResLoad(Boolean load)
{
	Resources::setCreateHandles(load);
}

// The ResLoad low-memory global as a function (Carbon's LowMem.h spelling): true when GetResource reads the data, false
// after SetResLoad(false), when it hands out an empty handle.
Boolean LMGetResLoad(void)
{
	return Resources::createHandles();
}

void LMSetResLoad(Boolean value)
{
	SetResLoad(value);
}

// Darling has no classic System file. Keep its map number for the LowMem accessors.
static SInt16 g_sysMap = kSystemResFile;

SInt16 LMGetSysMap(void) { return g_sysMap; }
#if !__LP64__
void LMSetSysMap(SInt16 value) { g_sysMap = value; }
#endif

void AddResource(Handle data, ResType type, ResID resId, ConstStr255Param name)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return;
	}

	if (!data)
	{
		g_lastError = addResFailed;
		return;
	}

	auto existingData = findResourceDataByHandle(data);
	if (existingData != nullptr)
	{
		g_lastError = addResFailed;
		return;
	}

	// QUIRK: a NULL name is no name (the reference asks for an empty string; black-box observation of macOS 26.7.3,
	// tier 2). Test: tests/src/resource_manager_null_name.c
	std::string cname = name ? std::string((const char*) &name[1], name[0]) : std::string();
	g_currentResources->add(type, resId, cname.c_str(), data);
	// The Resource Manager reports a successful call in ResError, which the failure of an earlier one (a GetResource that found
	// nothing) must not leave behind.
	g_lastError = noErr;
}

void ReadPartialResource(Handle res, long offset, void* buffer, long count)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	Size resLen = 0;
	if (res)
		resLen = GetHandleSize(res);
	
	if (offset + count > resLen)
	{
		g_lastError = inputOutOfBounds;
		return;
	}

	memcpy(buffer, *res + offset, count);
	g_lastError = noErr;
}

void WritePartialResource(Handle res, long offset, const void* buffer, long count)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	if (!res)
	{
		g_lastError = resNotFound;
		return;
	}

	Resources* rr;
	auto existingData = findResourceDataByHandle(res, &rr);

	if (!existingData)
	{
		g_lastError = resNotFound;
		return;
	}

	g_lastError = noErr;
	if (offset + count > GetHandleSize(res))
	{
		SetHandleSize(res, offset+count);
		g_lastError = writingPastEnd;
	}

	memcpy(*res + offset, buffer, count);
	rr->save();
}

ResID UniqueID(ResType type)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);
	std::set<ResID> allIds;

	for (auto const& [refNum, resources] : chainSnapshot())
	{
		auto it = resources->data().find(type);
		if (it == resources->data().end())
		{
			g_lastError = noErr;
			return 128;
		}

		for (auto const& [id, rd] : it->second.idMap)
			allIds.insert(id);
	}

	for (ResID i = 128; i < std::numeric_limits<ResID>::max(); i++)
	{
		if (allIds.find(i) == allIds.end())
		{
			g_lastError = noErr;
			return i;
		}
	}
	return 0;
}

ResID Unique1ID(ResType type)
{
	std::unique_lock<ResourcesLock> l(g_resourcesLock);

	if (!g_currentResources)
	{
		g_lastError = resFNotFound;
		return 0;
	}

	auto it = g_currentResources->data().find(type);
	if (it == g_currentResources->data().end())
	{
		g_lastError = noErr;
		return 128;
	}

	for (ResID i = 128; i < std::numeric_limits<ResID>::max(); i++)
	{
		if (it->second.idMap.find(i) == it->second.idMap.end())
		{
			g_lastError = noErr;
			return i;
		}
	}
	return 0;
}
