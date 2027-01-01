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

#include <CarbonCore/MixedModeCallable.h>
#include <cstddef>
#include <cstring>
#include "ComponentManager.h"
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <dirent.h>
#include <cstdlib>
#include <dlfcn.h>
#include <sys/stat.h>
#include <CoreFoundation/CFBundle.h>
#include <CoreFoundation/CFURL.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFArray.h>

// Some clues about how this works can be found here:
// https://vintageapple.org/develop/pdf/develop-12_9212_December_1992.pdf

#if defined(__i386__)
#	define CURRENT_PLATFORM platformIA32NativeEntryPoint
#elif defined(__x86_64__)
#	define CURRENT_PLATFORM platformX86_64NativeEntryPoint
#elif defined(__aarch64__) || defined(__arm64__)
#	define CURRENT_PLATFORM platformARM64NativeEntryPoint
#elif defined(__ppc__)
#	define CURRENT_PLATFORM platformPowerPCNativeEntryPoint
#elif defined(__ppc64__)
#	define CURRENT_PLATFORM platformPowerPC64NativeEntryPoint
#endif

ComponentManager* ComponentManager::instance()
{
	// Never destroyed: an atexit() handler or a termination routine registered before the first call, and other threads,
	// a sound thread for one, still use the Component Manager while exit() runs static destructors.
	static ComponentManager* inst = new ComponentManager;
	return inst;
}

ComponentManager::ComponentManager()
{
	discoverComponents();
}

void ComponentManager::discoverComponents()
{
	discoverComponents("/System/Library/Components");
	discoverComponents("/Library/Components");

	const char* home = ::getenv("HOME");
	if (home != NULL)
	{
		std::string userPath = home;
		userPath += "/Library/Audio/Plug-Ins/Components";

		discoverComponents(userPath.c_str());
	}
}

void ComponentManager::discoverComponents(const char* dir)
{
	CFArrayRef componentBundles;
	CFURLRef urlDir;
	CFStringRef strDir;

	strDir = CFStringCreateWithCStringNoCopy(nullptr, dir, kCFStringEncodingUTF8, kCFAllocatorNull);
	urlDir = CFURLCreateWithFileSystemPath(nullptr, strDir, kCFURLPOSIXPathStyle, true);
	CFRelease(strDir);

	componentBundles = CFBundleCreateBundlesFromDirectory(nullptr, urlDir, CFSTR("component"));

	CFRelease(urlDir);

	for (CFIndex i = 0; i < CFArrayGetCount(componentBundles); i++)
	{
		CFBundleRef bundle = (CFBundleRef) CFArrayGetValueAtIndex(componentBundles, i);
		analyzeComponent(bundle);
		CFRelease(bundle);
	}

	CFRelease(componentBundles);
}

void ComponentManager::analyzeComponent(CFBundleRef bundle)
{
	ResFileRefNum resFile = resFileForBundle(bundle);
	analyzeComponent(bundle, resFile);
	CloseResFile(resFile);
}

OSStatus ComponentManager::resFileForComponent(Component c, ResFileRefNum* resFile)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	*resFile = kResFileNotOpened;

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;

	ComponentData* cd = itMap->second;
	if (cd->bundlePath.empty())
		return resFNotFound; // This is a dynamically registered component

	FSRef ref;
	if (FSPathMakeRef(reinterpret_cast<const UInt8*>(cd->bundlePath.c_str()), &ref, nullptr) != noErr)
		return resFNotFound;
	bool isBundle;
	*resFile = openComponentLibrary(&ref, cd->bundlePath.c_str(), &isBundle);

	if (*resFile == kResFileNotOpened)
		return resFNotFound;

	return noErr;
}

