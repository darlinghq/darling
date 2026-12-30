/* Copyright (C) 2026 Lubos Dolezel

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

#include <CFNetwork/CFNetDiagnostics.h>
#include <CoreFoundation/CFRuntime.h>
#include <SystemConfiguration/SCNetworkReachability.h>
#include <netinet/in.h>
#include <pthread.h>

struct __CFNetDiagnostic {
	CFRuntimeBase base;
	CFURLRef url;
	CFReadStreamRef input;
	CFWriteStreamRef output;
	CFStringRef name;
};

static CFTypeID diagnosticsType;
static pthread_mutex_t nameLock = PTHREAD_MUTEX_INITIALIZER;

static void finalizeDiagnostic(CFTypeRef object)
{
	CFNetDiagnosticRef details = (CFNetDiagnosticRef) object;
	if (details->url) CFRelease(details->url);
	if (details->input) CFRelease(details->input);
	if (details->output) CFRelease(details->output);
	if (details->name) CFRelease(details->name);
}

static void registerDiagnosticType(void)
{
	static const CFRuntimeClass type = { .className = "CFNetDiagnostic", .finalize = finalizeDiagnostic };
	diagnosticsType = _CFRuntimeRegisterClass(&type);
}

static CFTypeID getDiagnosticType(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerDiagnosticType);
	return diagnosticsType;
}

static CFNetDiagnosticRef createDiagnostic(CFAllocatorRef allocator)
{
	return (CFNetDiagnosticRef) _CFRuntimeCreateInstance(allocator, getDiagnosticType(),
		sizeof(struct __CFNetDiagnostic) - sizeof(CFRuntimeBase), NULL);
}

CFNetDiagnosticRef CFNetDiagnosticCreateWithStreams(CFAllocatorRef alloc, CFReadStreamRef readStream,
	CFWriteStreamRef writeStream)
{
	if ((!readStream && !writeStream) || (readStream && CFGetTypeID(readStream) != CFReadStreamGetTypeID()) ||
		(writeStream && CFGetTypeID(writeStream) != CFWriteStreamGetTypeID()))
		return NULL;
	CFNetDiagnosticRef details = createDiagnostic(alloc);
	if (details) {
		details->input = readStream ? (CFReadStreamRef) CFRetain(readStream) : NULL;
		details->output = writeStream ? (CFWriteStreamRef) CFRetain(writeStream) : NULL;
	}
	return details;
}

CFNetDiagnosticRef CFNetDiagnosticCreateWithURL(CFAllocatorRef alloc, CFURLRef url)
{
	// 10.14.4 gives NULL for a mailto: URL.
	// GUESS: the reason is that such a URL names no location (it cannot be decomposed).
	if (!url || CFGetTypeID(url) != CFURLGetTypeID() || !CFURLCanBeDecomposed(url))
		return NULL;
	CFNetDiagnosticRef details = createDiagnostic(alloc);
	if (details)
		details->url = (CFURLRef) CFRetain(url);
	return details;
}

void CFNetDiagnosticSetName(CFNetDiagnosticRef details, CFStringRef name)
{
	if (!details || CFGetTypeID(details) != getDiagnosticType() ||
		(name && CFGetTypeID(name) != CFStringGetTypeID()))
		return;
	CFStringRef copy = name ? CFStringCreateCopy(CFGetAllocator(details), name) : NULL;
	if (name && !copy)
		return;
	pthread_mutex_lock(&nameLock);
	CFStringRef prior = details->name;
	details->name = copy;
	pthread_mutex_unlock(&nameLock);
	if (prior)
		CFRelease(prior);
}

CFNetDiagnosticStatus CFNetDiagnosticDiagnoseProblemInteractively(CFNetDiagnosticRef details)
{
	// Darling does not have the interactive diagnostics service.
	return kCFNetDiagnosticErr;
}

static CFNetDiagnosticStatus defaultRouteStatus(void)
{
	// Checking the default IPv4 route does not resolve a name or send traffic.
	struct sockaddr_in address = { .sin_len = sizeof(address), .sin_family = AF_INET };
	SCNetworkReachabilityRef reachability = SCNetworkReachabilityCreateWithAddress(NULL,
		(const struct sockaddr*) &address);
	if (!reachability)
		return kCFNetDiagnosticConnectionIndeterminate;
	SCNetworkReachabilityFlags flags;
	Boolean ok = SCNetworkReachabilityGetFlags(reachability, &flags);
	CFRelease(reachability);
	if (!ok)
		return kCFNetDiagnosticConnectionIndeterminate;
	if (!(flags & kSCNetworkReachabilityFlagsReachable))
		return kCFNetDiagnosticConnectionDown;
	// Measured on 10.14.4: a passive check reports the connection up for any address while there is a route.
	return kCFNetDiagnosticConnectionUp;
}

CFNetDiagnosticStatus CFNetDiagnosticCopyNetworkStatusPassively(CFNetDiagnosticRef details, CFStringRef* description)
{
	if (description)
		*description = NULL;
	if (!details || CFGetTypeID(details) != getDiagnosticType())
		return kCFNetDiagnosticErr;
	CFStreamStatus input = details->input ? CFReadStreamGetStatus(details->input) : kCFStreamStatusNotOpen;
	CFStreamStatus output = details->output ? CFWriteStreamGetStatus(details->output) : kCFStreamStatusNotOpen;
	CFNetDiagnosticStatus status = defaultRouteStatus();
	if (input == kCFStreamStatusError || output == kCFStreamStatusError)
		status = kCFNetDiagnosticConnectionIndeterminate;

	if (description) {
		CFStringRef text = status == kCFNetDiagnosticConnectionDown ? CFSTR("No network route is available.") :
			status == kCFNetDiagnosticConnectionUp ? CFSTR("A network route is available.") :
			CFSTR("The connection status cannot be determined.");
		*description = CFStringCreateCopy(CFGetAllocator(details), text);
	}
	return status;
}
