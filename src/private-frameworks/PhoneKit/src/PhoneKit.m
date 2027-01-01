// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(PHUIConfiguration)
DARLING_STUB_CLASS(PKRecentsItem)
DARLING_STUB_SUBCLASS(PKMutableRecentsItem, PKRecentsItem)

// macOS gave this on a computer without a telephone as well.
EXPORT BOOL PHDeviceSupportsDualSim(void)
{
	return YES;
}

// Darling has no radio to turn off.
EXPORT BOOL PHIsInAirplaneMode(void)
{
	return NO;
}

EXPORT id PHPreferencesGetValueInDomain(NSString *key, NSString *domain)
{
	if (!key || !domain) return nil;
	return [(id)CFPreferencesCopyAppValue((CFStringRef)key, (CFStringRef)domain) autorelease];
}

// Nil removes the value.
EXPORT void PHPreferencesSetValueInDomain(NSString *key, id value, NSString *domain)
{
	if (!key || !domain) return;
	CFPreferencesSetAppValue((CFStringRef)key, (CFPropertyListRef)value, (CFStringRef)domain);
	CFPreferencesAppSynchronize((CFStringRef)domain);
}

// Stubs. The domain that these two use is not known: on macOS a value that was set could not be read back, or found with
// `defaults find`.
EXPORT id PHPreferencesGetValue(NSString *key)
{
	NSLog(@"PhoneKit: PHPreferencesGetValue is a stub, key %@", key);
	return nil;
}

EXPORT void PHPreferencesSetValue(NSString *key, id value)
{
	NSLog(@"PhoneKit: PHPreferencesSetValue is a stub, key %@", key);
}

// A stub: the arguments are not known. macOS gave an empty text for each number that was tried.
EXPORT NSString *PHFormatDialerLCDViewText(void)
{
	NSLog(@"PhoneKit: PHFormatDialerLCDViewText is a stub");
	return @"";
}
