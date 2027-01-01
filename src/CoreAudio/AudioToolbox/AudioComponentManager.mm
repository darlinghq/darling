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
#include "AudioComponentManager.h"
#include <algorithm>
#include <cstdlib>
#include <CoreFoundation/CoreFoundation.h>
#include <CarbonCore/MacErrors.h>

AudioComponentManager::AudioComponentManager()
{
	discoverComponents();
}

void AudioComponentManager::discoverComponents()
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

void AudioComponentManager::discoverComponents(const char* dir)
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

static bool isString(CFStringRef str)
{
	if (!str)
		return false;
	if (CFGetTypeID(str) != CFStringGetTypeID())
		return false;
	return true;
}

bool copyString(CFStringRef str, std::vector<char>& out)
{
	out.resize(CFStringGetMaximumSizeForEncoding(CFStringGetLength(str), kCFStringEncodingUTF8) + 1);
	return CFStringGetCString(str, out.data(), out.size(), kCFStringEncodingUTF8);
}

static UInt32 stringToFourCC(CFStringRef str)
{
	union {
		char chars[5]; // CFStringGetCString requires space for the NUL character
		uint32_t code;
	} cc;

	if (CFStringGetLength(str) != 4)
		return 0;
	if (!CFStringGetCString(str, cc.chars, 5, kCFStringEncodingUTF8))
		return 0;

#if __LITTLE_ENDIAN__
	cc.code = __builtin_bswap32(cc.code);
#endif

	return cc.code;
}

void AudioComponentManager::analyzeComponent(CFBundleRef bundle)
{
	CFDictionaryRef dict = CFBundleGetInfoDictionary(bundle);
	CFArrayRef components = (CFArrayRef) CFDictionaryGetValue(dict, CFSTR("AudioComponents"));

	if (!components || CFGetTypeID(components) != CFArrayGetTypeID())
		return;

	for (CFIndex i = 0; i < CFArrayGetCount(components); i++)
	{
		CFDictionaryRef props = (CFDictionaryRef) CFArrayGetValueAtIndex(components, i);
		if (!props || CFGetTypeID(props) != CFDictionaryGetTypeID())
			continue;

		CFStringRef name, manufacturer, type, subtype, factoryFunction;
		CFNumberRef version;
		CFBooleanRef sandboxSafe;

		name = (CFStringRef) CFDictionaryGetValue(props, CFSTR("name"));
		manufacturer = (CFStringRef) CFDictionaryGetValue(props, CFSTR("manufacturer"));
		type = (CFStringRef) CFDictionaryGetValue(props, CFSTR("type"));
		subtype = (CFStringRef) CFDictionaryGetValue(props, CFSTR("subtype"));
		factoryFunction = (CFStringRef) CFDictionaryGetValue(props, CFSTR("factoryFunction"));

		if (!isString(name) || !isString(manufacturer) || !isString(type) || !isString(subtype) || !isString(factoryFunction))
			continue;

		version = (CFNumberRef) CFDictionaryGetValue(props, CFSTR("version"));
		sandboxSafe = (CFBooleanRef) CFDictionaryGetValue(props, CFSTR("sandboxSafe"));

		if (version && CFGetTypeID(version) != CFNumberGetTypeID())
			version = nullptr;

		if (!sandboxSafe)
			sandboxSafe = kCFBooleanFalse;

		CFURLRef bundleUrl = CFBundleCopyBundleURL(bundle);
		CFStringRef bundlePath = CFURLCopyFileSystemPath(bundleUrl, kCFURLPOSIXPathStyle);
		CFRelease(bundleUrl);

		AudioComponentDescription desc;
		desc.componentType = stringToFourCC(type);
		desc.componentSubType = stringToFourCC(subtype);
		desc.componentManufacturer = stringToFourCC(manufacturer);
		desc.componentFlags = 0;
		desc.componentFlagsMask = 0;

		AudioComponentFlags flags = 0;
		if (sandboxSafe == kCFBooleanTrue)
			flags |= kAudioComponentFlag_SandboxSafe;

		UInt32 versionValue = 0;
		if (version)
			CFNumberGetValue(version, kCFNumberSInt32Type, &versionValue);

		std::vector<char> nameChars, pathChars, factoryChars;
		if (copyString(name, nameChars) && copyString(bundlePath, pathChars) && copyString(factoryFunction, factoryChars))
			registerComponent(&desc, nameChars.data(), versionValue, pathChars.data(), factoryChars.data(), flags);

		CFRelease(bundlePath);
	}
}

AudioComponentManager* AudioComponentManager::instance()
{
	// Never destroyed: an atexit() handler or a termination routine registered before the first audio call runs after
	// the destructors of this library's statics, and must still be able to dispose of its audio units.
	static AudioComponentManager* inst = new AudioComponentManager;
	return inst;
}