ResFileRefNum ComponentManager::openComponentLibrary(const FSRef* ref, const char* path, bool* isBundle)
{
	struct stat info;
	*isBundle = stat(path, &info) == 0 && S_ISDIR(info.st_mode);
	if (*isBundle)
	{
		CFBundleRef bundle = bundleFromPath(path);
		if (!bundle)
			return kResFileNotOpened;
		ResFileRefNum file = resFileForBundle(bundle);
		CFRelease(bundle);
		return file;
	}
	HFSUniStr255 fork;
	FSGetResourceForkName(&fork);
	ResFileRefNum previous = CurResFile();
	ResFileRefNum file = kResFileNotOpened;
	if (FSOpenResourceFile(ref, fork.length, fork.unicode, fsRdPerm, &file) != noErr)
		FSOpenResourceFile(ref, 0, nullptr, fsRdPerm, &file);
	UseResFile(previous);
	return file;
}

static OSStatus pathRef(CFURLRef url, FSRef* ref)
{
	UInt8 path[4096];
	if (!CFURLGetFileSystemRepresentation(url, true, path, sizeof(path)))
		return fnfErr;
	return FSPathMakeRef(path, ref, nullptr);
}

ResFileRefNum ComponentManager::resFileForBundle(CFBundleRef bundle)
{
	// The program's current resource file stays the current one
	struct CurrentResFile
	{
		ResFileRefNum refNum = CurResFile();
		~CurrentResFile() { UseResFile(refNum); }
	} current;

	OSStatus status;
	FSRef fsref;

	CFURLRef url = CFBundleCopyExecutableURL(bundle);
	if (url != nullptr)
	{
		// Check for a resource fork to analyze
		status = pathRef(url, &fsref);

		if (status == noErr)
		{
			HFSUniStr255 rsrcForkName;
			ResFileRefNum resFile;

			FSGetResourceForkName(&rsrcForkName);

			status = FSOpenResourceFile(&fsref, rsrcForkName.length, rsrcForkName.unicode, fsRdPerm, &resFile);

			if (status == noErr)
			{
				CFRelease(url);
				return resFile;
			}
		}

		CFRelease(url);
	}

	CFURLRef bundleUrl = CFBundleCopyBundleURL(bundle);
	CFURLRef bundleUrlNoExt = CFURLCreateCopyDeletingPathExtension(nullptr, bundleUrl);
	CFRelease(bundleUrl);

	CFStringRef bundleName = CFURLCopyLastPathComponent(bundleUrlNoExt);
	CFRelease(bundleUrlNoExt);

	url = CFBundleCopyResourceURL(bundle, bundleName, CFSTR("rsrc"), nullptr);
	CFRelease(bundleName);

	// Check for a resource file
	if (url != nullptr)
	{
		status = pathRef(url, &fsref);

		if (status == noErr)
		{
			HFSUniStr255 rsrcForkName;
			ResFileRefNum resFile;

			FSGetDataForkName(&rsrcForkName);

			status = FSOpenResourceFile(&fsref, rsrcForkName.length, rsrcForkName.unicode, fsRdPerm, &resFile);

			if (status == noErr)
			{
				CFRelease(url);
				return resFile;
			}
		}

		CFRelease(url);
	}

	return kResFileNotOpened;
}

#pragma pack(push, 1)
struct PlatformInfo
{
	uint32_t ComponentFlags;
	uint32_t CodeType;
	uint16_t CodeId;
	uint16_t PlatformType;
};

struct CarbonThng
{
    uint32_t Type;
    uint32_t Subtype;
    uint32_t Manufacturer;
    uint32_t ComponentFlags;
    uint32_t ComponentFlagsMask;
    uint32_t CodeType;
    uint16_t CodeId;
    uint32_t NameType;
    uint16_t NameId;
    uint32_t InfoType;
    uint16_t InfoId;
    uint32_t IconType;
    uint16_t IconId;
    uint32_t ComponentVersion;
    uint32_t RegistrationFlags;
    uint16_t IconFamilyId;

    uint32_t PlatformInfoCount;
    PlatformInfo PlatformInfos[];
};
#pragma pack(pop)

#ifdef __LITTLE_ENDIAN__
#	define SWAP(x) x = _bswap(x)

static inline uint16_t _bswap(uint16_t v) { return __builtin_bswap16(v); }
static inline int16_t _bswap(int16_t v) { return __builtin_bswap16(v); }
static inline uint32_t _bswap(uint32_t v) { return __builtin_bswap32(v); }

