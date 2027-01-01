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

#include "LSDMachProtocol.h"
#if !LSD_USE_MACH_TRANSPORT
#include <xpc/xpc.h>
#include <xpc/private.h>
#include <CoreFoundation/CFXPCBridge.h>
#include <dispatch/dispatch.h>
#include <Block.h>
#endif
#include <LaunchServices/LaunchServices.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <CoreFoundation/CFPriv.h>
#include <CoreFoundation/CFBundlePriv.h>
#include <CoreFoundation/CFDate.h>
#include <CarbonCore/MacErrors.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <libproc.h>

#include "LSDProtocol.h"

#if !LSD_USE_MACH_TRANSPORT
static xpc_connection_t getLSDConnection(void);
static pid_t registeredProcess(const char* operation, const audit_token_t* token);
#endif
static CFTypeRef g_ourASN;

static CFStringRef g_applicationType = NULL;
static pthread_mutex_t g_typeLock = PTHREAD_MUTEX_INITIALIZER; // guards g_applicationType
#ifdef __BLOCKS__
static LSServerConnectionAllowedBlock g_connectionAllowedBlock = NULL;
#endif

CFDictionaryRef _LSApplicationCheckIn(LSSessionID sessionID, CFDictionaryRef applicationInfo)
{
#if LSD_USE_MACH_TRANSPORT
	// launchservicesd's Mach service (LSDMachProtocol.h) has no check-in operation, so there is no session to join:
	// the answer is the one for a check-in that did not execute.
	return NULL;
#else
	if (sessionID != kLSDefaultSessionID || !applicationInfo ||
	    (g_connectionAllowedBlock && !g_connectionAllowedBlock(applicationInfo)))
		return NULL;

	CFMutableDictionaryRef modAppInfo = CFDictionaryCreateMutableCopy(NULL, 0, applicationInfo);
	if (!modAppInfo)
		return NULL;

	pid_t pid = registeredProcess(LSD_OP_ASN_CHECKIN, NULL);
	LSASNRef asn = pid > 0 ? _LSASNCreateWithPid(NULL, pid) : NULL;
	if (!asn) {
		CFRelease(modAppInfo);
		return NULL;
	}

	if (!CFDictionaryContainsKey(modAppInfo, _kLSArchitectureKey))
	{
#if defined(__x86_64__)
		CFDictionaryAddValue(modAppInfo, _kLSArchitectureKey, _kLSArchitecturex86_64Value);
#elif defined(__i386__)
		CFDictionaryAddValue(modAppInfo, _kLSArchitectureKey, _kLSArchitecturei386Value);
#elif defined(__ppc__)
		CFDictionaryAddValue(modAppInfo, _kLSArchitectureKey, _kLSArchitecturePowerPCValue);
#elif defined(__ppc64__)
		CFDictionaryAddValue(modAppInfo, _kLSArchitectureKey, _kLSArchitecturePowerPC64Value);
#else
		CFDictionaryAddValue(modAppInfo, _kLSArchitectureKey, _kLSArchitectureUnknownValue);
#endif
	}

	if (!CFDictionaryContainsKey(modAppInfo, _kLSExecutablePathKey))
	{
		CFStringRef path = CFStringCreateWithFileSystemRepresentation(NULL, _CFProcessPath());
		CFDictionaryAddValue(modAppInfo, _kLSExecutablePathKey, path);
		CFRelease(path);
	}

	CFDictionarySetValue(modAppInfo, _kLSASNKey, asn);
	CFDictionarySetValue(modAppInfo, _kLSPIDKey, asn);
	pthread_mutex_lock(&g_typeLock);
	if (!g_ourASN)
		g_ourASN = CFRetain(asn);
	pthread_mutex_unlock(&g_typeLock);
	CFRelease(asn);

	if (!CFDictionaryContainsKey(modAppInfo, _kLSDisplayNameKey) &&
		!CFDictionaryContainsKey(modAppInfo, _kCFBundleDisplayNameKey) &&
		!CFDictionaryContainsKey(modAppInfo, kCFBundleNameKey))
	{
		// TODO: Generate app name from bundle path / process path etc.
	}

	if (!CFDictionaryContainsKey(modAppInfo, _kLSCheckInTimeKey))
	{
		CFDateRef now = CFDateCreate(NULL, CFAbsoluteTimeGetCurrent());
		CFDictionaryAddValue(modAppInfo, _kLSCheckInTimeKey, now);
		CFRelease(now);
	}

	if (!CFDictionaryContainsKey(modAppInfo, _kLSApplicationTypeKey))
	{
		pthread_mutex_lock(&g_typeLock);
		if (!g_applicationType)
			g_applicationType = _kLSApplicationForegroundTypeKey;
		CFDictionaryAddValue(modAppInfo, _kLSApplicationTypeKey, g_applicationType);
		pthread_mutex_unlock(&g_typeLock);
	}

	return modAppInfo;
#endif
}

