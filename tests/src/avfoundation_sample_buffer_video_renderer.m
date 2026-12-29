// Copyright (C) 2026 Darling contributors
//
// -[AVSampleBufferDisplayLayer sampleBufferRenderer] and AVSampleBufferVideoRenderer (macOS 14): the renderer enqueues
// for its layer and has the layer's status, from any thread, and tells its own observers. No window is used. Built with
// -DMAC_PROBE, the program leaves out what macOS does not do the same way: it does not put frames into the layer's
// contents, and it reports a sample buffer it cannot decode without failing the renderer.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <QuartzCore/QuartzCore.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

@protocol VideoRenderer <AVQueuedSampleBufferRendering>
- (AVQueuedSampleBufferRenderingStatus)status;
- (NSError *)error;
- (BOOL)requiresFlushToResumeDecoding;
- (void)flushWithRemovalOfDisplayedImage:(BOOL)remove completionHandler:(void (^)(void))handler;
@end
@interface NSObject (VideoRendererTestDeclaration)
- (id<VideoRenderer>)sampleBufferRenderer;
@end

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

// A gray frame that asks to be displayed at once.
static CMSampleBufferRef makeFrame(OSType pixelFormat)
{
	CVPixelBufferRef pixels = NULL;
	NSDictionary *attributes = @{ (id)kCVPixelBufferIOSurfacePropertiesKey: @{} };
	if (CVPixelBufferCreate(NULL, 16, 16, pixelFormat, (CFDictionaryRef)attributes, &pixels) != kCVReturnSuccess)
		return NULL;
	CMVideoFormatDescriptionRef format = NULL;
	CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixels, &format);
	CMSampleTimingInfo timing = { kCMTimeInvalid, CMTimeMake(0, 600), kCMTimeInvalid };
	CMSampleBufferRef frame = NULL;
	CMSampleBufferCreateReadyWithImageBuffer(NULL, pixels, format, &timing, &frame);
	CFRelease(format);
	CFRelease(pixels);
	CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(frame, true);
	CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(attachments, 0),
		kCMSampleAttachmentKey_DisplayImmediately, kCFBooleanTrue);
	return frame;
}

@interface StatusObserver : NSObject { @public int layerChanges, rendererChanges; }
@end
@implementation StatusObserver
- (void)observeValueForKeyPath:(NSString *)key ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	if ([object isKindOfClass:[CALayer class]])
		layerChanges++;
	else
		rendererChanges++;
}
@end

static void testRenderer(CMSampleBufferRef frame)
{
	AVSampleBufferDisplayLayer *layer = [AVSampleBufferDisplayLayer layer];
	layer.bounds = CGRectMake(0, 0, 16, 16);
	id<VideoRenderer> renderer = [(id)layer sampleBufferRenderer];
	CHECK([(id)renderer isKindOfClass:NSClassFromString(@"AVSampleBufferVideoRenderer")]);
	CHECK([(id)layer sampleBufferRenderer] == renderer);
	CHECK([(id)renderer conformsToProtocol:@protocol(AVQueuedSampleBufferRendering)]);
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusUnknown && renderer.error == nil);
	CHECK([renderer isReadyForMoreMediaData] && ![renderer requiresFlushToResumeDecoding]);
	CHECK(renderer.timebase == layer.timebase);

	StatusObserver *observer = [[StatusObserver alloc] init];
	[layer addObserver:observer forKeyPath:@"status" options:0 context:NULL];
	[(id)renderer addObserver:observer forKeyPath:@"status" options:0 context:NULL];

	// Enqueued on another thread, the frame reaches the layer.
	dispatch_sync(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ [renderer enqueueSampleBuffer:frame]; });
	spin(0.3);
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusRendering);
	CHECK(layer.status == AVQueuedSampleBufferRenderingStatusRendering);
	CHECK(observer->layerChanges == 1 && observer->rendererChanges == 1);
#ifndef MAC_PROBE
	CHECK(layer.contents != nil);
#endif

	// The handler runs off the main thread, after the image is gone if that was asked for.
	__block int handled = 0, onMain = 0, imageLeft = 0;
	[renderer flushWithRemovalOfDisplayedImage:NO completionHandler:^{ onMain += pthread_main_np(); handled++; }];
	spin(0.3);
	CHECK(handled == 1 && !onMain);
#ifndef MAC_PROBE
	CHECK(layer.contents != nil);
#endif
	[renderer flushWithRemovalOfDisplayedImage:YES completionHandler:^{
		onMain += pthread_main_np(); imageLeft = layer.contents != nil; handled++;
	}];
	spin(0.3);
	CHECK(handled == 2 && !onMain && !imageLeft);
	[renderer flushWithRemovalOfDisplayedImage:YES completionHandler:nil];

	// The main thread may wait for the handler.
	for (int removal = 0; removal < 2; removal++) {
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		[renderer enqueueSampleBuffer:frame];
		[renderer flushWithRemovalOfDisplayedImage:removal completionHandler:^{ dispatch_semaphore_signal(done); }];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) == 0);
		spin(0.2);
		dispatch_release(done);
	}
