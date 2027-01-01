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

#include <string.h>
#include <limits.h>
#include <stdlib.h>
#include <HIServices/Processes.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <LaunchServices/LSOpen.h>
#include <atomic>
#include <CarbonCore/MacErrors.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <cstring>
#include <cstddef>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFBundle.h>
#include <stdio.h>
#include <ctype.h>
#include <iostream>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <libproc.h>
#include <sys/sysctl.h>
#include <sys/time.h>

#define STUB() // TODO
#ifndef PATH_MAX
#	define PATH_MAX	4096
#endif

// TODO: 99% of these should be rewritten to call LaunchServices instead

// CFStringRef kCFBundleExecutableKey = CFSTR("kCFBundleExecutableKey");
// CFStringRef kCFBundleNameKey = CFSTR("kCFBundleNameKey");
// CFStringRef kCFBundleIdentifierKey = CFSTR("kCFBundleIdentifierKey");

// The Process Manager sits on top of LaunchServices: a process serial number is
// the process' ASN split into (high, low) parts, and everything else is looked
// up with the LaunchServices application information calls.

// Resolves a serial number (including kCurrentProcess) to a live process.
static OSErr resolvePID(const ProcessSerialNumber* psn, pid_t* pid)
{
	if (!psn)
		return paramErr;

	if (psn->highLongOfPSN == 0 && psn->lowLongOfPSN == kCurrentProcess)
	{
		*pid = getpid();
		return noErr;
	}
	if (psn->highLongOfPSN != 0 || psn->lowLongOfPSN == kNoProcess
		|| psn->lowLongOfPSN > 0x7fffffffu)
	{
		return procNotFound;
	}

	if (kill((pid_t) psn->lowLongOfPSN, 0) != 0 && errno != EPERM)
		return procNotFound;

	*pid = (pid_t) psn->lowLongOfPSN;
	return noErr;
}

static CFTypeRef copyInfoItem(pid_t pid, CFStringRef key)
{
	CFTypeRef asn = _LSASNCreateWithPid(nullptr, pid);
	CFTypeRef value = _LSCopyApplicationInformationItem(kLSDefaultSessionID, asn, key);
	CFRelease(asn);
	return value;
}

OSStatus CopyProcessName(const ProcessSerialNumber* psn, CFStringRef* name)
{
	pid_t pid;
	OSErr err;

	if (!name)
		return paramErr;
	*name = nullptr;

	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	*name = (CFStringRef) copyInfoItem(pid, _kLSDisplayNameKey);
	return *name ? noErr : procNotFound;
}

void ExitToShell()
{
	exit(0);
}

#if !__LP64__
OSErr MacGetCurrentProcess(ProcessSerialNumber* PSN)
{
	return GetCurrentProcess(PSN);
}
#endif

OSErr GetCurrentProcess(ProcessSerialNumber* psn)
{
	if (!psn)
		return paramErr;

	CFTypeRef asn = _LSASNCreateWithPid(nullptr, getpid());
	UInt32 high, low;
	bool ok = _LSASNExtractHighAndLowParts(asn, &high, &low);
	CFRelease(asn);
	if (!ok)
		return procNotFound;

	psn->highLongOfPSN = high;
	psn->lowLongOfPSN = low;
	return noErr;
}

// The frontmost process as last requested through SetFrontProcess: the fallback for when the
// window system cannot say which process has the input focus.
static std::atomic<pid_t> g_frontPID(0);

static bool processExists(pid_t pid)
{
	return pid > 0 && (kill(pid, 0) == 0 || errno == EPERM);
}

OSErr GetFrontProcess(ProcessSerialNumber* psn)
{
	if (!psn)
		return paramErr;

	// CoreGraphics (the window system layer) knows the process that really has the focus where
	// the display server tells (X11) or where processes report it (Wayland).
	pid_t front = 0;
	if (_CGSGetFrontProcess(&front) == kCGErrorSuccess && processExists(front))
	{
		if (GetProcessForPID(front, psn) == noErr)
			return noErr;
	}

	// Without an answer: the process SetFrontProcess activated last, else this one.
	front = g_frontPID.load();
	if (processExists(front))
		return GetProcessForPID(front, psn);
	return GetCurrentProcess(psn);
}