CFTypeRef _LSGetCurrentApplicationASN(void)
{
	pthread_mutex_lock(&g_typeLock);
	CFTypeRef asn = g_ourASN;
	pthread_mutex_unlock(&g_typeLock);
	return asn;
}

LSASNRef _LSCopyLSASNForAuditToken(LSSessionID sessionID, audit_token_t token)
{
#if !LSD_USE_MACH_TRANSPORT
	if (sessionID == kLSDefaultSessionID) {
		pid_t pid = registeredProcess(LSD_OP_ASN_LOOKUP, &token);
		if (pid > 0)
			return _LSASNCreateWithPid(NULL, pid);
	}
#endif
	return NULL;
}

LSASNRef _LSCopyFrontApplication(LSSessionID sessionID)
{
	// Darling has no notion of application focus yet, so there is no
	// frontmost application to report. NULL is the "no front
	// application" answer for this API; callers must already tolerate it.
	return NULL;
}

// Returns the PID an ASN refers to, or -1 if it is not a valid ASN.
static pid_t asnToPid(LSASNRef asn)
{
	long pid;
	if (!asn || CFGetTypeID(asn) != CFNumberGetTypeID() || !CFNumberGetValue(asn, kCFNumberLongType, &pid))
		return -1;
	return (pid > 0 && pid <= 0x7fffffff) ? (pid_t) pid : -1;
}

static bool processExists(pid_t pid)
{
	return kill(pid, 0) == 0 || errno == EPERM;
}

static CFStringRef copyTypeKeyForSelf(void)
{
	CFStringRef type;
	pthread_mutex_lock(&g_typeLock);
	// A process that never checked in as an application is not a foreground one.
	type = g_applicationType ? g_applicationType : _kLSApplicationBackgroundOnlyTypeKey;
	pthread_mutex_unlock(&g_typeLock);
	return type;
}

// The path of the Mach-O executable a process runs. /proc/<pid>/exe would name
// Darling's loader, so the kernel's own answer is used.
static CFStringRef copyProcessExecutablePath(pid_t pid)
{
	char buf[PROC_PIDPATHINFO_MAXSIZE];
	int len = proc_pidpath((int) pid, buf, sizeof(buf));

	if (len <= 0)
		return NULL;
	buf[len < (int) sizeof(buf) ? len : (int) sizeof(buf) - 1] = 0;
	return CFStringCreateWithCString(NULL, buf, kCFStringEncodingUTF8);
}

// A running app's bundle can be located from the kernel's executable path.
static CFBundleRef copyProcessApplicationBundle(CFStringRef exePath)
{
	if (!exePath)
		return NULL;

	CFRange component = CFStringFind(exePath, CFSTR(".app/Contents/MacOS/"), kCFCompareBackwards);
	if (component.location == kCFNotFound)
		return NULL;

	CFStringRef path = CFStringCreateWithSubstring(NULL, exePath, CFRangeMake(0, component.location + 4));
	CFURLRef url = path ? CFURLCreateWithFileSystemPath(NULL, path, kCFURLPOSIXPathStyle, true) : NULL;
	CFBundleRef bundle = url ? CFBundleCreate(NULL, url) : NULL;
	if (url)
		CFRelease(url);
	if (path)
		CFRelease(path);
	return bundle;
}

