/*
This file is part of Darling.

Copyright (C) 2012-2013 Lubos Dolezel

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

#include <CarbonCore/MacErrors.h>
#include <cstring>
#include <cstdio>
#include <sys/sysctl.h>
#include <mach/machine.h>
#include <CarbonCore/Gestalt.h>
#include <CarbonCore/MixedModeCallable.h>
#include <map>
#include <mutex>

// Gestalt.h documents the packed form for 10.x as BCD digits: the major
// version in the high byte, then minor and bug-fix in one nibble each, both
// saturated at 9 (10.9.5 is 0x1095, 10.15.7 is 0x1097).
static int packedSystemVersion(int maj, int min, int patch)
{
	// QUIRK: for macOS 11 and later the packed value keeps the same layout,
	// with the major version as two BCD digits in the high byte. macOS
	// 27.0.1 returns 0x2701 for 27.0.1, with noErr. Not documented.
	// Evidence: black-box observation on macOS 27.0.1 arm64, native, under
	// Rosetta, with an SDK 10.15 binary and with SYSTEM_VERSION_COMPAT=1,
	// all identical (tier 2). Saturating minor and bug-fix at 9 for these
	// majors is carried over from the 10.x rule by inference; no such
	// release was available to observe.
	// Test: tests/gestalt-system-version.rb (27.0.1 packs to 0x2701) and
	// tests/src/gestalt_version.c.
	int packedMajor = ((maj / 10) << 4) | (maj % 10);
	return (packedMajor << 8) | ((min > 9 ? 9 : min) << 4) | (patch > 9 ? 9 : patch);
}

// The selectors that macOS 10.14 answers and their values there. The values are those of an Intel Mac; the ones
// that describe features of the Toolbox managers (Event, Window, Menu, Sound, Resource, Time, ...) are the
// attribute bits the managers of this implementation provide as well.
//
// QUIRK: macOS answers 0x7fffffff for the physical RAM size (ram , in MB), the bus clock, and 0x7ffff000 for the
// logical RAM size (lram), whatever the machine has; the saturated values are repeated here. The selectors of
// hardware that no longer exists (Open Transport otan, ADB adbs, the Mac OS 9 mach machine type, ...) are
// not answered: gestaltUndefSelectorErr, as on macOS 10.14.
// Evidence: black-box observation on macOS 10.14.4 i386, 349 selectors probed (tier 2).
// The Thread Manager attributes (thds) were not among those 349: an x86_64 binary built for 10.14 is answered noErr
// and 7 (present, specific match, ThreadsLib) on macOS 10.14.4 and 26.7.3, and so is a native arm64 one on 26.1
// (tier 2). No i386 binary was asked.
// The QuickTime version (qtim, a NumVersion) is answered the same way: 0x07738000, QuickTime 7.7.3, noErr, to an
// i386 and an x86_64 process of macOS 10.14.4 that has not loaded QuickTime (black-box observation, tier 2). It is
// the version the QuickTime framework of this implementation stands for.
// The Drag Manager (drag: all six attribute bits, from gestaltDragMgrPresent to gestaltSetDragImageUpdates) and the Folder Manager
// (fold: gestaltFindFolderPresent and the folder descriptor bit) answer the same way: observed black-box on macOS 10.14.4 i386 (tier 2).
// The Carbon version (cbon, gestaltCarbonVersion) is 0x160, noErr, to i386 and x86_64 processes of macOS 10.14.4 and to x86_64
// processes of macOS 26.7.3 (black-box observation, tier 2); Carbon programs refuse to start when it is not answered.
// AppleScript (ascr, gestaltAppleScriptAttr: present; ascv, gestaltAppleScriptVersion: a NumVersion like the component's own
// version) is answered the same way: 1 and 0x01100270 to i386 and x86_64 processes of macOS 10.14.4, 1 and 0x01100280 to an
// x86_64 process of macOS 26.7.3 (black-box observation, tier 2).
// Test: tests/src/gestalt_standard_selectors.c
static const struct { OSType selector; SInt32 value; } kStandardSelectors[] = {
	{ 'addr', 0x00000007 },
	{ 'apvr', 0x00000300 },
	{ 'ascr', 0x00000001 },
	{ 'ascv', 0x01100270 },
	{ 'bclk', 0x7fffffff },
	{ 'cbon', 0x00000160 },
	{ 'cfrg', 0x00000001 },
	{ 'cmtc', 0x00000450 },
	{ 'dply', 0x00000099 },
	{ 'dplv', 0x00040000 },
	{ 'drag', 0x0000003f },
	{ 'evnt', 0x00000017 },
	{ 'fold', 0x00000011 },
	{ 'fs  ', 0x0003d332 },
	{ 'icmp', 0x00000014 },
	{ 'icon', 0x0000001f },
	{ 'kbd ', 0x00000001 },
	{ 'lram', 0x7ffff000 },
	{ 'menu', 0x0000007f },
	{ 'mmap', 0x00000001 },
	{ 'nmgr', 0x00000001 },
	{ 'os  ', 0x000000fe },
	{ 'pgsz', 0x00001000 },
	{ 'qd  ', 0x00000330 },
	{ 'qdrw', 0x0000002f },
	{ 'qtim', 0x07738000 },
	{ 'ram ', 0x7fffffff },
	{ 'rsrc', 0x00000003 },
	{ 'snd ', 0x00001fff },
	{ 'thds', 0x00000007 },
	{ 'tmgr', 0x0000000e },
	{ 'tsmv', 0x00000240 },
	{ 'vers', 0x00000007 },
	{ 'vm  ', 0x00000011 },
	{ 'wind', 0x000001ff },
};

#ifdef __ppc__
// Whether the system answers an integer sysctl, and its value. hw.optional has only what the processor has.
static bool processorProperty(const char* name, int* property)
{
	size_t size = sizeof(*property);
	return sysctlbyname(name, property, &size, nullptr, 0) == 0;
}

// The selectors that describe a PowerPC processor. They are those of Mac OS X for PowerPC: Gestalt.h of its SDKs gives
// the selectors, the processors and the feature bits.
// Test: tests/ppc-altivec/altivec.c
static bool processorSelector(OSType type, SInt32* value)
{
	int property;

	switch (type)
	{
	case gestaltNativeCPUtype:
	case gestaltNativeCPUfamily:
		*value = processorProperty("hw.cpusubtype", &property) && property == CPU_SUBTYPE_POWERPC_7400
			? gestaltCPUG4 : gestaltCPU750;
		return true;
	case gestaltPowerPCProcessorFeatures:
	{
		static const struct { const char* property; int bit; } features[] = {
			{ "hw.optional.graphicsops", gestaltPowerPCHasGraphicsInstructions },
			{ "hw.optional.stfiwx", gestaltPowerPCHasSTFIWXInstruction },
			{ "hw.optional.fsqrt", gestaltPowerPCHasSquareRootInstructions },
			{ "hw.optional.dcba", gestaltPowerPCHasDCBAInstruction },
			{ "hw.optional.altivec", gestaltPowerPCHasVectorInstructions },
			{ "hw.optional.datastreams", gestaltPowerPCHasDataStreams },
		};
		*value = 0;
		for (const auto& feature : features)
		{
			if (processorProperty(feature.property, &property))
				*value |= 1 << feature.bit;
		}
		return true;
	}
	default:
		return false;
	}
}
#endif

// Selectors an application installs or replaces. They are the process's own: nothing is shared with
// other processes.
static std::mutex g_gestaltLock;

#if !__LP64__
SelectorFunctionUPP NewSelectorFunctionUPP(SelectorFunctionProcPtr userRoutine) { return userRoutine; }
void DisposeSelectorFunctionUPP(SelectorFunctionUPP userUPP) { (void) userUPP; }
OSErr InvokeSelectorFunctionUPP(OSType selector, long* response, SelectorFunctionUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(selector, response);
}
#endif
static std::map<OSType, SInt32>& gestaltOverrides()
{
	static auto* m = new std::map<OSType, SInt32>;
	return *m;
}

static std::map<OSType, SelectorFunctionUPP>& gestaltFunctions()
{
	static auto* m = new std::map<OSType, SelectorFunctionUPP>;
	return *m;
}

static bool hasFunction(OSType selector)
{
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	return gestaltFunctions().count(selector) != 0;
}

OSErr NewGestalt(OSType selector, SelectorFunctionUPP gestaltFunction)
{
	SInt32 existing;
	if (!gestaltFunction)
		return paramErr;
	if (hasFunction(selector) || Gestalt(selector, &existing) == noErr)
		return gestaltDupSelectorErr;
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	gestaltFunctions()[selector] = gestaltFunction;
	return noErr;
}

// A selector that only has a value has no function to hand back: *oldGestaltFunction is NULL then
OSErr ReplaceGestalt(OSType selector, SelectorFunctionUPP gestaltFunction, SelectorFunctionUPP* oldGestaltFunction)
{
	SInt32 existing;
	if (oldGestaltFunction)
		*oldGestaltFunction = nullptr;
	if (!gestaltFunction)
		return paramErr;
	if (!hasFunction(selector) && Gestalt(selector, &existing) != noErr)
		return gestaltUndefSelectorErr;
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	auto it = gestaltFunctions().find(selector);
	if (it != gestaltFunctions().end() && oldGestaltFunction)
		*oldGestaltFunction = it->second;
	gestaltFunctions()[selector] = gestaltFunction;
	gestaltOverrides().erase(selector);
	return noErr;
}

OSErr NewGestaltValue(OSType selector, SInt32 newValue)
{
	SInt32 existing;
	if (hasFunction(selector) || Gestalt(selector, &existing) == noErr)
		return gestaltDupSelectorErr;
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	gestaltOverrides()[selector] = newValue;
	return noErr;
}

// The selector has to exist, an installed one or one the system answers
OSErr ReplaceGestaltValue(OSType selector, SInt32 replacementValue)
{
	SInt32 existing;
	if (!hasFunction(selector) && Gestalt(selector, &existing) != noErr)
		return gestaltUndefSelectorErr;
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	gestaltFunctions().erase(selector);
	gestaltOverrides()[selector] = replacementValue;
	return noErr;
}

OSErr SetGestaltValue(OSType selector, SInt32 newValue)
{
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	gestaltFunctions().erase(selector);
	gestaltOverrides()[selector] = newValue;
	return noErr;
}

// Removes what the application installed or replaced; the system's own answer, if there is one, is back
OSErr DeleteGestaltValue(OSType selector)
{
	std::lock_guard<std::mutex> lock(g_gestaltLock);
	gestaltFunctions().erase(selector);
	gestaltOverrides().erase(selector);
	return noErr;
}

OSErr Gestalt(OSType type, SInt32* value)
{
	// No response pointer is not a supported call. macOS does not define
	// what happens (it usually returns noErr but has been seen to fault);
	// reporting paramErr is the conservative choice.
	if (!value)
		return paramErr;
	*value = 0;
	{
		std::lock_guard<std::mutex> lock(g_gestaltLock);
		auto it = gestaltOverrides().find(type);
		if (it != gestaltOverrides().end())
		{
			*value = it->second;
			return noErr;
		}
	}
	SelectorFunctionUPP function = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_gestaltLock);
		auto it = gestaltFunctions().find(type);
		if (it != gestaltFunctions().end())
			function = it->second;
	}
	if (function)  // called without the lock: it may call Gestalt itself
		return _MixedModeCallableProc(function)(type, value);
#ifdef __ppc__
	if (processorSelector(type, value))
		return noErr;
#endif
	switch (type)
	{
	case gestaltSystemVersion:
	case gestaltSystemVersionMajor:
	case gestaltSystemVersionMinor:
	case gestaltSystemVersionBugFix:
	{
		// The selectors report the macOS product version, the same string
		// NSProcessInfo and SystemVersion.plist report, never the Darwin
		// kernel release (KERN_OSRELEASE).
		char version[64] = {};
		size_t version_len = sizeof(version) - 1;
		int maj = 0, min = 0, patch = 0;

		if (sysctlbyname("kern.osproductversion", version, &version_len, nullptr, 0) != 0)
			return gestaltUnknownErr;
		if (sscanf(version, "%d.%d.%d", &maj, &min, &patch) < 1 || maj < 0 || maj > 99 || min < 0 || patch < 0)
			return gestaltUnknownErr;

		if (type == gestaltSystemVersion)
			*value = packedSystemVersion(maj, min, patch);
		else if (type == gestaltSystemVersionMajor)
			*value = maj;
		else if (type == gestaltSystemVersionMinor)
			*value = min;
		else
			*value = patch;
		// Without this the version selectors fall into the architecture case below and are overwritten.
		break;
	}
	case gestaltSysArchitecture:
#ifdef __powerpc__
		*value = gestaltPowerPC;
#elif defined(__x86_64__) || defined(__i386__)
		*value = gestaltIntel;
#endif
		break;
	case gestaltOpenTpt:
		// Open Transport is there: the TCP/IP stack on BSD sockets, present and loaded. Open Transport answers this
		// selector on Mac OS X up to 10.6 (Gestalt.h of the 10.4 SDK defines the masks and says every version
		// defines it); macOS 10.14 does not answer it. Applications of the older systems refuse to start without
		// the answer, so the older behaviour is kept. AppleTalk is not offered.
		// Test: tests/src/gestalt_standard_selectors.c
		*value = gestaltOpenTptPresentMask | gestaltOpenTptLoadedMask | gestaltOpenTptTCPPresentMask | gestaltOpenTptTCPLoadedMask;
		break;
	case gestaltOpenTptVersions:
		// The Open Transport version as a NumVersion: 1.3, final release. Gestalt.h only says the selector exists
		// from Open Transport 1.1 and that the response is a NumVersion; programs compare it with a minimum
		// (1.1.1). The value is an inference (tier 4, approved by the maintainer): it is above every minimum such
		// programs ask for.
		// Test: tests/src/gestalt_standard_selectors.c
		*value = 0x01308000;
		break;
	default:
		for (const auto& entry : kStandardSelectors)
		{
			if (entry.selector == type)
			{
				*value = entry.value;
				return noErr;
			}
		}
		*value = 0;
		return gestaltUndefSelectorErr;
	}
	return 0;
}
