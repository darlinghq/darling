// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <os/log.h>

#pragma clang diagnostic ignored "-Wextern-initializer"
#define EXPORT extern __attribute__((visibility("default")))

EXPORT NSString *const kSCROBrailleDisplayBluetoothAddress = @"BrailleDisplayBluetoothAddress";
EXPORT NSString *const kSCROBrailleDisplayBrailleProductName = @"SCROBrailleDisplayBrailleProductName";
EXPORT NSString *const kSCROBrailleDisplayDriverIdentifier = @"BrailleDisplayDriverIdentifier";
EXPORT NSString *const kSCROBrailleDisplayIsPrimary = @"BrailleDisplayIsPrimary";
EXPORT NSString *const kSCROBrailleDisplayMainSize = @"BrailleDisplayMainSize";
EXPORT NSString *const kSCROBrailleDisplayModelIdentifier = @"BrailleDisplayModelIdentifier";
EXPORT NSString *const kSCROBrailleDisplayState = @"BrailleDisplayState";
EXPORT NSString *const kSCROBrailleDisplayStatusSize = @"BrailleDisplayStatusSize";
EXPORT NSString *const kSCROBrailleDisplayToken = @"BrailleDisplayToken";
EXPORT NSString *const kSCROBrailleDisplayTransport = @"BrailleDisplayTransport";
EXPORT NSString *const kSCROBrailleDriverBluetoothSearchDictionary = @"BrailleDriverBluetoothSearchDictionary";
EXPORT NSString *const kSCROBrailleDriverBluetoothSPDUUID16ServiceClass = @"BrailleDriverBluetoothSPDUUID16ServiceClass";

// Stubs: the methods are not known.
DARLING_STUB_CLASS(SCROBrailleClient)
DARLING_STUB_CLASS(SCROBrailleDisplayInputManager)

EXPORT const double kSCROBrailleInputMemorizeNowInterval = 5;
EXPORT const double kSCROBrailleInputMemorizePulseInterval = 0.25;

EXPORT os_log_t _SCROD_LOG(void)
{
	static os_log_t log;
	static dispatch_once_t once;
	// GUESS: the names of the log
	dispatch_once(&once, ^{ log = os_log_create("com.apple.ScreenReader", "ScreenReaderOutput"); });
	return log;
}

EXPORT void SCROPerformBraillePreferenceConversions(void)
{
	NSLog(@"STUB: SCROPerformBraillePreferenceConversions");
}