#else
#	define SWAP(x)
#endif

static std::string loadResString(ResType type, ResID id)
{
	Handle h = Get1Resource(type, id);
	if (!h || !*h)
		return std::string();
	Size size = GetHandleSize(h);
	const char* start = *h;
	if (type == 0x53545220 && size > 0 && static_cast<UInt8>(*start) <= size - 1)
	{
		size = static_cast<UInt8>(*start);
		++start;
	}
	std::string value(start, size);
	ReleaseResource(h);
	return value;
}

void ComponentManager::analyzeComponent(CFBundleRef bundle, ResFileRefNum resFile)
{
	if (resFile == kResFileNotOpened)
		return;
	CFURLRef url = CFBundleCopyBundleURL(bundle);
	UInt8 path[4096];
	bool hasPath = url && CFURLGetFileSystemRepresentation(url, true, path, sizeof(path));
	if (url)
		CFRelease(url);
	if (hasPath)
		registerResources(reinterpret_cast<const char*>(path), true, resFile, 0, nullptr, 0);
}

static bool componentMatches(const ComponentDescription& value, const ComponentDescription& filter)
{
	return (!filter.componentType || filter.componentType == value.componentType)
		&& (!filter.componentSubType || filter.componentSubType == value.componentSubType)
		&& (!filter.componentManufacturer || filter.componentManufacturer == value.componentManufacturer)
		&& !((filter.componentFlags ^ value.componentFlags) & filter.componentFlagsMask);
}

long ComponentManager::registerResources(const char* path, bool isBundle, ResFileRefNum resFile, SInt16 flags,
	const ComponentDescription* filter, UInt32 count)
{
	struct ResourceSelection {
		ResFileRefNum previous = CurResFile();
		~ResourceSelection() { UseResFile(previous); }
	} selection;
	UseResFile(resFile);
	if (ResError() != noErr)
		return ResError();

	long registered = 0;
	ResourceCount thingCount = Count1Resources(0x74686E67);
	for (int i = 1; i <= thingCount; ++i)
	{
		Handle handle = Get1IndResource(0x74686E67, i);
		if (!handle || !*handle)
			continue;
		size_t size = GetHandleSize(handle);
		CarbonThng thng = {};
		if (size < offsetof(CarbonThng, ComponentVersion))
		{
			ReleaseResource(handle);
			continue;
		}
		memcpy(&thng, *handle, size < sizeof(thng) ? size : sizeof(thng));
		SWAP(thng.Type);
		SWAP(thng.Subtype);
		SWAP(thng.Manufacturer);
		SWAP(thng.ComponentFlags);
		SWAP(thng.ComponentFlagsMask);
		SWAP(thng.CodeType);
		SWAP(thng.CodeId);
		SWAP(thng.NameType);
		SWAP(thng.NameId);
		SWAP(thng.InfoType);
		SWAP(thng.InfoId);
		SWAP(thng.PlatformInfoCount);
		SWAP(thng.RegistrationFlags);

		ComponentDescription cd = {thng.Type, thng.Subtype, thng.Manufacturer, thng.ComponentFlags, thng.ComponentFlagsMask};
		ResType codeType = thng.CodeType;
		ResID codeID = thng.CodeId;
		bool native = !thng.PlatformInfoCount && codeType == 0x646C6C65;
		if (size >= sizeof(thng) && thng.PlatformInfoCount <= (size - sizeof(thng)) / sizeof(PlatformInfo))
		{
			for (UInt32 p = 0; p < thng.PlatformInfoCount; ++p)
			{
				PlatformInfo pi;
				memcpy(&pi, *handle + sizeof(thng) + p * sizeof(pi), sizeof(pi));
				SWAP(pi.PlatformType);
				if (pi.PlatformType != CURRENT_PLATFORM)
					continue;
				SWAP(pi.ComponentFlags);
				SWAP(pi.CodeType);
				SWAP(pi.CodeId);
				cd.componentFlags = pi.ComponentFlags;
				codeType = pi.CodeType;
				codeID = pi.CodeId;
				native = true;
				break;
			}
		}
		ReleaseResource(handle);
		if (!native)
			continue;
		bool matched = !count;
		for (UInt32 j = 0; j < count && !matched; ++j)
			matched = componentMatches(cd, filter[j]);
		if (!matched)
			continue;
		std::string entry = loadResString(codeType, codeID);
		if (entry.empty())
			continue;
		std::string name = loadResString(thng.NameType, thng.NameId);
		std::string info = loadResString(thng.InfoType, thng.InfoId);
		if (registerComponent(&cd, flags, path, entry.c_str(), name.c_str(), info.c_str(), nullptr, isBundle))
			++registered;
	}
	return registered;
}

