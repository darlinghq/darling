// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no computer is found and no session starts.
DARLING_STUB_CLASS(RDSemaphore)
DARLING_STUB_CLASS(SSAddress)
DARLING_STUB_CLASS(SSAddressResolver)
DARLING_STUB_CLASS(SSBonjourBrowser)
DARLING_STUB_CLASS_OF(SSCallWindowController, NSWindowController)
DARLING_STUB_CLASS(SSConnectionOptions)
DARLING_STUB_CLASS(SSCredentials)
DARLING_STUB_CLASS(SSCredentialsManager)
DARLING_STUB_CLASS(SSDevicesAndContacts)
DARLING_STUB_CLASS_OF(SSDisplaySegmentedControl, NSSegmentedControl)
DARLING_STUB_CLASS(SSEventHelperManager)
DARLING_STUB_CLASS_OF(SSFileTransferWindowController, NSWindowController)
DARLING_STUB_CLASS(SSInputEvent)
DARLING_STUB_CLASS(SSInputEventSourceCoordinator)
DARLING_STUB_SUBCLASS(SSKerberosCredentials, SSCredentials)
DARLING_STUB_SUBCLASS(SSKeyboardEvent, SSInputEvent)
DARLING_STUB_CLASS_OF(SSSessionView, NSView)
DARLING_STUB_SUBCLASS(SSUsernameCredentials, SSCredentials)
DARLING_STUB_SUBCLASS(SSUsernamePasswordCredentials, SSCredentials)

EXPORT NSString *const kSSDeviceInfoDeviceEnclosureColor = @"DeviceEnclosureColor";
EXPORT NSString *const kSSDeviceInfoDeviceHousingColor = @"DeviceHousingColor";
EXPORT NSString *const kSSDeviceInfoDeviceIdentifier = @"DeviceIdentifier";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const kSSDeviceInfoDeviceEnclosureRGBColor = @"kSSDeviceInfoDeviceEnclosureRGBColor";

// GUESS: neither the type, the size nor the values are known. Not const, as it is not in the constants of macOS.
EXPORT char gSSZoomTable[256] __attribute__((aligned(16))) = { 0 };

EXPORT BOOL SSIsInternalBuild(void)
{
	return NO;
}

// The folder is our own choice, macOS has another one. It is not created.
EXPORT NSString *SSGetScreenSharingApplicationSupportFolder(void)
{
	NSString *folder = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];
	return [folder stringByAppendingPathComponent:@"Screen Sharing"];
}

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(ardlog_open_dlc_logfile)
STUB(ardlog_open_logfile)
STUB(AskToCancelFileActiveFileTransfers)
STUB(TSPreferencesCopyAppValue)
STUB(TSPreferencesCopyValue)

// The same for functions that an application may call all the time: only the first call is logged.
#define STUB_ONCE(name) \
	EXPORT void *name(void) \
	{ \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ NSLog(@"STUB: " #name " does nothing, logged only once"); }); \
		return NULL; \
	}
STUB_ONCE(_ardlog2_noasl)
STUB_ONCE(ardlog_enable_extra_info)
STUB_ONCE(ardlog_set_cutoff_level)
STUB_ONCE(ardlog_should_oslog)
STUB_ONCE(SSSetRFBPacketLogging)
STUB_ONCE(setupTimebase)