bool AudioComponentManager::isOurInstance(AudioComponentInstance instance)
{
	uint32_t v = uint32_t(uintptr_t(instance));
	return v & 0x80000000;
}

bool AudioComponentManager::isOurInstance(AudioComponent component)
{
	return isOurInstance(AudioComponentInstance(component));
}

/*
AudioComponentInstance AudioComponentManager::audioUnitToInstance(AudioUnit unit)
{
	uint32_t v = uint32_t(uintptr_t(unit));
	if (v & 0x80000000)
	{
		v &= 0x7fffffff;
		return AudioComponentInstance(uintptr_t(v));
	}
	return nullptr;
}
*/

static bool sameComponent(const AudioComponentDescription& a, const AudioComponentDescription& b)
{
	return a.componentType == b.componentType
		&& a.componentSubType == b.componentSubType
		&& a.componentManufacturer == b.componentManufacturer;
}

// Puts the matches in registration order, except that several versions of
// the same component (identical type, subtype and manufacturer) come newest
// first, as the Component Manager's version rule (componentDoAutoVersion)
// describes. The versions take the places their component's entries had, so
// other components keep their positions.
void AudioComponentManager::orderMatches(std::vector<const RegisteredComponent*>& matches)
{
	// Component IDs are handed out in increasing order.
	std::sort(matches.begin(), matches.end(), [](const RegisteredComponent* a, const RegisteredComponent* b) {
		return uintptr_t(a->id) < uintptr_t(b->id);
	});

	std::vector<bool> placed(matches.size(), false);

	for (size_t i = 0; i < matches.size(); i++)
	{
		if (placed[i])
			continue;

		std::vector<size_t> slots;
		for (size_t j = i; j < matches.size(); j++)
		{
			if (!placed[j] && sameComponent(matches[i]->desc, matches[j]->desc))
				slots.push_back(j);
		}

		std::vector<const RegisteredComponent*> versions;
		for (size_t slot : slots)
		{
			versions.push_back(matches[slot]);
			placed[slot] = true;
		}

		// Placeholders come last; equal versions keep their registration order.
		std::stable_sort(versions.begin(), versions.end(), [](const RegisteredComponent* a, const RegisteredComponent* b) {
			if (a->placeholder != b->placeholder)
				return b->placeholder;
			return a->version > b->version;
		});

		for (size_t k = 0; k < slots.size(); k++)
			matches[slots[k]] = versions[k];
	}
}

std::vector<AudioComponent> AudioComponentManager::findMatching(const AudioComponentDescription* cd)
{
	std::vector<const RegisteredComponent*> matches;
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	for (auto const& [componentId, d] : m_components)
	{
		if (!cd->componentManufacturer || cd->componentManufacturer == d.desc.componentManufacturer)
		{
			if (!cd->componentSubType || cd->componentSubType == d.desc.componentSubType)
			{
				if (!cd->componentType || cd->componentType == d.desc.componentType)
				{
					if (d.flags & kAudioComponentFlag_Unsearchable)
					{
						if (!cd->componentManufacturer || !cd->componentSubType || !cd->componentType)
							continue;
					}
					matches.push_back(&d);
				}
			}
		}
	}

	orderMatches(matches);

	std::vector<AudioComponent> rv;
	rv.reserve(matches.size());
	for (const RegisteredComponent* d : matches)
		rv.push_back(d->id);
	return rv;
}

AudioComponent AudioComponentManager::registerComponent(const AudioComponentDescription* desc, const char* name,
		uint32_t version, AudioComponentFactoryFunction factory, bool placeholder)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	RegisteredComponent rc;
	rc.desc = *desc;
	rc.name = name;
	rc.version = version;
	rc.factory = factory;
	rc.placeholder = placeholder;
	rc.id = (AudioComponent) uintptr_t(m_nextComponentId++);

	m_components.insert({ rc.id, rc });

	return rc.id;
}

AudioComponent AudioComponentManager::registerComponent(const AudioComponentDescription* desc, const char* name,
		uint32_t version, const char* bundlePath, const char* entryPointName, AudioComponentFlags flags)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	RegisteredComponent rc;
	rc.desc = *desc;
	rc.name = name;
	rc.version = version;
	rc.factory = nullptr;
	rc.bundlePath = bundlePath;
	rc.entryPointName = entryPointName;
	rc.id = (AudioComponent) uintptr_t(m_nextComponentId++);
	rc.flags = flags;

	m_components.insert({ rc.id, rc });

	return rc.id;
}