#ifndef MAC_PROBE
	CHECK(layer.contents == nil); // the frame from before the removal does not come back
#endif

	__block int requests = 0;
	[renderer requestMediaDataWhenReadyOnQueue:dispatch_get_main_queue() usingBlock:^{
		requests++;
		[renderer stopRequestingMediaData];
	}];
	spin(0.3);
	CHECK(requests >= 1);

#ifndef MAC_PROBE
	// A frame that cannot be displayed fails both, with an error, until a flush.
	__block int layerNotes = 0, rendererNotes = 0;
	id layerToken = [[NSNotificationCenter defaultCenter] addObserverForName:AVSampleBufferDisplayLayerFailedToDecodeNotification
		object:layer queue:nil usingBlock:^(NSNotification *n) {
			layerNotes += n.userInfo[AVSampleBufferDisplayLayerFailedToDecodeNotificationErrorKey] != nil; }];
	id rendererToken = [[NSNotificationCenter defaultCenter] addObserverForName:@"AVSampleBufferVideoRendererDidFailToDecodeNotification"
		object:renderer queue:nil usingBlock:^(NSNotification *n) {
			rendererNotes += n.userInfo[@"AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey"] != nil; }];
	CMSampleBufferRef undrawable = makeFrame(kCVPixelFormatType_420YpCbCr8BiPlanarFullRange);
	[renderer enqueueSampleBuffer:undrawable];
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusFailed && renderer.error != nil);
	CHECK(layer.status == AVQueuedSampleBufferRenderingStatusFailed && layer.error == renderer.error);
	CHECK(layerNotes == 1 && rendererNotes == 1);
	CHECK(![renderer isReadyForMoreMediaData]);
	[renderer enqueueSampleBuffer:frame];
	spin(0.2);
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusFailed && layer.contents == nil);
	[renderer flush];
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusUnknown && renderer.error == nil && layer.error == nil);
	[renderer enqueueSampleBuffer:frame];
	spin(0.2);
	CHECK(renderer.status == AVQueuedSampleBufferRenderingStatusRendering && layer.contents != nil);
	[[NSNotificationCenter defaultCenter] removeObserver:layerToken];
	[[NSNotificationCenter defaultCenter] removeObserver:rendererToken];
	CFRelease(undrawable);
#endif
	[layer removeObserver:observer forKeyPath:@"status"];
	[(id)renderer removeObserver:observer forKeyPath:@"status"];
	[observer release];
}

// Fails and flushes on one thread while another reads the error.
static void testThreads(CMSampleBufferRef frame)
{
	AVSampleBufferDisplayLayer *layer = [AVSampleBufferDisplayLayer layer];
	id<VideoRenderer> renderer = [(id)layer sampleBufferRenderer];
	CMSampleBufferRef undrawable = makeFrame(kCVPixelFormatType_420YpCbCr8BiPlanarFullRange);
	__block volatile BOOL done = NO;
	dispatch_group_t group = dispatch_group_create();
	dispatch_group_async(group, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		for (int i = 0; i < 50000; i++) @autoreleasepool {
			[renderer enqueueSampleBuffer:undrawable];
			[renderer flush];
		}
		done = YES;
	});
	while (!done) @autoreleasepool {
		[[renderer error] localizedDescription];
	}
	dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
	dispatch_release(group);
	CFRelease(undrawable);
}

static void quirk_enqueue_without_layer(CMSampleBufferRef frame)
{
	id<VideoRenderer> lone = [[NSClassFromString(@"AVSampleBufferVideoRenderer") alloc] init];
	NSString *raised = nil;
	CHECK(lone.status == AVQueuedSampleBufferRenderingStatusUnknown && ![lone isReadyForMoreMediaData]);
	@try { [lone enqueueSampleBuffer:frame]; } @catch (NSException *e) { raised = e.name; }
	CHECK([raised isEqualToString:NSInvalidArgumentException]);
	[lone release];

	id<VideoRenderer> kept;
	@autoreleasepool {
		AVSampleBufferDisplayLayer *layer = [[AVSampleBufferDisplayLayer alloc] init];
		kept = [[(id)layer sampleBufferRenderer] retain];
		[layer release];
	}
	spin(0.1);
	__block int handled = 0;
	[kept enqueueSampleBuffer:frame];
	[kept flushWithRemovalOfDisplayedImage:YES completionHandler:^{ handled = 1; }];
	spin(0.2);
	CHECK(handled);
	[kept release];
}

int main(void)
{
	@autoreleasepool {
		if (![AVSampleBufferDisplayLayer instancesRespondToSelector:@selector(sampleBufferRenderer)]) {
			printf("FAIL AVSampleBufferDisplayLayer has no sampleBufferRenderer\n");
			return 1;
		}
		CMSampleBufferRef frame = makeFrame(kCVPixelFormatType_32BGRA);
		testRenderer(frame);
#ifndef MAC_PROBE
		testThreads(frame);
#endif
		quirk_enqueue_without_layer(frame);
		CFRelease(frame);
	}
	printf(g_failures ? "%d failures\n" : "OK\n", g_failures);
	return g_failures != 0;
}
