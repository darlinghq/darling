// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <objc/runtime.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

#pragma mark Home manager

// Like macOS for a program that may not use HomeKit: there are no homes, none can be added, and the delegate is not called.
EXPORT @interface HMHomeManager : NSObject
@property(nonatomic, assign) id delegate;
@property(nonatomic, readonly) id primaryHome;
@property(nonatomic, readonly) NSArray *homes;
@property(nonatomic, readonly) NSUInteger authorizationStatus;
@end

@implementation HMHomeManager {
	id _weakDelegate;
}

- (void)dealloc
{
	objc_storeWeak(&_weakDelegate, nil);
	[super dealloc];
}

- (id)delegate
{
	return objc_loadWeak(&_weakDelegate);
}

- (void)setDelegate:(id)delegate
{
	objc_storeWeak(&_weakDelegate, delegate);
}

- (id)primaryHome
{
	return nil;
}

- (NSArray *)homes
{
	return [NSArray array];
}

- (NSUInteger)authorizationStatus
{
	return 0;
}

- (void)addHomeWithName:(NSString *)name completionHandler:(void (^)(id home, NSError *error))handler
{
	// The codes and that the handler is called before this returns were measured.
	NSError *error = [NSError errorWithDomain:@"HMErrorDomain" code:name ? 47 : 20 userInfo:nil];
	NSLog(@"HomeKit: homes cannot be added");
	if (handler) handler(nil, error);
}

// Everything else is a stub, as in darling-stub-class.h.
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end

#pragma mark Other classes

// Stubs: as there are no homes, nothing makes objects of these classes.
DARLING_STUB_CLASS(HMAccessory)
DARLING_STUB_CLASS(HMAccessoryProfile)
DARLING_STUB_CLASS(HMAccessorySetupCoordinator)
DARLING_STUB_CLASS(HMActionSet)
DARLING_STUB_CLASS(HMCameraClip)
DARLING_STUB_SUBCLASS(HMCameraProfile, HMAccessoryProfile)
DARLING_STUB_CLASS(HMCameraSignificantEvent)
DARLING_STUB_CLASS(HMHome)
DARLING_STUB_CLASS(HMHomeInvitation)
DARLING_STUB_SUBCLASS(HMIncomingHomeInvitation, HMHomeInvitation)
DARLING_STUB_CLASS(HMPerson)
DARLING_STUB_CLASS(HMRoom)
DARLING_STUB_CLASS(HMService)

// On macOS a program cannot make these itself.
#define NO_INIT(name) \
	@implementation name (NoInit) \
	- (instancetype)init \
	{ \
		[self release]; \
		return nil; \
	} \
	@end
NO_INIT(HMActionSet)
NO_INIT(HMHome)
NO_INIT(HMRoom)

#pragma mark Descriptions

// The texts are our own. The bits and states are not known.
EXPORT NSString *HMHomeManagerStatusToString(NSUInteger status)
{
	return [NSString stringWithFormat:@"status %#lx", (unsigned long)status];
}

EXPORT NSString *HMHomeManagerDataSyncStateToString(NSUInteger state)
{
	return [NSString stringWithFormat:@"data sync state %lu", (unsigned long)state];
}

#pragma mark Service types

// Service types of the HomeKit Accessory Protocol
#define SERVICE(name, number) EXPORT NSString *const HMServiceType##name = @"00000" #number "-0000-1000-8000-0026BB765291";
SERVICE(AirPurifier, 0BB)
SERVICE(AirQualitySensor, 08D)
SERVICE(Battery, 096)
SERVICE(CameraControl, 111)
SERVICE(CarbonDioxideSensor, 097)
SERVICE(CarbonMonoxideSensor, 07F)
SERVICE(ContactSensor, 080)
SERVICE(Doorbell, 121)
SERVICE(Door, 081)
SERVICE(Fan, 040)
SERVICE(Faucet, 0D7)
SERVICE(FilterMaintenance, 0BA)
SERVICE(GarageDoorOpener, 041)
SERVICE(HeaterCooler, 0BC)
SERVICE(HumidifierDehumidifier, 0BD)
SERVICE(HumiditySensor, 082)
SERVICE(IrrigationSystem, 0CF)
SERVICE(LeakSensor, 083)
SERVICE(Lightbulb, 043)
SERVICE(LightSensor, 084)
SERVICE(LockMechanism, 045)
SERVICE(Microphone, 112)
SERVICE(MotionSensor, 085)
SERVICE(OccupancySensor, 086)
SERVICE(Outlet, 047)
SERVICE(SecuritySystem, 07E)
SERVICE(Slats, 0B9)
SERVICE(SmokeSensor, 087)
SERVICE(Speaker, 113)
SERVICE(Switch, 049)
SERVICE(Television, 0D8)
SERVICE(TemperatureSensor, 08A)
SERVICE(Thermostat, 04A)
SERVICE(Valve, 0D0)
SERVICE(WindowCovering, 08C)
SERVICE(Window, 08B)

// GUESS: the text is the name. On macOS it is another UUID.
EXPORT NSString *const HMServiceSubtypeShowerheadValve = @"HMServiceSubtypeShowerheadValve";
