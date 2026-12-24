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
#import <UIKit/UIDevice.h>
#import <Foundation/Foundation.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#import <objc/runtime.h>

static const void *const batteryMonitoringKey = &batteryMonitoringKey;

/* The first internal or UPS power source the system lists, if any. */
static NSDictionary *powerSource(void)
{
	NSDictionary *result = nil;
	CFTypeRef info = IOPSCopyPowerSourcesInfo();
	if (info == NULL)
		return nil;
	CFArrayRef list = IOPSCopyPowerSourcesList(info);
	for (CFIndex i = 0; list != NULL && i < CFArrayGetCount(list); i++) {
		CFDictionaryRef description = IOPSGetPowerSourceDescription(info, CFArrayGetValueAtIndex(list, i));
		if (description != NULL) {
			result = [(__bridge NSDictionary *)description copy];
			break;
		}
	}
	if (list != NULL)
		CFRelease(list);
	CFRelease(info);
	return result;
}

@implementation UIDevice (State)

/* Vendors are told apart by the bundle identifier without its last component;
 * the identifier is created once per vendor and user and kept in the user's
 * preferences, so applications of one vendor read the same value. */
- (NSUUID *)identifierForVendor
{
	NSString *bundleID = [[NSBundle mainBundle] bundleIdentifier] ?: [[NSProcessInfo processInfo] processName];
	NSArray<NSString *> *parts = [bundleID componentsSeparatedByString:@"."];
	NSString *vendor = [parts count] > 2
		? [[parts subarrayWithRange:NSMakeRange(0, [parts count] - 1)] componentsJoinedByString:@"."]
		: bundleID;
	@synchronized([UIDevice class]) {
		CFStringRef domain = CFSTR("org.darlinghq.uikit.vendor-identifiers");
		NSString *stored = CFBridgingRelease(CFPreferencesCopyValue((__bridge CFStringRef)vendor, domain,
			kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
		NSUUID *uuid = [stored isKindOfClass:[NSString class]] ? [[NSUUID alloc] initWithUUIDString:stored] : nil;
		if (uuid == nil) {
			uuid = [NSUUID UUID];
			CFPreferencesSetValue((__bridge CFStringRef)vendor, (__bridge CFStringRef)[uuid UUIDString], domain,
				kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
			CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
		}
		return uuid;
	}
}

- (BOOL)isBatteryMonitoringEnabled
{
	return [objc_getAssociatedObject(self, batteryMonitoringKey) boolValue];
}

- (void)setBatteryMonitoringEnabled:(BOOL)enabled
{
	objc_setAssociatedObject(self, batteryMonitoringKey, @(enabled), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

/* Without monitoring the state is unknown and the level -1, as observed on
 * macOS 27.3; with it they follow the host's power source, if it reports one.
 * Changes are not observed, so no change notification is posted. */
- (UIDeviceBatteryState)batteryState
{
	if (![self isBatteryMonitoringEnabled])
		return UIDeviceBatteryStateUnknown;
	NSDictionary *source = powerSource();
	if (source == nil)
		return UIDeviceBatteryStateUnknown;
	if ([source[@kIOPSIsChargedKey] boolValue])
		return UIDeviceBatteryStateFull;
	if ([source[@kIOPSIsChargingKey] boolValue] || [source[@kIOPSPowerSourceStateKey] isEqual:@kIOPSACPowerValue])
		return UIDeviceBatteryStateCharging;
	return UIDeviceBatteryStateUnplugged;
}

- (float)batteryLevel
{
	if (![self isBatteryMonitoringEnabled])
		return -1;
	NSDictionary *source = powerSource();
	float maximum = [source[@kIOPSMaxCapacityKey] floatValue];
	return maximum > 0 ? [source[@kIOPSCurrentCapacityKey] floatValue] / maximum : -1;
}

/* There is no proximity sensor, so enabling monitoring has no effect. */
- (BOOL)isProximityMonitoringEnabled { return NO; }
- (void)setProximityMonitoringEnabled:(BOOL)enabled { }
- (BOOL)proximityState { return NO; }

- (void)playInputClick { }

@end