static CFStringRef copyProcessBundleIdentifier(pid_t pid)
{
	CFStringRef path = copyProcessExecutablePath(pid);
	CFBundleRef bundle = copyProcessApplicationBundle(path);
	CFStringRef value = bundle ? CFBundleGetIdentifier(bundle) : NULL;
	if (value && CFStringGetLength(value) > 0)
		CFRetain(value);
	else
		value = NULL;
	if (bundle)
		CFRelease(bundle);
	if (path)
		CFRelease(path);
	return value;
}

// The directory of the application bundle a process runs from, NULL if it has none.
static CFStringRef copyProcessBundlePath(pid_t pid)
{
	CFStringRef path = copyProcessExecutablePath(pid);
	CFBundleRef bundle = copyProcessApplicationBundle(path);
	CFURLRef url = bundle ? CFBundleCopyBundleURL(bundle) : NULL;
	CFStringRef value = url ? CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle) : NULL;
	if (url)
		CFRelease(url);
	if (bundle)
		CFRelease(bundle);
	if (path)
		CFRelease(path);
	return value;
}

// An application's display name, its bundle name, or the executable's file name.
static CFStringRef copyProcessDisplayName(CFStringRef exePath)
{
	CFBundleRef bundle = copyProcessApplicationBundle(exePath);
	if (bundle)
	{
		CFTypeRef value = CFBundleGetValueForInfoDictionaryKey(bundle, _kCFBundleDisplayNameKey);
		if (!value || CFGetTypeID(value) != CFStringGetTypeID() || CFStringGetLength(value) == 0)
			value = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
		if (value && CFGetTypeID(value) == CFStringGetTypeID() && CFStringGetLength(value) > 0)
			CFRetain(value);
		else
			value = NULL;
		CFRelease(bundle);
		if (value)
			return value;
	}

	CFRange slash = CFStringFind(exePath, CFSTR("/"), kCFCompareBackwards);
	CFIndex start = slash.location == kCFNotFound ? 0 : slash.location + 1;
	return CFStringCreateWithSubstring(NULL, exePath, CFRangeMake(start, CFStringGetLength(exePath) - start));
}

OSStatus _LSSetApplicationInformationItem(int sessionID, LSASNRef asn, CFStringRef key, CFStringRef value, CFDictionaryRef *info)
{
	if (info)
		*info = NULL;

	if (asnToPid(asn) != getpid() || !key || !CFEqual(key, _kLSApplicationTypeKey))
		return unimpErr; // changing other processes needs a registry in lsd

	if (!value || !(CFEqual(value, _kLSApplicationForegroundTypeKey)
		|| CFEqual(value, _kLSApplicationBackgroundOnlyTypeKey)
		|| CFEqual(value, _kLSApplicationUIElementTypeKey)))
	{
		return paramErr;
	}

	pthread_mutex_lock(&g_typeLock);
	if (CFEqual(value, _kLSApplicationForegroundTypeKey))
		g_applicationType = _kLSApplicationForegroundTypeKey;
	else if (CFEqual(value, _kLSApplicationBackgroundOnlyTypeKey))
		g_applicationType = _kLSApplicationBackgroundOnlyTypeKey;
	else
		g_applicationType = _kLSApplicationUIElementTypeKey;
	pthread_mutex_unlock(&g_typeLock);

	if (info)
		*info = _LSCopyApplicationInformation(sessionID, asn, 0);
	return noErr;
}

CFTypeRef _LSCopyApplicationInformationItem(int sessionID, CFTypeRef asn, CFStringRef what)
{
	pid_t pid = asnToPid(asn);
	if (pid < 0 || !what || !processExists(pid))
		return NULL;

	if (CFEqual(what, _kLSASNKey))
		return CFRetain(asn);
	if (CFEqual(what, _kLSPIDKey))
	{
		long lpid = pid;
		return CFNumberCreate(NULL, kCFNumberLongType, &lpid);
	}
	if (CFEqual(what, _kLSExecutablePathKey))
		return copyProcessExecutablePath(pid);
	if (CFEqual(what, kCFBundleIdentifierKey))
		return copyProcessBundleIdentifier(pid);
	if (CFEqual(what, _kLSBundlePathKey))
		return copyProcessBundlePath(pid);
	if (CFEqual(what, _kLSDisplayNameKey))
	{
		CFStringRef path = copyProcessExecutablePath(pid);
		CFStringRef name = path ? copyProcessDisplayName(path) : NULL;
		if (path)
			CFRelease(path);
		return name;
	}
	if (CFEqual(what, _kLSApplicationTypeKey) && pid == getpid())
		return CFRetain(copyTypeKeyForSelf());
	return NULL;
}