OSErr GetNextProcess(ProcessSerialNumber* psn)
{
	if (!psn)
		return paramErr;

	pid_t after = 0;
	if (psn->highLongOfPSN == 0 && psn->lowLongOfPSN == kNoProcess)
		after = 0;
	else
	{
		OSErr err = resolvePID(psn, &after);
		if (err != noErr)
			return err;
	}

	CFArrayRef list = _LSCopyApplicationArray(kLSDefaultSessionID);
	if (!list)
		return procNotFound;

	OSErr result = procNotFound;
	for (CFIndex i = 0; i < CFArrayGetCount(list); i++)
	{
		UInt32 high, low;
		if (_LSASNExtractHighAndLowParts(CFArrayGetValueAtIndex(list, i), &high, &low) && low > (UInt32) after)
		{
			psn->highLongOfPSN = high;
			psn->lowLongOfPSN = low;
			result = noErr;
			break;
		}
	}
	CFRelease(list);
	// QUIRK: at the end of the list the serial number becomes kNoProcess ({ 0, 0 }) as well as the result being
	// procNotFound. Evidence: black-box observation on macOS 26.7.3 (tier 2).
	// Test: tests/ppc-appservices/pm.c (the end of the list is kNoProcess).
	if (result == procNotFound)
	{
		psn->highLongOfPSN = 0;
		psn->lowLongOfPSN = kNoProcess;
	}
	return result;
}

OSStatus GetProcessForPID(pid_t pid, ProcessSerialNumber* psn)
{
	if (!psn)
		return paramErr;
	if (pid <= 0 || (kill(pid, 0) != 0 && errno != EPERM))
		return procNotFound;

	CFTypeRef asn = _LSASNCreateWithPid(nullptr, pid);
	UInt32 high, low;
	bool ok = _LSASNExtractHighAndLowParts(asn, &high, &low);
	CFRelease(asn);
	if (!ok)
		return procNotFound;

	psn->highLongOfPSN = high;
	psn->lowLongOfPSN = low;
	return noErr;
}

// The ticks (a sixtieth of a second) since the system started at the moment the process started
static UInt32 launchTicks(pid_t pid)
{
	struct proc_bsdinfo info;
	struct timeval boot;
	size_t size = sizeof(boot);
	int mib[2] = { CTL_KERN, KERN_BOOTTIME };

	if (proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, sizeof(info)) != (int) sizeof(info) || sysctl(mib, 2, &boot, &size, nullptr, 0) != 0)
		return 1;

	int64_t seconds = (int64_t) info.pbi_start_tvsec - boot.tv_sec;

	return seconds > 0 ? (UInt32) (seconds * 60 + info.pbi_start_tvusec / 16667) : 1;
}

// QUIRK: the length of the record is not checked (59, 64 and 72 bytes of the extended record all work, and a
// record of 72 bytes gets the fields of the one of 60); the fields that fit in the length are filled. The type
// is 'APPL' and the signature '????', the mode is that of a 32-bit application that is aware of high-level
// events and can be in the background, and the application file is the executable (with its volume, its parent
// directory ID and its name). Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2).
// Test: tests/src/process_information.c
// The application file of a process the Carbon launcher for classic programs (LaunchCFMApp) runs: the program it loaded, not its own
// executable. The launcher says it once at start-up; the Process Manager's calls then report that file as the application, as they would
// for a program the system launched itself (Inside Macintosh: Processes, "Process Manager": the process's application file).
static char* g_applicationFile;

extern "C" __attribute__((visibility("default"))) void _HIProcessSetApplicationFile(const char* path)
{
	// the launcher says it once at start-up, before the program runs; the path is kept in a copy of its own
	char* copy = path ? strdup(path) : nullptr;

	free(g_applicationFile);
	g_applicationFile = copy;
}

// The application bundle of the process, or its executable file if it is not in a bundle.
OSStatus GetProcessBundleLocation(const ProcessSerialNumber* psn, FSRef* location)
{
	pid_t pid;
	OSErr err;

	if (!location)
		return paramErr;
	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	if (pid == getpid() && g_applicationFile != nullptr)
		return FSPathMakeRef((const UInt8*) g_applicationFile, location, nullptr);

	CFStringRef path = (CFStringRef) copyInfoItem(pid, _kLSBundlePathKey);
	if (!path)
		path = (CFStringRef) copyInfoItem(pid, _kLSExecutablePathKey);
	if (!path)
		return procNotFound;

	char buf[PATH_MAX];
	bool ok = CFStringGetFileSystemRepresentation(path, buf, sizeof(buf));
	CFRelease(path);
	return ok ? FSPathMakeRef((const UInt8*) buf, location, nullptr) : fnfErr;
}

