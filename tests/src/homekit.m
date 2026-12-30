// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The part of HomeKit that the Home application imports, for a program that may not use HomeKit, as on macOS 26.
// On a Mac: clang -fno-objc-arc -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)" homekit.m
// -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

// For a framework of ours that was built on a Mac: ROOT is its folder.
#ifndef ROOT
#define ROOT ""
#endif

static const char *const classes[][2] = {
	{ "HMAccessory", "NSObject" },
	{ "HMAccessorySetupCoordinator", "NSObject" },
	{ "HMActionSet", "NSObject" },
	{ "HMCameraClip", "NSObject" },
	{ "HMCameraProfile", "HMAccessoryProfile" },
	{ "HMCameraSignificantEvent", "NSObject" },
	{ "HMHome", "NSObject" },
	{ "HMHomeManager", "NSObject" },
	{ "HMIncomingHomeInvitation", "HMHomeInvitation" },
	{ "HMPerson", "NSObject" },
	{ "HMRoom", "NSObject" },
	{ "HMService", "NSObject" },
};

// From the HomeKit Accessory Protocol
static const char *const services[][2] = {
	{ "HMServiceTypeAirPurifier", "000000BB-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeAirQualitySensor", "0000008D-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeBattery", "00000096-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeCameraControl", "00000111-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeCarbonDioxideSensor", "00000097-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeCarbonMonoxideSensor", "0000007F-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeContactSensor", "00000080-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeDoorbell", "00000121-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeDoor", "00000081-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeFan", "00000040-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeFaucet", "000000D7-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeFilterMaintenance", "000000BA-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeGarageDoorOpener", "00000041-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeHeaterCooler", "000000BC-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeHumidifierDehumidifier", "000000BD-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeHumiditySensor", "00000082-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeIrrigationSystem", "000000CF-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeLeakSensor", "00000083-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeLightbulb", "00000043-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeLightSensor", "00000084-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeLockMechanism", "00000045-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeMicrophone", "00000112-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeMotionSensor", "00000085-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeOccupancySensor", "00000086-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeOutlet", "00000047-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeSecuritySystem", "0000007E-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeSlats", "000000B9-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeSmokeSensor", "00000087-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeSpeaker", "00000113-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeSwitch", "00000049-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeTelevision", "000000D8-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeTemperatureSensor", "0000008A-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeThermostat", "0000004A-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeValve", "000000D0-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeWindowCovering", "0000008C-0000-1000-8000-0026BB765291" },
	{ "HMServiceTypeWindow", "0000008B-0000-1000-8000-0026BB765291" },
};

static int failures;
static void *handle;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	void *address = dlsym(handle, name);
	expect(address != NULL, name);
	return address;
}

@interface Delegate : NSObject
@property(nonatomic) int calls;
@end

@implementation Delegate

- (void)homeManagerDidUpdateHomes:(id)manager
{
	self.calls++;
}

- (void)homeManager:(id)manager didUpdateAuthorizationStatus:(NSUInteger)status
{
	self.calls++;
}

@end

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		Class class = objc_getClass(classes[i][0]);
		expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][1]), classes[i][0]);
	}
	for (size_t i = 0; i < sizeof(services) / sizeof(*services); i++) {
		NSString *const *text = find(services[i][0]);
		if (text) expect([*text isEqualToString:[NSString stringWithUTF8String:services[i][1]]], services[i][0]);
	}
	NSString *const *subtype = find("HMServiceSubtypeShowerheadValve");
	if (subtype) expect([*subtype length] > 0, "HMServiceSubtypeShowerheadValve");

	static const char *const functions[] = { "HMHomeManagerStatusToString", "HMHomeManagerDataSyncStateToString" };
	for (int i = 0; i < 2; i++) {
		NSString *(*describe)(NSUInteger) = find(functions[i]);
		for (NSUInteger value = 0; describe && value <= 8; value++) expect([describe(value) length] > 0, functions[i]);
	}
}

static void addHome(id manager, NSString *name, NSInteger code)
{
	__block int calls = 0;
	((void (*)(id, SEL, id, id))objc_msgSend)(manager, NSSelectorFromString(@"addHomeWithName:completionHandler:"), name, ^(id home, NSError *error) {
		calls++;
		expect(!home && [error.domain isEqualToString:@"HMErrorDomain"] && error.code == code && NSThread.isMainThread, name ? "result of addHome" : "result of addHome without a name");
	});
	expect(calls == 1, "addHome answers before it returns");
}

static void testManager(void)
{
	id manager = [[objc_getClass("HMHomeManager") alloc] init];
	Delegate *delegate = [[Delegate alloc] init];
	@autoreleasepool {
		[manager setValue:delegate forKey:@"delegate"];
		expect([manager valueForKey:@"delegate"] == delegate, "delegate is kept");
		[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:2]];
		expect(!delegate.calls, "delegate is not called");
		NSArray *homes = [manager valueForKey:@"homes"];
		expect([homes isKindOfClass:NSArray.class] && !homes.count, "homes");
		expect(![manager valueForKey:@"primaryHome"], "primaryHome");
		expect([[manager valueForKey:@"authorizationStatus"] integerValue] == 0, "authorizationStatus");
		addHome(manager, @"Test", 47);
		addHome(manager, nil, 20);
	}
	[delegate release];
	expect(![manager valueForKey:@"delegate"], "delegate is weak");
	[manager release];
	static const char *const unavailable[] = { "HMActionSet", "HMHome", "HMRoom" };
	for (int i = 0; i < 3; i++) expect(![[objc_getClass(unavailable[i]) alloc] init], unavailable[i]);
}

int main(void)
{
	@autoreleasepool {
		handle = dlopen(ROOT "/System/iOSSupport/System/Library/Frameworks/HomeKit.framework/HomeKit", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\nFAILED\n", dlerror());
			return 1;
		}
		testNames();
		// The manager is only used if all names are there.
		if (!failures) testManager();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
