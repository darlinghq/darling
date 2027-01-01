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

// Private LaunchServices functions Xcode imports. Behaviour is what the Mac probes X75, X75b and X77
// observed on macOS 26.1; where only an argument-independent failure value was observed the
// functions return it and say so.
#include <LaunchServices/LaunchServices.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <CarbonCore/MacErrors.h>
#include <dispatch/dispatch.h>
#include <limits.h>
#include <stdint.h>

// A pid ASN is the pid in a CFNumber (_LSASNCreateWithPid) and prints as {hi=1, lo=pid}. Every other pair is kept in a
// CFData of its 8 bytes, so it cannot collide with a pid ASN and keeps all 64 bits (_LSASNDecode in LSRunning.m).
extern int _LSASNDecode(LSASNRef asn, uint64_t* outValue);

LSASNRef _LSASNCreate(CFAllocatorRef allocator, uint32_t hi, uint32_t lo)
{
	if (hi == 1 && lo >= 1 && lo <= INT_MAX)
		return _LSASNCreateWithPid(allocator, (pid_t) lo);
	uint64_t value = ((uint64_t) hi << 32) | lo;
	return CFDataCreate(allocator, (const UInt8*) &value, sizeof(value));
}

uint64_t _LSASNToUInt64(LSASNRef asn)
{
	uint64_t value = 0;
	return _LSASNDecode(asn, &value) ? value : 0;
}

// Probe X75d: the order is (options, queue, block); it returned 0 for every option value tried and the
// block did not run, while (queue, options, block) crashed. With no notification to modify or remove, the
// other two report that (X77); their argument layout is a GUESS.
LSNotificationID _LSScheduleNotificationOnQueueWithBlock(uint64_t options, dispatch_queue_t queue, void* block)
{
	return 0;
}

// Presence stub: signature unknown, nothing is ever delivered, and the caller cannot tell that from the 0,
// which it may read as success (X75d saw 0 for the block variant's accepted order). The 0 is a GUESS here.
long _LSScheduleNotificationFunctionOnQueue_f(void)
{
	return 0;
}

OSStatus _LSModifyNotification(LSNotificationID notification, uint64_t options)
{
	return paramErr;
}

// -13057: the result observed for every argument tried (probe X77); no symbolic name is public.
OSStatus _LSUnscheduleNotificationFunction(void* function, void* context)
{
	return -13057;
}

// QUIRK: the result is a 32-bit OSStatus. NULL and a URL that is not a file URL give paramErr; every file URL gives
// kLSApplicationNotFoundErr, whether or not the path exists and whether or not it is an application. Not documented
// (private function). Evidence: black-box observation on macOS 26.7.3 (tier 2, probes lsdetail and ls2 of round r12b; the
// registered-application case was not probed, as it would unregister a real application). Darling reports the same
// for every file URL and removes nothing.
// Test: launchservices_lspriv_symbols (test_quirk_unregister_url)
OSStatus _LSUnregisterURL(CFURLRef url)
{
	if (!url)
		return paramErr;

	CFStringRef scheme = CFURLCopyScheme(url);
	Boolean isFile = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	return isFile ? kLSApplicationNotFoundErr : paramErr;
}

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls): call(NULL, NULL) -> paramErr (-50).
// Parameter types/order/arity, single-NULL checks, and non-NULL kLSUnknownErr are inferred/unprobed.
OSStatus _LSSetDefaultSchemeHandlerURL(CFStringRef scheme, CFURLRef appURL)
{
	if (!scheme || !appURL)
		return paramErr;
	return kLSUnknownErr;
}

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls): call(0, 0, NULL, 0, NULL) -> paramErr (-50).
// 5-arg layout inferred from _LSSetWeakBindingURLForType (which returns kLSUnknownErr unconditionally);
// single-NULL checks and non-NULL kLSUnknownErr are unprobed.
OSStatus _LSSetWeakBindingURLForUTI(LSSessionID sessionID, int unknown, CFStringRef uti, LSRolesMask roles, CFURLRef appURL)
{
	(void)sessionID;
	(void)unknown;
	(void)roles;
	if (!uti || !appURL)
		return paramErr;
	return kLSUnknownErr;
}