OSErr GetProcessInformation(const ProcessSerialNumber* psn, ProcessInfoRec* pi)
{
	pid_t pid;
	OSErr err;

	if (!pi)
		return paramErr;

	UInt32 length = pi->processInfoLength;

	if (length < offsetof(ProcessInfoRec, processNumber))
		return paramErr;
	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	// The record is built on its own and as much of it as the length allows is handed out
	ProcessInfoRec out;

	memset(&out, 0, sizeof(out));
	StringPtr nameBuf = pi->processName;
	void* appFile = length >= sizeof(ProcessInfoRec) ? (void*) pi->processAppRef : nullptr;

	out.processInfoLength = length;
	out.processName = nameBuf;
	out.processAppRef = (FSRef*) appFile;

	err = GetProcessForPID(pid, &out.processNumber);
	if (err != noErr)
		return err;

	out.processType = 'APPL';
	out.processSignature = '????';
	out.processMode = modeCanBackground | modeGetFrontClicks | mode32BitCompatible | modeHighLevelEventAware | modeLocalAndRemoteHLEvents;
	out.processLaunchDate = launchTicks(pid);

	if (nameBuf)
	{
		CFStringRef name = nullptr;

		if (pid == getpid() && g_applicationFile != nullptr)
		{
			const char* base = strrchr(g_applicationFile, '/');

			name = CFStringCreateWithCString(nullptr, base ? base + 1 : g_applicationFile, kCFStringEncodingUTF8);
		}
		if (!name)
			name = (CFStringRef) copyInfoItem(pid, _kLSDisplayNameKey);
		nameBuf[0] = 0;
		if (name)
		{
			CFIndex used = 0;
			CFStringGetBytes(name, CFRangeMake(0, CFStringGetLength(name)), kCFStringEncodingMacRoman, '?', false, nameBuf + 1, 255, &used);
			nameBuf[0] = (unsigned char) used;
			CFRelease(name);
		}
	}
#ifndef __LP64__
	if (appFile)
	{
		char path[PROC_PIDPATHINFO_MAXSIZE];
		FSRef ref;
		FSSpec spec;

		memset(&spec, 0, sizeof(spec));
		bool own = pid == getpid() && g_applicationFile != nullptr;

		if (own)
			strlcpy(path, g_applicationFile, sizeof(path));
		if ((own || proc_pidpath(pid, path, sizeof(path)) > 0) && FSPathMakeRef((const UInt8*) path, &ref, nullptr) == noErr &&
			FSGetCatalogInfo(&ref, kFSCatInfoNone, nullptr, nullptr, &spec, nullptr) == noErr)
			*(FSSpec*) appFile = spec;
	}
#endif
	memcpy(pi, &out, length < sizeof(out) ? length : sizeof(out));
	return noErr;
}

OSStatus GetProcessPID(const ProcessSerialNumber* psn, pid_t* pid)
{
	if (!pid)
		return paramErr;
	return resolvePID(psn, pid);
}

// Whether the application of the process has not been hidden (ShowHideProcess()); the hidden state is the one
// the application publishes through CoreGraphics. A process that does not exist is not visible.
Boolean IsProcessVisible(const ProcessSerialNumber* psn)
{
	pid_t pid;

	if (!psn || resolvePID(psn, &pid) != noErr)
		return false;
	return !_CGSProcessIsHidden(pid);
}

OSErr KillProcess(const ProcessSerialNumber* psn)
{
	if (kill(psn->lowLongOfPSN, SIGTERM) == -1)
		return makeOSStatus(errno);
	
	return noErr;
}