CFDictionaryRef _LSCopyApplicationInformation(int sessionID, CFTypeRef asn, int unknown)
{
	// Every key that _LSCopyApplicationInformationItem answers.
	CFStringRef keys[] = { _kLSASNKey, _kLSPIDKey, _kLSExecutablePathKey, _kLSBundlePathKey, _kLSDisplayNameKey, _kLSApplicationTypeKey, kCFBundleIdentifierKey };
	CFMutableDictionaryRef dict = NULL;

	if (asnToPid(asn) < 0)
		return NULL;

	for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
	{
		CFTypeRef value = _LSCopyApplicationInformationItem(sessionID, asn, keys[i]);
		if (!value)
			continue;
		if (!dict)
			dict = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(dict, keys[i], value);
		CFRelease(value);
	}
	return dict;
}

// Decodes an ASN into its 64-bit value. Returns 0 for an invalid ASN, 1 for a pid ASN (value {hi=1, lo=pid}) and 2 for
// any other ASN (_LSASNCreate with another pair, a CFData of the 8 value bytes, which asnToPid rejects).
// Probe X75 covers only _LSASNToUInt64, which maps a pid ASN to hi=1; _LSASNExtractHighAndLowParts is unprobed.
__attribute__((visibility("hidden")))
int _LSASNDecode(LSASNRef asn, uint64_t* outValue)
{
	pid_t pid = asnToPid(asn);
	if (pid > 0)
	{
		*outValue = (1ULL << 32) | (uint32_t) pid;
		return 1;
	}
	if (asn && CFGetTypeID(asn) == CFDataGetTypeID() && CFDataGetLength(asn) == sizeof(uint64_t))
	{
		memcpy(outValue, CFDataGetBytePtr(asn), sizeof(uint64_t));
		return 2;
	}
	return 0;
}

Boolean _LSASNExtractHighAndLowParts(LSASNRef asn, UInt32* outHigh, UInt32* outLow)
{
	uint64_t value = 0;
	pid_t pid = _LSASNDecode(asn, &value) == 1 ? (pid_t) (uint32_t) value : -1;

	// An ASN is the PID of the process, so the high part is always 0 (unchanged; not probed).
	if (outHigh) *outHigh = 0;
	if (outLow) *outLow = pid > 0 ? (UInt32) pid : 0;
	return pid > 0;
}

static int comparePids(const void* a, const void* b)
{
	pid_t x = *(const pid_t*) a, y = *(const pid_t*) b;
	return (x > y) - (x < y);
}

CFArrayRef _LSCopyApplicationArray(int sessionID)
{
	DIR* dir = opendir("/proc");
	if (!dir)
		return NULL;

	size_t count = 0, cap = 256;
	pid_t* pids = malloc(cap * sizeof(pid_t));
	struct dirent* ent;

	while (pids && (ent = readdir(dir)) != NULL)
	{
		if (!isdigit((unsigned char) ent->d_name[0]))
			continue;
		if (count == cap)
		{
			pid_t* grown = realloc(pids, (cap *= 2) * sizeof(pid_t));
			if (!grown)
			{
				free(pids);
				pids = NULL;
				break;
			}
			pids = grown;
		}
		pids[count++] = (pid_t) atoi(ent->d_name);
	}
	closedir(dir);
	if (!pids)
		return NULL;

	qsort(pids, count, sizeof(pid_t), comparePids);

	CFMutableArrayRef array = CFArrayCreateMutable(NULL, count, &kCFTypeArrayCallBacks);
	for (size_t i = 0; i < count; i++)
	{
		LSASNRef asn = _LSASNCreateWithPid(NULL, pids[i]);
		CFArrayAppendValue(array, asn);
		CFRelease(asn);
	}
	free(pids);
	return array;
}

