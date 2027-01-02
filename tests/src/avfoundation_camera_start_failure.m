// A camera that cannot be started leaves its session stopped and posts a runtime error, and a session that already runs
// tries it only once. The camera is a stand-in, and the session bus is an address where no socket can be, so that no
// camera, portal, PipeWire or sound of the desktop is used: a build with a camera backend fails at the portal, one
// without it has no engine. Prints PASS or FAIL lines.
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

@interface AVCaptureDevice (DarlingCamera)
- (void)darling_chooseFormat:(AVCaptureDeviceFormat *)format;
- (void)darling_activateFormat:(AVCaptureDeviceFormat *)format;
@end

// A session activates the format of a camera each time it tries to start it.
static int g_tries;

@interface StandInCamera : AVCaptureDevice
@end

@implementation StandInCamera
- (BOOL)isConnected { return YES; }
// Only the activation of a start is counted, not the one that comes with the choice of a format.
- (void)darling_chooseFormat:(AVCaptureDeviceFormat *)format {}
- (void)darling_activateFormat:(AVCaptureDeviceFormat *)format
{
	g_tries++;
	[super darling_activateFormat: format];
}
- (BOOL)hasMediaType:(AVMediaType)mediaType { return [mediaType isEqualToString: AVMediaTypeVideo]; }
- (NSArray *)formats
{
	static NSArray *formats;
	if (!formats)
		formats = [@[[AVCaptureDeviceFormat darling_formatWithWidth: 640 height: 480 framerate: 30]] retain];
	return formats;
}
@end

// A session in which the camera works for one of the outputs.
@interface AVCaptureSession (DarlingStart)
- (AVError)darling_startEngineForConnection:(AVCaptureConnection *)connection;
- (void)darling_postRuntimeError:(AVError)code;
@end

@interface AVCaptureConnection (DarlingOutput)
- (AVCaptureOutput *)darling_output;
@end

@interface TestSession : AVCaptureSession
{
@public
	AVCaptureOutput *working;
}
@end

@implementation TestSession
- (AVError)darling_startEngineForConnection:(AVCaptureConnection *)connection
{
	return working && [connection darling_output] == working ? 0 : [super darling_startEngineForConnection: connection];
}
@end

static __thread int g_depth;

// Counts the handlers that run at the same time and keeps the order of the errors.
@interface SlowObserver : NSObject
{
@public
	int inside, most, count;
	NSInteger codes[4];
	dispatch_semaphore_t posted;
}
@end

@implementation SlowObserver
- (void)failed:(NSNotification *)notification
{
	@synchronized (self)
	{
		if (++inside > most)
			most = inside;
		if (count < 4)
			codes[count++] = [[notification.userInfo objectForKey: AVCaptureSessionErrorKey] code];
	}
	usleep(50000);
	@synchronized (self)
	{
		inside--;
	}
	dispatch_semaphore_signal(posted);
}
@end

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
		// Set, never unset: without an address the bus of the desktop would be looked up. Nothing can be below /dev/null,
		// on the host either.
		setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/dev/null/bus", 1);
		setenv("XDG_RUNTIME_DIR", "/dev/null/runtime", 1);
		setenv("XDG_CONFIG_HOME", "/dev/null/config", 1);
		setenv("XDG_STATE_HOME", "/dev/null/state", 1);

		AVCaptureDevice *device = [[[StandInCamera alloc] init] autorelease];
		AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: device error: NULL];
		TestSession *session = [[[TestSession alloc] init] autorelease];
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

		// A session that runs before the camera gets a connection: it stays running and tries the camera once.
		[session removeOutput: output];
		AVCaptureVideoDataOutput *working = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
		session->working = working;
		[session addOutput: working];
		[session startRunning];
		CHECK(session.isRunning);
		g_tries = 0;
		observer->errors = 0;
		[session addOutput: output];
		CHECK(waitForError(observer));
		[session addOutput: [[[AVCapturePhotoOutput alloc] init] autorelease]];
		[session addOutput: [[[AVCapturePhotoOutput alloc] init] autorelease]];
		[session beginConfiguration];
		[session commitConfiguration];
		CHECK(g_tries == 1);
		CHECK(session.isRunning);
		// A second error would have arrived by now.
		CHECK(dispatch_semaphore_wait(observer->posted, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) != 0);
		CHECK(observer->errors == 1);

		[session stopRunning];
		[session removeOutput: working];
		[session startRunning];
		CHECK(g_tries == 2);
		CHECK(!session.isRunning);
		CHECK(waitForError(observer));

		// Errors that follow each other closely.
		SlowObserver *slow = [[[SlowObserver alloc] init] autorelease];
		slow->posted = dispatch_semaphore_create(0);
		AVCaptureSession *busy = [[[AVCaptureSession alloc] init] autorelease];
		[center addObserver: slow selector: @selector(failed:) name: AVCaptureSessionRuntimeErrorNotification object: busy];
		for (int i = 1; i <= 4; i++)
			[busy darling_postRuntimeError: -i];
		for (int i = 0; i < 4; i++)
			CHECK(dispatch_semaphore_wait(slow->posted, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
		CHECK(slow->most == 1);
		for (int i = 0; i < 4; i++)
			CHECK(slow->codes[i] == -(i + 1));
		[center removeObserver: slow];
		dispatch_release(slow->posted);

		[session removeObserver: observer forKeyPath: @"running"];
		[center removeObserver: observer];
		dispatch_release(group);
	}
	printf(g_failures ? "FAIL avfoundation_camera_start_failure\n" : "PASS avfoundation_camera_start_failure\n");
	return g_failures != 0;
}