// LaunchApplication() starts the application of launchAppSpec the way LaunchServices starts one (LSOpenApplication) and reports the new
// process in launchProcessSN (Inside Macintosh: Processes, "LaunchApplication"). The launchContinue flag says whether the calling
// application goes on; it is for the caller to act on (a Carbon program goes on, which is what the call does here, and the classic
// layer ends its own program when the flag is clear). FSSpec is a 32-bit type, so only the 32-bit interface has the call.
#if __LP64__
OSErr LaunchApplication(LaunchParamBlockRec* launch)
{
	return unimpErr;
}
#else
OSErr LaunchApplication(LaunchParamBlockRec* launch)
{
	FSRef application;
	LSApplicationParameters parameters;
	ProcessSerialNumber psn;
	OSErr error;
	OSStatus status;

	if (!launch || launch->launchBlockID != extendedBlock || launch->launchEPBLength != extendedBlockLen || !launch->launchAppSpec)
		return paramErr;
	error = FSpMakeFSRef(launch->launchAppSpec, &application);
	if (error == fnfErr)
	{
		// An application that has only a resource fork, unpacked as its "._name" sidecar, is a file with an empty data fork. Opening
		// a fork of it makes the data file (the File Manager's rule for such a file), which a launch needs.
		SInt16 fork;
		if (FSpOpenRF(launch->launchAppSpec, fsRdPerm, &fork) == noErr)
		{
			FSClose(fork);
			error = FSpMakeFSRef(launch->launchAppSpec, &application);
		}
	}
	if (error != noErr)
		return error;

	memset(&parameters, 0, sizeof(parameters));
	parameters.version = 0;
	parameters.flags = kLSLaunchDefaults | ((launch->launchControlFlags & launchDontSwitch) ? kLSLaunchDontSwitch : 0);
	parameters.application = &application;
	// A file with classic code is a program of the Process Manager whatever its Finder type is (LaunchServices takes applications of type 'APPL' only)
	status = _LSOpenClassicProgram(&application, &psn);
	if (status == kLSNoExecutableErr)
		status = LSOpenApplication(&parameters, &psn);
	if (status != noErr)
		return (status >= -32768 && status <= 32767) ? (OSErr) status : (OSErr) procNotFound;
	launch->launchProcessSN = psn;
	return noErr;
}
#endif

CFDictionaryRef ProcessInformationCopyDictionary(const ProcessSerialNumber *PSN, UInt32 infoToReturn)
{
	STUB();
	
	CFStringRef name, path;
	CFMutableDictionaryRef dict;
	OSStatus status;
	CFNumberRef pid;
	
	status = CopyProcessName(PSN, &name);
	if (status != noErr)
		return nullptr;

	pid_t realPID;
	if (resolvePID(PSN, &realPID) != noErr)
	{
		CFRelease(name);
		return nullptr;
	}
	path = (CFStringRef) copyInfoItem(realPID, _kLSExecutablePathKey);
	if (!path)
	{
		CFRelease(name);
		return nullptr;
	}
	
	dict = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	pid = CFNumberCreate(nullptr, kCFNumberLongType, &PSN->lowLongOfPSN);
	
	CFDictionaryAddValue(dict, CFSTR("PSN"), pid);
	CFDictionaryAddValue(dict, CFSTR("pid"), pid);
	CFDictionaryAddValue(dict, CFSTR("LSBackgroundOnly"), kCFBooleanFalse);
	CFDictionaryAddValue(dict, CFSTR("IsHiddenAttr"), kCFBooleanFalse);
	CFDictionaryAddValue(dict, CFSTR("RequiresCarbon"), kCFBooleanFalse);
	CFDictionaryAddValue(dict, kCFBundleNameKey, name);
	CFDictionaryAddValue(dict, kCFBundleExecutableKey, path);
	
	CFRelease(pid);
	CFRelease(name);
	CFRelease(path);
	
	return dict;
}

OSErr SameProcess(const ProcessSerialNumber* psn1, const ProcessSerialNumber* psn2, Boolean* result)
{
	if (!psn1 || !psn2 || !result)
		return paramErr;

	// An unresolvable serial number is simply not the same process.
	pid_t pid1, pid2;
	*result = resolvePID(psn1, &pid1) == noErr && resolvePID(psn2, &pid2) == noErr && pid1 == pid2;
	return noErr;
}

OSErr SetFrontProcess(const ProcessSerialNumber* psn)
{
	return SetFrontProcessWithOptions(psn, 0);
}