#undef SWAP

Component ComponentManager::registerComponent(const ComponentDescription* cd, SInt16 flags, const char* bundlePath,
	const char* entryPoint, const char* name, const char* info, void* icon, bool isBundle)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	if (flags & registerComponentAliasesOnly)
		return nullptr;
	if (flags & registerComponentNoDuplicates)
		for (const ComponentData& existing : m_components)
			if (existing.bundlePath == bundlePath && existing.entryPointName == entryPoint
				&& componentMatches(existing.cd, *cd))
				return nullptr;

	ComponentData data;
	data.cd = *cd;
	auto& typeSeed = m_lastTypeSeeds[cd->componentType];
	data.instances = 0;

	if (name)
		data.name = name;
	if (info)
		data.info = info;

	data.entryPoint = nullptr;
	data.entryPointName = entryPoint;
	data.bundlePath = bundlePath;
	data.isBundle = isBundle;

	ComponentData* dataPtr;
	if (flags & registerComponentAfterExisting)
	{
		m_components.push_back(data);
		dataPtr = &m_components.back();
	}
	else
	{
		m_components.push_front(data);
		dataPtr = &m_components.front();
	}
	
	Component c = Component(uintptr_t(nextComponentId++));
	dataPtr->component = c;

	m_componentsMap.insert(std::make_pair(c, dataPtr));
	++typeSeed;
	m_listSeed++;

	return c;
}

Component ComponentManager::registerComponent(const ComponentDescription* cd, ComponentRoutineUPP entryPointIn, SInt16 flags,
	const char* name, const char* info, void* icon)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	if (flags & registerComponentNoDuplicates)
	{
		// not findMatching(): it leaves out what the thread mode of the caller does not accept
		for (const ComponentData& existing : m_components)
			if (!existing.captureAlias && componentMatches(existing.cd, *cd))
				return nullptr;
	}

	ComponentData data;
	data.cd = *cd;
	auto& typeSeed = m_lastTypeSeeds[cd->componentType];
	data.entryPoint = entryPointIn;
	data.instances = 0;

	if (name)
		data.name = name;
	if (info)
		data.info = info;

	ComponentData* dataPtr;
	if (flags & registerComponentAfterExisting)
	{
		m_components.push_back(data);
		dataPtr = &m_components.back();
	}
	else
	{
		m_components.push_front(data);
		dataPtr = &m_components.front();
	}
	
	Component c = Component(uintptr_t(nextComponentId++));
	dataPtr->component = c;

	m_componentsMap.insert(std::make_pair(c, dataPtr));
	++typeSeed;
	m_listSeed++;

	return c;
}

void ComponentManager::setDefault(Component c, SInt16 flags)
{
	// FIXME: This is wrong, because we don't honor flags
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	// Just move the element to the front

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return;

	for (auto it = m_components.begin(); it != m_components.end(); it++)
	{
		ComponentData* d = &(*it);
		if (d == itMap->second)
		{
			// TODO: Check whether element address is unchanged after this!
			m_components.splice(m_components.begin(), m_components, it);
			++m_lastTypeSeeds[d->cd.componentType];
			m_listSeed++;
			break;
		}
	}
}

