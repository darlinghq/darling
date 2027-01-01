// A camera that cannot be started leaves its session stopped and posts a runtime error. The camera is a stand-in, and the
// session bus is pointed at a path that does not exist, so that no camera, portal or PipeWire of the desktop is used:
// a build with a camera backend fails at the portal, one without it has no engine. Prints PASS or FAIL lines.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

@interface AVCaptureDeviceFormat (Construction)
+ (AVCaptureDeviceFormat *)darling_formatWithWidth:(uint32_t)width height:(uint32_t)height framerate:(uint32_t)framerate;
@end

@interface StandInCamera : AVCaptureDevice
@end

@implementation StandInCamera
- (BOOL)isConnected { return YES; }
- (BOOL)hasMediaType:(AVMediaType)mediaType { return [mediaType isEqualToString: AVMediaTypeVideo]; }
- (NSArray *)formats
{
	static NSArray *formats;
	if (!formats)
		formats = [@[[AVCaptureDeviceFormat darling_formatWithWidth: 640 height: 480 framerate: 30]] retain];
	return formats;
}
@end

static __thread int g_depth;

@interface Observer : NSObject
{
@public
	int errors, deepest, starts, stops, runningChanges, restarts;
	NSInteger code;
	NSString *domain;
	dispatch_semaphore_t posted;
}
@end

@implementation Observer
- (void)failed:(NSNotification *)notification
{
	NSError *error = [notification.userInfo objectForKey: AVCaptureSessionErrorKey];
	@synchronized (self)
	{
		errors++;
		code = error.code;
		[domain release];
		domain = [error.domain copy];
		if (++g_depth > deepest)
			deepest = g_depth;
	}
	if (restarts > 0)
	{
		restarts--;
		[(AVCaptureSession *)notification.object startRunning];
	}
	g_depth--;
	dispatch_semaphore_signal(posted);
}
- (void)started:(NSNotification *)notification { starts++; }
- (void)stopped:(NSNotification *)notification { stops++; }
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	runningChanges++;
}
@end

static BOOL waitForError(Observer *observer)
{
	return dispatch_semaphore_wait(observer->posted, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0;
}

int main(void)
{
	@autoreleasepool
	{
		// Set, never unset: without an address the bus of the desktop would be looked up.
		NSString *nowhere = [NSString stringWithFormat: @"/tmp/darling-no-camera-bus-%d", getpid()];
		setenv("DBUS_SESSION_BUS_ADDRESS", [[@"unix:path=" stringByAppendingString: nowhere] UTF8String], 1);
		setenv("XDG_RUNTIME_DIR", [nowhere UTF8String], 1);
		setenv("XDG_CONFIG_HOME", [nowhere UTF8String], 1);
		setenv("XDG_STATE_HOME", [nowhere UTF8String], 1);
		if (access([nowhere UTF8String], F_OK) == 0)
		{
			printf("SKIP: %s exists\n", [nowhere UTF8String]);
			return 77;
		}

		AVCaptureDevice *device = [[[StandInCamera alloc] init] autorelease];
		AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: device error: NULL];
		AVCaptureSession *session = [[[AVCaptureSession alloc] init] autorelease];
		AVCaptureVideoDataOutput *output = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
		CHECK(input && [session canAddInput: input]);
		[session addInput: input];
		[session addOutput: output];
		AVCaptureConnection *connection = [output connectionWithMediaType: AVMediaTypeVideo];
		CHECK(connection != nil);

		Observer *observer = [[[Observer alloc] init] autorelease];
		observer->posted = dispatch_semaphore_create(0);
		NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
		[center addObserver: observer selector: @selector(failed:) name: AVCaptureSessionRuntimeErrorNotification object: session];
		[center addObserver: observer selector: @selector(started:) name: AVCaptureSessionDidStartRunningNotification object: session];
		[center addObserver: observer selector: @selector(stopped:) name: AVCaptureSessionDidStopRunningNotification object: session];
		[session addObserver: observer forKeyPath: @"running" options: 0 context: NULL];

		// The handler starts the session again twice.
		observer->restarts = 2;
		[session startRunning];
		CHECK(!session.isRunning);
		CHECK(!connection.isActive);
		for (int i = 0; i < 3; i++)
			CHECK(waitForError(observer));
		CHECK(observer->errors == 3);
		CHECK(observer->deepest == 1);
		CHECK([observer->domain isEqualToString: AVFoundationErrorDomain]);
		CHECK(observer->code == AVErrorUnknown);
		CHECK(!session.isRunning && !observer->starts && !observer->runningChanges);

		[session stopRunning];
		CHECK(!session.isRunning && !observer->stops && !observer->runningChanges);

		// Stopping while another thread starts.
		dispatch_group_t group = dispatch_group_create();
		dispatch_group_async(group, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			[session startRunning];
		});
		[session stopRunning];
		CHECK(dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC)) == 0);
		CHECK(waitForError(observer));
		CHECK(!session.isRunning && !observer->starts && !observer->stops);

		[session removeObserver: observer forKeyPath: @"running"];
		[center removeObserver: observer];
		dispatch_release(group);
	}
	printf(g_failures ? "FAIL avfoundation_camera_start_failure\n" : "PASS avfoundation_camera_start_failure\n");
	return g_failures != 0;
}