OSErr SetFrontProcessWithOptions(const ProcessSerialNumber* psn, OptionBits opts)
{
	pid_t pid;
	OSErr err;

	if (opts & ~(OptionBits) (kSetFrontProcessFrontWindowOnly | kSetFrontProcessCausedByUser))
		return paramErr;

	// The system process is accepted and left alone.
	if (psn && psn->highLongOfPSN == 0 && psn->lowLongOfPSN == kSystemProcess)
		return noErr;

	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	// QUIRK: an application of the window system that is prohibited from being in the foreground
	// (a bundle with LSBackgroundOnly, or a program outside any bundle) cannot be made the front
	// process: the call fails with -606 and nothing changes.
	// Not documented. Evidence: black-box observation on macOS 10.14.4 and 26.7.3 (tier 2),
	// mac-probes/front-process (the target an LSBackgroundOnly application; the same call to an
	// LSUIElement application succeeds and makes it the front process). A process that never
	// connected to the window system (a command-line tool) is not rejected.
	// Test: tests/front-process (cases errors: the background-only target answers -606).
	static const OSErr kProcessCannotBeFront = -606;

	// CoreGraphics (the window system layer) keeps the front process, the menu bar owner and the
	// activation policy each application published (what kind of application a process is, so
	// whether it is refused). It changes the front process and, for a regular application, the
	// menu bar owner when the call returns, then asks the window system to move the input focus to
	// the process' windows. The focus is a request: the window manager or compositor decides, so
	// only a bad argument or a prohibited process is an error.
	CGError cgError = _CGSRequestFrontApplication(
		pid, (opts & kSetFrontProcessFrontWindowOnly) ? kCGSRequestFrontProcessFrontWindowOnly : 0);
	if (cgError == kCGErrorInvalidOperation)
		return kProcessCannotBeFront;
	if (cgError == kCGErrorIllegalArgument)
		return paramErr;

	g_frontPID.store(pid);
	return noErr;
}

// Asks the application of the process to hide or show its windows. The request is carried out by the
// application, so success means the request was made. A process that is not an application of the window
// system is procNotFound.
OSErr ShowHideProcess(const ProcessSerialNumber* psn, Boolean visible)
{
	pid_t pid;
	OSErr err;

	if (!psn)
		return paramErr;
	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	CGError error = _CGSSendProcessCommand(pid, visible ? kCGSProcessCommandUnhide : kCGSProcessCommandHide);

	return error == kCGErrorSuccess ? noErr : procNotFound;
}

OSStatus TransformProcessType(const ProcessSerialNumber* psn, UInt32 type)
{
	CFStringRef newType;
	pid_t pid;
	OSErr err;

	switch (type)
	{
		case kProcessTransformToForegroundApplication:
			newType = _kLSApplicationForegroundTypeKey;
			break;
		case kProcessTransformToBackgroundApplication:
			newType = _kLSApplicationBackgroundOnlyTypeKey;
			break;
		case kProcessTransformToUIElementApplication:
			newType = _kLSApplicationUIElementTypeKey;
			break;
		default:
			return paramErr;
	}

	err = resolvePID(psn, &pid);
	if (err != noErr)
		return err;

	// QUIRK: transforming a process to the type it already has fails with
	// paramErr. Not documented. Evidence: black-box observation on macOS
	// 10.14.4 (i386, x86_64) and 26.7.3 (tier 2): a command-line process
	// (initially background-only) got paramErr for Background, noErr for
	// UIElement, noErr for Foreground, paramErr for Foreground again and noErr
	// for Background. Test: tests/src/process_manager.c (transform to the
	// current type).
	CFStringRef current = (CFStringRef) copyInfoItem(pid, _kLSApplicationTypeKey);
	bool same = current && CFEqual(current, newType);
	if (current)
		CFRelease(current);
	if (same)
		return paramErr;

	CFTypeRef asn = _LSASNCreateWithPid(nullptr, pid);
	OSStatus status = _LSSetApplicationInformationItem(kLSDefaultSessionID, asn, _kLSApplicationTypeKey, newType, nullptr);
	CFRelease(asn);

	// The window system is told when the program stops being a foreground one: it then asks for no keyboard focus
	if (status == noErr && type != kProcessTransformToForegroundApplication && pid == getpid())
		_CGSSetProcessActivationPolicy(type == kProcessTransformToUIElementApplication ? 1 /* accessory */ : 2 /* prohibited */);

	// Becoming a foreground application concerns the window system too: it goes through
	// CPSEnableForegroundOperation (as on macOS), which publishes the process as a regular
	// application of the window system. Only the calling process can do that for itself.
	if (status == noErr && type == kProcessTransformToForegroundApplication && pid == getpid())
	{
		CPSProcessSerNum self = { 0, (uint32_t) pid };
		CPSEnableForegroundOperation(&self, 0, 0, 0, 0);
	}
	return status;
}

OSErr WakeUpProcess(const ProcessSerialNumber* psn)
{
	STUB();
	return noErr;
}