OSStatus ComponentManager::unregisterComponent(Component c)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;

	if (itMap->second->instances != 0)
		return validInstancesExist;

	ComponentData* data = itMap->second;
	Component id = data->component, alias = data->captureAlias;
	++m_lastTypeSeeds[data->cd.componentType];

	for (auto it = m_components.begin(); it != m_components.end(); it++)
	{
		if (&(*it) == data)
		{
			m_components.erase(it);
			break;
		}
	}

	m_componentsMap.erase(id);
	if (alias != nullptr)
		m_componentsMap.erase(alias);
	m_listSeed++;
	return noErr;
}

std::vector<Component> ComponentManager::findMatching(const ComponentDescription* cd)
{
	std::vector<Component> rv;

	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	for (const ComponentData& d : m_components)
	{
		if (d.captureAlias != nullptr || (CSGetComponentsThreadMode() == kCSAcceptThreadSafeComponentsOnlyMode
			&& !(d.cd.componentFlags & cmpThreadSafe)))
			continue;

		if (!cd->componentManufacturer || cd->componentManufacturer == d.cd.componentManufacturer)
		{
			if (!cd->componentSubType || cd->componentSubType == d.cd.componentSubType)
			{
				// The flags count only in the bits the mask names
				if ((!cd->componentType || cd->componentType == d.cd.componentType)
					&& !((cd->componentFlags ^ d.cd.componentFlags) & cd->componentFlagsMask))
				{
					rv.push_back(d.component);
				}
			}
		}
	}

	return rv;
}

// The open and close requests have one parameter, the instance itself, which also routes them: on either layout the block holds
// the instance twice
namespace
{
struct InstanceRequest
{
	ComponentParameters cp;
	long more; // params[1]
};

ComponentParameters* instanceRequest(InstanceRequest* r, SInt16 what, ComponentInstance ci)
{
	r->cp.flags = 0;
	r->cp.paramSize = sizeof(long);
	r->cp.what = what;
	r->cp.params[0] = long(ci);
	r->more = long(ci);
	return &r->cp;
}
}

ComponentInstance ComponentManager::getComponentInstance(ComponentParameters* desc)
{
	// paramSize counts the bytes of the request's parameters without the instance (Inside Macintosh: More Macintosh Toolbox,
	// chapter 6, "Defining a Component's Interfaces"). On 64-bit machines the instance comes first; on 32-bit ones the parameters
	// are stored last first, as the Pascal calling convention pushed them, and the instance follows them.
#if __LP64__
	return (ComponentInstance) desc->params[0];
#else
	// the instance follows the paramSize bytes of parameters (which a 16-bit parameter can leave unaligned)
	ComponentInstance ci;
	memcpy(&ci, (const char*) desc->params + desc->paramSize, sizeof(ci));
	return ci;
#endif
}

CFBundleRef ComponentManager::bundleFromPath(const char* path)
{
	CFStringRef cfpath = CFStringCreateWithCString(nullptr, path, kCFStringEncodingUTF8);

	CFURLRef url = CFURLCreateWithFileSystemPath(nullptr, cfpath, kCFURLPOSIXPathStyle, true);
	CFRelease(cfpath);

	CFBundleRef bundle = CFBundleCreate(nullptr, url);
	CFRelease(url);

	return bundle;
}

