// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const _mthid_kMTHIDDeviceTypeTrackpad = @"Trackpad";
EXPORT NSString *const _mthid_kMTHIDPropertyDeviceID = @"Device ID";
EXPORT NSString *const _mthid_kMTHIDPropertyDeviceType = @"Device Type";

// Stubs: they do not look for devices. The answers are those of a Mac without a trackpad.
EXPORT BOOL _mthid_anyAvailableDevice(void)
{
	NSLog(@"STUB: _mthid_anyAvailableDevice finds no device");
	return NO;
}

// GUESS: the caller releases the array, because of the name.
EXPORT NSArray *_mthid_copyAvailableDevicesInfo(void)
{
	NSLog(@"STUB: _mthid_copyAvailableDevicesInfo finds no device");
	return [[NSArray alloc] init];
}
