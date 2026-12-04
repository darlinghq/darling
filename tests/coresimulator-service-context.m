// Copyright (C) 2026 Lubos Dolezel
//
// The CoreSimulator service context, device set, usage tracker and disk image manager answer
// device discovery queries: a shared (identical on every call) service context, empty device
// type, runtime and device lists, a shared device set with a non-empty set path, a usage
// tracker whose last usage is a date, and a shared disk image manager. Error out-parameters
// are cleared on success.
//   clang -fno-objc-arc -framework Foundation -o /tmp/coresimulator-service-context tests/coresimulator-service-context.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>

// The framework's headers are private; declare only the selectors used here.
@interface NSObject (CoreSimulatorProbe)
+ (id)sharedServiceContextForDeveloperDir:(NSString*)dir error:(NSError**)error;
+ (id)sharedTrackerWithIdentifier:(NSString*)identifier;
+ (id)sharedManager;
- (NSArray*)supportedDeviceTypes;
- (NSArray*)supportedRuntimes;
- (NSDictionary*)supportedDeviceTypesByIdentifier;
- (NSDictionary*)supportedRuntimesByIdentifier;
- (NSArray*)allDeviceSets;
- (NSArray*)allDeviceSetsWithError:(NSError**)error;
- (id)defaultDeviceSetWithError:(NSError**)error;
- (id)deviceSetWithPath:(NSString*)path error:(NSError**)error;
- (NSArray*)devices;
- (NSDictionary*)devicesByUDID;
- (NSArray*)availableDevices;
- (NSArray*)devicePairs;
- (NSDictionary*)devicePairsByUUID;
- (NSString*)setPath;
- (NSDate*)lastUsage;
@end

static int fail;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void* h = dlopen("/Library/Developer/PrivateFrameworks/CoreSimulator.framework/CoreSimulator", RTLD_NOW);
		expect(h != NULL, "CoreSimulator loads");
		if (!h)
			return 1;

		Class ctxClass = NSClassFromString(@"SimServiceContext");
		Class setClass = NSClassFromString(@"SimDeviceSet");
		Class trackerClass = NSClassFromString(@"SimUsageTracker");
		Class diskClass = NSClassFromString(@"SimDiskImageManager");
		expect(ctxClass && setClass && trackerClass && diskClass, "SimServiceContext, SimDeviceSet, SimUsageTracker and SimDiskImageManager exist");

		NSError* err = [NSError errorWithDomain:@"preset" code:1 userInfo:nil];
		id ctx = [ctxClass sharedServiceContextForDeveloperDir:@"/example/Developer" error:&err];
		expect(ctx != nil, "sharedServiceContextForDeveloperDir:error: returns a context");
		expect(err == nil, "sharedServiceContextForDeveloperDir:error: clears the error on success");
		expect(ctx == [ctxClass sharedServiceContextForDeveloperDir:@"/other" error:NULL], "the service context is shared");

		expect([[ctx supportedDeviceTypes] isKindOfClass:[NSArray class]] && [[ctx supportedDeviceTypes] count] == 0, "no supported device types");
		expect([[ctx supportedRuntimes] isKindOfClass:[NSArray class]] && [[ctx supportedRuntimes] count] == 0, "no supported runtimes");
		expect([[ctx supportedDeviceTypesByIdentifier] isKindOfClass:[NSDictionary class]] && [[ctx supportedDeviceTypesByIdentifier] count] == 0, "no device types by identifier");
		expect([[ctx supportedRuntimesByIdentifier] isKindOfClass:[NSDictionary class]] && [[ctx supportedRuntimesByIdentifier] count] == 0, "no runtimes by identifier");
		err = [NSError errorWithDomain:@"preset" code:1 userInfo:nil];
		expect([[ctx allDeviceSetsWithError:&err] count] == 0 && err == nil, "no device sets, error cleared");
		expect([[ctx allDeviceSets] count] == 0, "allDeviceSets is empty");

		err = [NSError errorWithDomain:@"preset" code:1 userInfo:nil];
		id set = [ctx defaultDeviceSetWithError:&err];
		expect(set != nil && [set isKindOfClass:setClass] && err == nil, "defaultDeviceSetWithError: returns a device set and clears the error");
		expect(set == [ctx deviceSetWithPath:@"/nonexistent" error:NULL], "deviceSetWithPath:error: returns the shared set");
		expect([[set devices] count] == 0 && [[set availableDevices] count] == 0 && [[set devicePairs] count] == 0, "the set has no devices or pairs");
		expect([[set devicesByUDID] count] == 0 && [[set devicePairsByUUID] count] == 0, "the set has no devices by UDID or pairs by UUID");
		expect([[set setPath] length] > 0 && [[set setPath] hasSuffix:@"CoreSimulator/Devices"], "the set path is the default CoreSimulator Devices directory");

		id tracker = [trackerClass sharedTrackerWithIdentifier:@"a"];
		expect(tracker != nil && tracker == [trackerClass sharedTrackerWithIdentifier:@"b"], "the usage tracker is shared");
		expect([[tracker lastUsage] isKindOfClass:[NSDate class]], "lastUsage is a date");

		id disk = [diskClass sharedManager];
		expect(disk != nil && disk == [diskClass sharedManager], "the disk image manager is shared");

		expect(NSVersionOfRunTimeLibrary("CoreSimulator") >= (1051u << 16), "the library's current version is 1051 or newer");
	}
	return fail;
}
