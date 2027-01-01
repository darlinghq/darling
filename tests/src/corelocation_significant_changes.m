// CFLAGS: -framework Foundation -framework CoreLocation
// Copyright (C) 2026 Darling developers
//
// Significant location changes: they are available, stay silent without permission (measured on macOS 26.7.3) and are
// independent of -startUpdatingLocation. In Darling the test takes the place of locationd and also checks the documented
// 500 metres and what the client asks the daemon for.
#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <xpc/xpc.h>
#if __has_include("../../src/locationd/locationd_protocol.h")
#include "../../src/locationd/locationd_protocol.h"
#define HAVE_PROTOCOL 1
#endif

static int failures;
#define CHECK(cond, name) do { \
	if (cond) printf("PASS: %s\n", name); \
	else { printf("FAIL: %s\n", name); failures++; } \
} while (0)

@interface Counter : NSObject <CLLocationManagerDelegate>
{
@public
	int updates, errors;
}
@end
@implementation Counter
- (void)locationManager:(CLLocationManager *)manager didUpdateLocations:(NSArray<CLLocation *> *)locations { updates++; }
- (void)locationManager:(CLLocationManager *)manager didFailWithError:(NSError *)error { errors++; }
@end

static void spin(double seconds)
{
	NSDate *until = [NSDate dateWithTimeIntervalSinceNow: seconds];
	while ([until timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runMode: NSDefaultRunLoopMode beforeDate: [NSDate dateWithTimeIntervalSinceNow: 0.02]];
}

#ifdef HAVE_PROTOCOL
@interface NSObject (LocationClient)
+ (id)sharedClient;
- (void)handleDaemonMessage: (xpc_object_t)message;
@end

static id client;
static NSMutableArray *requests; // what the client sent, as "start <accuracy> <filter>" or "stop"

static void replaceDaemon(void)
{
	requests = [NSMutableArray new];
	dispatch_queue_t queue = dispatch_queue_create("test.locationd", DISPATCH_QUEUE_SERIAL);
	xpc_connection_t listener = xpc_connection_create(NULL, queue);
	xpc_connection_set_event_handler(listener, ^(xpc_object_t peer) {
		if (xpc_get_type(peer) != XPC_TYPE_CONNECTION)
			return;
		xpc_retain(peer);
		xpc_connection_set_event_handler((xpc_connection_t) peer, ^(xpc_object_t message) {
			const char *op = xpc_get_type(message) == XPC_TYPE_DICTIONARY ? xpc_dictionary_get_string(message, CL_KEY_OP) : NULL;
			NSString *text = nil;
			xpc_object_t reply = op ? xpc_dictionary_create_reply(message) : NULL;
			if (reply) {
				xpc_dictionary_set_int64(reply, CL_KEY_AUTH_STATUS, kCLAuthorizationStatusDenied);
				xpc_connection_send_message((xpc_connection_t) peer, reply);
				xpc_release(reply);
			}
			if (op && !strcmp(op, CL_OP_START_UPDATING))
				text = [NSString stringWithFormat: @"start %g %g", xpc_dictionary_get_double(message, CL_KEY_DESIRED_ACCURACY),
					xpc_dictionary_get_double(message, CL_KEY_DISTANCE_FILTER)];
			else if (op && !strcmp(op, CL_OP_STOP_UPDATING))
				text = @"stop";
			if (text)
				@synchronized (requests) { [requests addObject: text]; }
		});
		xpc_connection_resume((xpc_connection_t) peer);
	});
	xpc_connection_resume(listener);
	xpc_connection_t toTest = xpc_connection_create_from_endpoint(xpc_endpoint_create(listener));
	xpc_connection_set_event_handler(toTest, ^(xpc_object_t event) {});
	xpc_connection_resume(toTest);
	Class class = NSClassFromString(@"_CLLocationClient");
	client = [class sharedClient];
	*(xpc_connection_t *) ((char *) client + ivar_getOffset(class_getInstanceVariable(class, "_connection"))) = toTest;
}

// Whether `text` is the newest request within five seconds.
static BOOL requested(NSString *text)
{
	for (int i = 0; i < 100; i++) {
		@synchronized (requests) {
			if ([[requests lastObject] isEqualToString: text]) {
				[requests removeAllObjects];
				return YES;
			}
		}
		spin(0.05);
	}
	@synchronized (requests) { printf("requests: %s\n", [[requests description] UTF8String]); }
	return NO;
}

// Hands a daemon message to the client and returns when the managers on this run loop have seen it.
static void deliver(xpc_object_t message)
{
	__block BOOL seen = NO;
	[client handleDaemonMessage: message];
	xpc_release(message);
	CFRunLoopPerformBlock(CFRunLoopGetCurrent(), kCFRunLoopCommonModes, ^{ seen = YES; });
	while (!seen)
		spin(0.01);
}

// A location `meters` north of the starting point.
static void moveTo(double meters)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, CL_KEY_OP, CL_OP_LOCATION_UPDATE);
	xpc_dictionary_set_double(message, CL_KEY_LATITUDE, 50.0 + meters / 111229.0);
	xpc_dictionary_set_double(message, CL_KEY_LONGITUDE, 14.0);
	xpc_dictionary_set_double(message, CL_KEY_HORIZONTAL_ACC, 20.0);
	deliver(message);
}

