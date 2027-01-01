// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit
//
// What NSUserNotification hands to usernoted (Darling only): the content image becomes a file of the
// service that lives as long as the notification does, and a repeat interval keeps the delivery date.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>
#include <xpc/xpc.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

enum { SIDE = 400 };

// Noise, so that the PNG is large (about 600 KB)
static NSImage *noise(void)
{
	NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: SIDE pixelsHigh: SIDE
		bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO colorSpaceName: NSCalibratedRGBColorSpace
		bytesPerRow: SIDE * 4 bitsPerPixel: 32] autorelease];
	unsigned char *bytes = [bitmap bitmapData];
	unsigned seed = 1;
	for (int i = 0; i < SIDE * SIDE * 4; i++) {
		seed = seed * 1103515245 + 12345;
		bytes[i] = i % 4 == 3 ? 255 : seed >> 16;
	}
	NSImage *image = [[[NSImage alloc] initWithSize: NSMakeSize(SIDE, SIDE)] autorelease];
	[image addRepresentation: bitmap];
	return image;
}

static NSSet *imageFiles(void)
{
	NSMutableSet *files = [NSMutableSet set];
	for (NSString *directory in [NSSet setWithObjects: NSTemporaryDirectory(), @"/tmp", nil])
		for (NSString *name in [[NSFileManager defaultManager] contentsOfDirectoryAtPath: directory error: NULL])
			if ([name hasPrefix: @"notification-"] && [name hasSuffix: @".png"])
				[files addObject: [[directory stringByAppendingPathComponent: name] stringByResolvingSymlinksInPath]];
	return files;
}

// The files that are there now and were not before, once there are `count` of them (or after 10 seconds)
static NSArray *waitForNewFiles(NSSet *before, NSUInteger count)
{
	NSMutableSet *files = nil;
	for (int i = 0; i < 100; i++) {
		files = [[imageFiles() mutableCopy] autorelease];
		[files minusSet: before];
		if ([files count] == count)
			break;
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.1]];
	}
	return [files allObjects];
}

// The entry of the notification in usernoted's answer to `operation`, or NULL
static xpc_object_t entry(const char *operation, const char *listKey, NSUserNotification *notification)
{
	static xpc_connection_t connection;
	if (connection == NULL) {
		connection = xpc_connection_create_mach_service("com.apple.usernoted", NULL, 0);
		xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
		xpc_connection_resume(connection);
	}
	NSString *bundle = [[NSBundle mainBundle] bundleIdentifier] ?: [[NSProcessInfo processInfo] processName];
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, "darling-op", operation);
	xpc_dictionary_set_string(message, "bundle-id", [bundle UTF8String]);
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, message);
	xpc_object_t list = xpc_get_type(reply) == XPC_TYPE_DICTIONARY ? xpc_dictionary_get_value(reply, listKey) : NULL;
	for (size_t i = 0; list != NULL && i < xpc_array_get_count(list); i++) {
		const char *identifier = xpc_dictionary_get_string(xpc_array_get_value(list, i), "notification-id");
		if (identifier != NULL && strcmp(identifier, [notification.identifier UTF8String]) == 0)
			return xpc_array_get_value(list, i);
	}
	return NULL;
}

int main(void)
{
	@autoreleasepool {
		NSUserNotificationCenter *center = [NSUserNotificationCenter defaultUserNotificationCenter];
		NSSet *before = imageFiles();

		// Changing the notification afterwards does not take the image from the desktop
		NSUserNotification *n = [[[NSUserNotification alloc] init] autorelease];
		n.title = @"image";
		n.contentImage = noise();
		[center deliverNotification: n];
		NSArray *files = waitForNewFiles(before, 1);
		CHECK([files count] == 1);
		if ([files count] == 1) {
			NSBitmapImageRep *bitmap = [NSBitmapImageRep imageRepWithData: [NSData dataWithContentsOfFile: [files objectAtIndex: 0]]];
			CHECK([bitmap pixelsWide] == SIDE && [bitmap pixelsHigh] == SIDE);
		}
		n.contentImage = nil;
		CHECK([waitForNewFiles(before, 1) count] == 1);
		[center removeDeliveredNotification: n];
		CHECK([waitForNewFiles(before, 0) count] == 0);

		// Repeats every five minutes, but the first is due in a second
		NSUserNotification *repeating = [[[NSUserNotification alloc] init] autorelease];
		repeating.title = @"repeating";
		repeating.contentImage = noise();
		repeating.deliveryDate = [NSDate dateWithTimeIntervalSinceNow: 1];
		NSDateComponents *interval = [[[NSDateComponents alloc] init] autorelease];
		interval.minute = 5;
		repeating.deliveryRepeatInterval = interval;
		[center scheduleNotification: repeating];
		CHECK([waitForNewFiles(before, 1) count] == 1);
		xpc_object_t pending = entry("get-pending", "pending-requests", repeating);
		CHECK(pending != NULL);
		if (pending != NULL) {
			CHECK(xpc_dictionary_get_double(pending, "time-interval") == 300);
			CHECK(xpc_dictionary_get_bool(pending, "repeats"));
		}
		BOOL fired = NO;
		for (int i = 0; i < 100 && !fired; i++) {
			[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.1]];
			fired = entry("get-delivered", "delivered-notifications", repeating) != NULL;
		}
		CHECK(fired);
		CHECK(entry("get-pending", "pending-requests", repeating) != NULL); // for the next time
		[center removeScheduledNotification: repeating];
		[center removeDeliveredNotification: repeating];
		CHECK([waitForNewFiles(before, 0) count] == 0);
	}
	puts(failures == 0 ? "PASSED" : "FAILED");
	return failures != 0;
}