CFArrayRef _LSCopyMatchingApplicationsWithItems(LSSessionID sessionID, CFIndex count, CFTypeRef *keys, CFTypeRef *values)
{
	if (count < 0 || (count > 0 && (!keys || !values)))
		return NULL;

	for (CFIndex index = 0; index < count; ++index)
	{
		if (!keys[index] || CFGetTypeID(keys[index]) != CFStringGetTypeID() || !values[index])
			return NULL;
		// Bundle metadata and PID are not proof of the supplied audit identity.
		if (CFEqual(keys[index], _kLSAuditTokenKey))
			return NULL;
	}

	CFArrayRef processes = _LSCopyApplicationArray(sessionID);
	if (!processes)
		return NULL;

	CFMutableArrayRef matches = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!matches)
	{
		CFRelease(processes);
		return NULL;
	}

	for (CFIndex index = 0; index < CFArrayGetCount(processes); ++index)
	{
		LSASNRef asn = CFArrayGetValueAtIndex(processes, index);
		CFStringRef identifier = _LSCopyApplicationInformationItem(sessionID, asn, kCFBundleIdentifierKey);
		if (!identifier)
			continue;

		Boolean matched = true;
		for (CFIndex criterion = 0; criterion < count && matched; ++criterion)
		{
			if (CFEqual(keys[criterion], kCFBundleIdentifierKey))
			{
				matched = CFEqual(identifier, values[criterion]);
				continue;
			}

			CFTypeRef property = _LSCopyApplicationInformationItem(sessionID, asn, keys[criterion]);
			matched = property && CFEqual(property, values[criterion]);
			if (property)
				CFRelease(property);
		}
		if (matched)
			CFArrayAppendValue(matches, asn);
		CFRelease(identifier);
	}
	CFRelease(processes);

	// Native reports no result for a query without matching applications.
	if (CFArrayGetCount(matches) == 0)
	{
		CFRelease(matches);
		return NULL;
	}
	return matches;
}

void _LSSetApplicationLaunchServicesServerConnectionStatus(uint64_t flags, LSServerConnectionAllowedBlock block)
{
	// TODO
	if (flags & 2) // Called from ApplicationServices/HIServices - this disables connecting to lsd???
	{
		pthread_mutex_lock(&g_typeLock);
		g_applicationType = _kLSApplicationBackgroundOnlyTypeKey;
		pthread_mutex_unlock(&g_typeLock);
	}

#ifdef __BLOCKS__
	if (g_connectionAllowedBlock)
		Block_release(g_connectionAllowedBlock);
	
	g_connectionAllowedBlock = NULL;
	if (block)
		g_connectionAllowedBlock = Block_copy(block);
#endif
}

LSASNRef _LSASNCreateWithPid(CFAllocatorRef allocator, pid_t pid)
{
	long lpid = pid;
	return CFNumberCreate(NULL, kCFNumberLongType, &lpid);
}

#if !LSD_USE_MACH_TRANSPORT
static xpc_connection_t getLSDConnection(void)
{
	static dispatch_once_t once;
	static xpc_connection_t connection;
	dispatch_once(&once, ^{
		const char* disable = getenv("SCDontUseServer");
		if (disable && atoi(disable))
			return;

		const char* service = getenv(LSD_SERVICE_NAME_OVERRIDE_ENV);
		connection = xpc_connection_create_mach_service(service ?: LSD_SERVICE_NAME, NULL, 0);
		if (connection) {
			xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
			xpc_connection_resume(connection);
		}
	});
	return connection;
}

static pid_t registeredProcess(const char* operation, const audit_token_t* token)
{
	xpc_connection_t connection = getLSDConnection();
	if (!connection)
		return -1;

	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(request, LSD_KEY_OP, operation);
	if (token)
		xpc_dictionary_set_data(request, LSD_KEY_AUDIT_TOKEN, token, sizeof(*token));
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, request);
	xpc_release(request);

	pid_t pid = -1;
	if (reply) {
		if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY && xpc_dictionary_get_int64(reply, LSD_KEY_ERR) == 0) {
			int64_t result = xpc_dictionary_get_int64(reply, LSD_KEY_PID);
			if (result > 0 && result <= INT32_MAX)
				pid = (pid_t)result;
		}
		xpc_release(reply);
	}
	return pid;
}
#endif