static void sendDenied(void)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, CL_KEY_OP, CL_OP_ERROR);
	xpc_dictionary_set_int64(message, CL_KEY_ERROR_CODE, kCLErrorDenied);
	deliver(message);
}

static void testWithDaemon(void)
{
	Counter *counter = [Counter new];
	CLLocationManager *manager = [CLLocationManager new];
	manager.delegate = counter;
	manager.distanceFilter = 10;

	[manager startMonitoringSignificantLocationChanges];
	CHECK(requested(@"start 1000 -1"), "asks for coarse locations, whatever the manager's filter is");
	moveTo(0);
	CHECK(counter->updates == 1, "the first location arrives");
	moveTo(450);
	CHECK(counter->updates == 1, "450 m are not significant");
	moveTo(550);
	CHECK(counter->updates == 2, "550 m are");
	moveTo(900);
	CHECK(counter->updates == 2, "the distance counts from the last reported location");
	sendDenied();
	CHECK(counter->errors == 0, "an error is not reported");

	[manager startUpdatingLocation];
	CHECK(requested(@"start -1 -1"), "standard updates ask for the manager's accuracy");
	moveTo(930);
	CHECK(counter->updates == 3, "standard updates use the manager's filter");
	[manager stopUpdatingLocation];
	CHECK(requested(@"start 1000 -1"), "-stopUpdatingLocation leaves significant changes on");
	moveTo(1000);
	CHECK(counter->updates == 3, "back to significant changes only");
	moveTo(2000);
	CHECK(counter->updates == 4, "which still arrive");

	[manager startMonitoringSignificantLocationChanges];
	moveTo(2010);
	CHECK(counter->updates == 4, "starting again while started changes nothing");
	manager.distanceFilter = 5000;
	[manager startUpdatingLocation];
	moveTo(2600);
	CHECK(counter->updates == 5, "a significant change arrives in spite of a longer filter for standard updates");
	[manager stopMonitoringSignificantLocationChanges];
	CHECK(requested(@"start -1 5000"), "standard updates alone ask for the manager's filter too");
	moveTo(3300);
	CHECK(counter->updates == 5, "that filter alone holds it back");
	[manager startMonitoringSignificantLocationChanges];
	moveTo(3300);
	CHECK(counter->updates == 6, "the first location arrives during standard updates too");
	[manager stopUpdatingLocation];

	[manager stopMonitoringSignificantLocationChanges];
	CHECK(requested(@"stop"), "stopping tells the daemon");
	moveTo(9000);
	CHECK(counter->updates == 6, "nothing arrives after that");
	[manager startMonitoringSignificantLocationChanges];
	moveTo(3300);
	CHECK(counter->updates == 7, "a new start reports the location again");
	moveTo(3310);
	CHECK(counter->updates == 7, "but only once");
	manager.delegate = nil;
	[manager release];
	CHECK(requested(@"stop"), "releasing the manager stops it");
	[counter release];
}
#endif

int main(void)
{
	@autoreleasepool {
		CHECK([CLLocationManager significantLocationChangeMonitoringAvailable], "significant changes are available");
		BOOL darling = NO;
#ifdef HAVE_PROTOCOL
		darling = NSClassFromString(@"_CLLocationClient") != nil;
		if (darling)
			replaceDaemon();
#endif
		CLAuthorizationStatus status = [CLLocationManager authorizationStatus];
		if (status == kCLAuthorizationStatusDenied || status == kCLAuthorizationStatusRestricted
			|| status == kCLAuthorizationStatusNotDetermined) {
			Counter *counter = [Counter new];
			CLLocationManager *manager = [CLLocationManager new];
			manager.delegate = counter;
			[manager startMonitoringSignificantLocationChanges];
			[manager startMonitoringSignificantLocationChanges];
			spin(1);
			[manager stopMonitoringSignificantLocationChanges];
			[manager stopMonitoringSignificantLocationChanges];
			CHECK(counter->errors == 0 && counter->updates == 0, "without permission nothing is reported");
			manager.delegate = nil;
			[manager release];
			[counter release];
		}
#ifdef HAVE_PROTOCOL
		if (darling)
			testWithDaemon();
#endif
		if (!darling)
			printf("SKIP: the part that takes the place of locationd needs Darling and its source tree\n");
	}
	if (failures)
		printf("FAILED %d\n", failures);
	else
		printf("ALL PASSED\n");
	return failures != 0;
}