OSStatus ComponentManager::instantiate(Component c, ComponentInstance* out)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	*out = nullptr;

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;

	ComponentData* cd = itMap->second;

	if (CSGetComponentsThreadMode() == kCSAcceptThreadSafeComponentsOnlyMode && !(cd->cd.componentFlags & cmpThreadSafe))
		return componentNotThreadSafeErr;
	if (!cd->entryPoint && cd->isBundle)
	{
		CFBundleRef bundle = bundleFromPath(cd->bundlePath.c_str());
		if (!bundle)
			return invalidComponentID;
		CFStringRef symbol = CFStringCreateWithCString(nullptr, cd->entryPointName.c_str(), kCFStringEncodingUTF8);
		if (symbol)
		{
			cd->entryPoint = (ComponentRoutineUPP) CFBundleGetFunctionPointerForName(bundle, symbol);
			CFRelease(symbol);
		}
		if (!cd->entryPoint)
		{
			CFRelease(bundle);
			return invalidComponentID;
		}
		cd->loadedBundle = bundle;
	}
	else if (!cd->entryPoint)
	{
		void* image = dlopen(cd->bundlePath.c_str(), RTLD_LOCAL | RTLD_LAZY);
		if (!image)
			return invalidComponentID;
		cd->entryPoint = reinterpret_cast<ComponentRoutineUPP>(dlsym(image, cd->entryPointName.c_str()));
		if (!cd->entryPoint)
		{
			dlclose(image);
			return invalidComponentID;
		}
		cd->loadedImage = image;
	}

	ComponentInstanceData cid;

	cid.component = cd->component;
	cid.componentData = cd;
	cid.componentData->instances++;
	cid.storage = nullptr;

	l.unlock();

	std::unique_lock<std::recursive_mutex> l2(m_componentInstancesMutex);
	ComponentInstance inst = ComponentInstance(uintptr_t(nextInstanceId++));

	m_componentInstances.insert(std::make_pair(inst, cid));
	l2.unlock();

	InstanceRequest request;
	OSStatus status = dispatch(instanceRequest(&request, kComponentOpenSelect, inst));
	if (status != noErr)
	{
		// "Note that whenever an open request fails, the Component Manager always issues the close request."
		dispose(inst);
		return status;
	}

	*out = inst;
	return noErr;
}

OSStatus ComponentManager::dispose(ComponentInstance c)
{
	Component component;
	{
		std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

		auto it = m_componentInstances.find(c);
		if (it == m_componentInstances.end() || it->second.closing)
			return badComponentInstance;
		it->second.closing = true;
		component = it->second.component;
	}

	InstanceRequest request;
	OSStatus status = dispatch(instanceRequest(&request, kComponentCloseSelect, c));

	{
		std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);
		m_componentInstances.erase(c);
	}

	CFBundleRef unused = nullptr;
	void* unusedImage = nullptr;
	{
		std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

		auto itMap = m_componentsMap.find(component);
		if (itMap != m_componentsMap.end())
		{
			ComponentData* cd = itMap->second;
			cd->instances--;

			// If this was a dynamically loaded component
			// and there are not instances left, release the bundle.
			if (cd->instances == 0 && (cd->loadedBundle || cd->loadedImage))
			{
				cd->entryPoint = nullptr;
				unused = cd->loadedBundle;
				cd->loadedBundle = nullptr;
				unusedImage = cd->loadedImage;
				cd->loadedImage = nullptr;
			}
		}
	}
	if (unused)
		CFRelease(unused);
	if (unusedImage)
		dlclose(unusedImage);

	return status;
}

// The component's code runs without any lock of the Component Manager. A call can last as long as it likes and wait for
// another thread that calls a component too: AudioOutputUnitStop() waits for the render callback, which calls AudioUnitRender().
OSStatus ComponentManager::dispatch(ComponentParameters* cp)
{
	ComponentRoutineUPP entryPoint;
	Handle storage;
	{
		std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

		auto it = m_componentInstances.find(getComponentInstance(cp));
		if (it == m_componentInstances.end())
			return badComponentInstance;
		entryPoint = it->second.componentData->entryPoint;
		storage = it->second.storage;
	}

	return _MixedModeCallableProc(entryPoint)(cp, storage);
}

Handle ComponentManager::getStorage(ComponentInstance ci)
{
	std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

	auto it = m_componentInstances.find(ci);
	if (it == m_componentInstances.end())
		return nullptr;

	return it->second.storage;
}

void ComponentManager::setStorage(ComponentInstance ci, Handle storage)
{
	std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

	auto it = m_componentInstances.find(ci);
	if (it == m_componentInstances.end())
		return;

	it->second.storage = storage;
}

OSStatus ComponentManager::componentData(Component c, ComponentData* out)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;

	ComponentData* cd = itMap->second;

	*out = *cd;

	return noErr;
}

OSStatus ComponentManager::refcon(Component c, long* value)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;
	*value = itMap->second->refcon;
	return noErr;
}

OSStatus ComponentManager::setRefcon(Component c, long value)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;
	itMap->second->refcon = value;
	return noErr;
}