CFBundleRef AudioComponentManager::bundleFromPath(const char* path)
{
	CFStringRef cfpath = CFStringCreateWithCString(nullptr, path, kCFStringEncodingUTF8);

	CFURLRef url = CFURLCreateWithFileSystemPath(nullptr, cfpath, kCFURLPOSIXPathStyle, true);
	CFRelease(cfpath);

	CFBundleRef bundle = CFBundleCreate(nullptr, url);
	CFRelease(url);

	return bundle;
}

OSStatus AudioComponentManager::instantiate(AudioComponent c, AudioComponentInstance* out)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);

	*out = nullptr;

	auto it = m_components.find(c);
	if (it == m_components.end())
		return invalidComponentID;

	RegisteredComponent& regd = it->second;
	if (regd.placeholder)
		return invalidComponentID;

	if (!regd.factory)
	{
		// Load the bundle
		CFBundleRef bundle = bundleFromPath(regd.bundlePath.c_str());

		if (!bundle)
			return invalidComponentID;

		CFStringRef factoryName = CFStringCreateWithCString(nullptr, regd.entryPointName.c_str(), kCFStringEncodingUTF8);
		regd.factory = (AudioComponentFactoryFunction) CFBundleGetFunctionPointerForName(bundle, factoryName);
		CFRelease(factoryName);

		if (!regd.factory)
		{
			CFRelease(bundle);
			return invalidComponentID;
		}

		regd.loadedBundle = bundle;
	}

	std::unique_lock<std::recursive_mutex> l2(m_componentInstancesMutex);

	ComponentInstanceData cid;
	*out = (AudioComponentInstance) uintptr_t(m_nextComponentInstanceId++);

	cid.component = c;
	cid.object = regd.factory(&regd.desc);

	if (!cid.object)
	{
		*out = nullptr;
		return invalidComponentID;
	}

	m_componentInstances.insert({ *out, cid });

	OSStatus status = cid.object->Open(cid.object, *out);
	if (status != noErr)
	{
		dispose(*out);
		*out = nullptr;
		return status;
	}
	regd.instances++;

	return status;
}

bool AudioComponentManager::canOpen(AudioComponent component)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	RegisteredComponent* regd = getById(component);

	return !regd || !regd->placeholder;
}

OSStatus AudioComponentManager::dispose(AudioComponentInstance instance)
{
	// The same order as instantiate(), which holds both: the other one deadlocks two threads that do each.
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	std::unique_lock<std::recursive_mutex> l2(m_componentInstancesMutex);
	auto it = m_componentInstances.find(instance);
	if (it == m_componentInstances.end())
		return badComponentInstance;

	ComponentInstanceData& cid = it->second;
	OSStatus status = cid.object->Close(cid.object);

	auto itComp = m_components.find(cid.component);
	if (itComp != m_components.end())
	{
		RegisteredComponent& regd = itComp->second;
		regd.instances--;

		if (regd.instances == 0 && regd.loadedBundle != nullptr)
		{
			CFRelease(regd.loadedBundle);
			regd.loadedBundle = nullptr;
			regd.factory = nullptr;
		}
	}

	m_componentInstances.erase(it);
	return status;
}

AudioComponentPlugInInterface* AudioComponentManager::instanceInterface(AudioComponentInstance instance)
{
	std::unique_lock<std::recursive_mutex> l2(m_componentInstancesMutex);
	auto it = m_componentInstances.find(instance);
	if (it == m_componentInstances.end())
		return nullptr;

	return it->second.object;
}

AudioComponentManager::RegisteredComponent* AudioComponentManager::getById(AudioComponent component)
{
	auto itComp = m_components.find(component);
	if (itComp != m_components.end())
		return &itComp->second;
	return nullptr;
}

OSStatus AudioComponentManager::getDescription(AudioComponent c, AudioComponentDescription* out)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	RegisteredComponent* regd = getById(c);

	if (!regd)
		return invalidComponentID;

	*out = regd->desc;
	return noErr;
}

OSStatus AudioComponentManager::getName(AudioComponent c, const char** name)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	RegisteredComponent* regd = getById(c);

	if (!regd)
		return invalidComponentID;

	*name = regd->name.c_str();
	return noErr;
}

OSStatus AudioComponentManager::getVersion(AudioComponent c, uint32_t* version)
{
	std::unique_lock<std::recursive_mutex> l(m_componentsMutex);
	RegisteredComponent* regd = getById(c);

	if (!regd)
		return invalidComponentID;

	*version = regd->version;
	return noErr;
}

AudioComponent AudioComponentManager::getComponent(AudioComponentInstance instance)
{
	std::unique_lock<std::recursive_mutex> l2(m_componentInstancesMutex);
	auto it = m_componentInstances.find(instance);
	if (it == m_componentInstances.end())
		return nullptr;

	return it->second.component;
}