uint32_t ComponentManager::componentInstances(Component c)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end())
		return 0;

	ComponentData* cd = itMap->second;
	return cd->instances;
}

Component ComponentManager::componentID(ComponentInstance ci)
{
	std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

	auto it = m_componentInstances.find(ci);
	if (it == m_componentInstances.end())
		return nullptr;
	return it->second.component;
}

Component ComponentManager::capture(Component c)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(c);
	if (itMap == m_componentsMap.end() || itMap->second->captureAlias != nullptr)
		return nullptr;

	ComponentData* data = itMap->second;
	Component alias = Component(uintptr_t(nextComponentId++));
	data->captureAlias = alias;
	m_componentsMap.insert(std::make_pair(alias, data));
	++m_lastTypeSeeds[data->cd.componentType];
	m_listSeed++;
	return alias;
}

OSStatus ComponentManager::uncapture(Component alias)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	auto itMap = m_componentsMap.find(alias);
	if (itMap == m_componentsMap.end())
		return invalidComponentID;

	ComponentData* data = itMap->second;
	if (data->captureAlias != alias)
		return componentNotCaptured;

	data->captureAlias = nullptr;
	m_componentsMap.erase(itMap);
	++m_lastTypeSeeds[data->cd.componentType];
	m_listSeed++;
	return noErr;
}

long ComponentManager::listSeed()
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	return m_listSeed;
}

long ComponentManager::typeSeed(OSType type)
{
	std::lock_guard<std::recursive_mutex> lock(m_componentsMutex);
	auto it = m_lastTypeSeeds.find(type);
	return it != m_lastTypeSeeds.end() ? (long) it->second : 0;
}

Component ComponentManager::resolveAlias(Component component)
{
	std::lock_guard<std::recursive_mutex> lock(m_componentsMutex);
	auto it = m_componentsMap.find(component);
	return it != m_componentsMap.end() ? it->second->component : nullptr;
}

ComponentResult ComponentManager::setTarget(ComponentInstance ci, ComponentInstance target)
{
	// one parameter, the target; on 32-bit machines it precedes the instance, on 64-bit ones it follows it
	InstanceRequest request;
	request.cp.flags = 0;
	request.cp.paramSize = sizeof(long);
	request.cp.what = kComponentTargetSelect;
#if __LP64__
	request.cp.params[0] = long(ci);
	request.more = long(target);
#else
	request.cp.params[0] = long(target);
	request.more = long(ci);
#endif
	return dispatch(&request.cp);
}

ComponentResult ComponentManager::delegate(const ComponentParameters* cp, ComponentInstance delegateInstance)
{
	// the request with the instance replaced: it follows the parameters (32-bit) or precedes them (64-bit)
	union
	{
		ComponentParameters cp;
		char bytes[sizeof(ComponentParameters) + 255 + sizeof(ComponentInstance)];
	} copy;
	memcpy(copy.bytes, cp, offsetof(ComponentParameters, params) + cp->paramSize + sizeof(ComponentInstance));
#if __LP64__
	copy.cp.params[0] = long(delegateInstance);
#else
	memcpy((char*) copy.cp.params + cp->paramSize, &delegateInstance, sizeof(delegateInstance));
#endif
	return dispatch(&copy.cp);
}

ComponentResult ComponentManager::version(ComponentInstance ci)
{
	// no parameters: the instance is the only word
	ComponentParameters request;
	request.flags = 0;
	request.paramSize = 0;
	request.what = kComponentVersionSelect;
	request.params[0] = long(ci);
	return dispatch(&request);
}

OSErr ComponentManager::takeError(ComponentInstance ci)
{
	std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

	auto it = m_componentInstances.find(ci);
	if (it == m_componentInstances.end())
		return invalidComponentID;

	OSErr error = it->second.lastError;
	it->second.lastError = noErr;
	return error;
}

void ComponentManager::setError(ComponentInstance ci, OSErr error)
{
	std::unique_lock<std::recursive_mutex> l(m_componentInstancesMutex);

	auto it = m_componentInstances.find(ci);
	if (it != m_componentInstances.end())
		it->second.lastError = error;
}
