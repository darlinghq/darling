// CFLAGS: -framework Foundation -framework AppKit -framework AVKit -framework AVFoundation -framework QuartzCore
// Copyright (C) 2026 Darling Developers
//
// Guest test for AVKit's AVPlayerView backed by AVPlayerLayer:
// default properties, lazy contentOverlayView and resize tracking, AVPlayer attachment with
// readyForDisplay KVO and non-nil sublayer contents, videoBounds math for Resize / ResizeAspect /
// ResizeAspectFill on a 200x100 view with 64x48 (4:3) video, Space keyDown: play/pause toggle,
// and clean release/dealloc without requiring a window server.
//   guest-cc.sh -o avkit-player-view tests/avkit-player-view.m -framework Foundation -framework AppKit -framework AVKit -framework AVFoundation -framework QuartzCore
//   ./avkit-player-view tests/avplayer-fixtures/redblue-h264.mp4
// Exits 0 if everything passed, 77 if the media cannot be opened, 1 on failure.

#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>
#import <AVKit/AVKit.h>
#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		printf("FAIL: "); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		failures++; \
	} \
} while (0)

static double nowSeconds(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static BOOL spin(double timeout, BOOL (^condition)(void))
{
	double end = nowSeconds() + timeout;
	while (nowSeconds() < end) {
		if (condition && condition())
			return YES;
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode
		                         beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
	}
	return condition ? condition() : YES;
}

static BOOL rectNear(NSRect a, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
	return fabs(a.origin.x - x) < 0.5 &&
	       fabs(a.origin.y - y) < 0.5 &&
	       fabs(a.size.width - w) < 0.5 &&
	       fabs(a.size.height - h) < 0.5;
}

static void * const kReadyContext = (void *)&kReadyContext;
static void * const kPlayerContext = (void *)&kPlayerContext;
static void * const kGravityContext = (void *)&kGravityContext;

@interface ReadyObserver : NSObject {
@public
	int readyChanges;
	int playerChanges;
	int gravityChanges;
	BOOL sawReadyYes;
	BOOL sawReadyOldNoNewYes;
}
@end

@implementation ReadyObserver

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
	if (context == kReadyContext) {
		readyChanges++;
		NSNumber *oldVal = [change objectForKey:NSKeyValueChangeOldKey];
		NSNumber *newVal = [change objectForKey:NSKeyValueChangeNewKey];
		if ([oldVal isKindOfClass:[NSNumber class]] && [newVal isKindOfClass:[NSNumber class]]) {
			if (![oldVal boolValue] && [newVal boolValue])
				sawReadyOldNoNewYes = YES;
		}
		if ([object isKindOfClass:[AVPlayerView class]] && [(AVPlayerView *)object isReadyForDisplay])
			sawReadyYes = YES;
		return;
	}
	if (context == kPlayerContext) {
		playerChanges++;
		return;
	}
	if (context == kGravityContext) {
		gravityChanges++;
		return;
	}
	[super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
}

@end

static void testDefaultsAndOverlay(void)
{
	AVPlayerView *view = [[AVPlayerView alloc] initWithFrame:NSMakeRect(0, 0, 120, 80)];
	CHECK([view isKindOfClass:[NSView class]], "AVPlayerView is an NSView");
	CHECK(view.controlsStyle == AVPlayerViewControlsStyleDefault, "default controlsStyle is Default");
	CHECK(view.controlsStyle == AVPlayerViewControlsStyleInline, "Default controlsStyle equals Inline");
	CHECK([view.videoGravity isEqualToString:AVLayerVideoGravityResizeAspect], "default videoGravity is ResizeAspect");
	CHECK(view.updatesNowPlayingInfoCenter == YES, "default updatesNowPlayingInfoCenter is YES");
	CHECK(view.isReadyForDisplay == NO, "not readyForDisplay without a player");
	BOOL zeroBounds = NSEqualRects(view.videoBounds, NSZeroRect);
	CHECK(zeroBounds, "videoBounds is NSZeroRect without a player");
	CHECK(view.canBeginTrimming == NO, "canBeginTrimming is NO");
	CHECK(view.player == nil, "default player is nil");
	CHECK(view.actionPopUpButtonMenu == nil, "default actionPopUpButtonMenu is nil");
	CHECK([view acceptsFirstResponder] == YES, "acceptsFirstResponder is YES");

	// contentOverlayView is lazily created and tracks view resizes.
	CHECK([[view subviews] count] == 0, "no subviews before contentOverlayView is accessed");
	NSView *overlay = view.contentOverlayView;
	CHECK(overlay != nil, "contentOverlayView is created on demand");
	CHECK(view.contentOverlayView == overlay, "contentOverlayView returns the same view");
	CHECK([overlay superview] == view, "contentOverlayView is a subview of AVPlayerView");
	BOOL overlayMatchesInit = NSEqualRects(overlay.frame, view.bounds);
	CHECK(overlayMatchesInit, "contentOverlayView frame matches initial bounds");

	[view setFrameSize:NSMakeSize(200, 100)];
	[view layout];
	BOOL overlayMatchesResized = NSEqualRects(overlay.frame, view.bounds);
	CHECK(overlayMatchesResized, "contentOverlayView frame tracks resize");

	CALayer *backing = [view layer];
	CHECK(backing != nil, "AVPlayerView has a backing CALayer");
	CALayer *sub = [[backing sublayers] firstObject];
	CHECK([sub isKindOfClass:[AVPlayerLayer class]], "first sublayer is AVPlayerLayer");
	BOOL sublayerMatchesResized = fabs(sub.frame.size.width - 200.0) < 0.5 && fabs(sub.frame.size.height - 100.0) < 0.5;
	CHECK(sublayerMatchesResized, "AVPlayerLayer frame tracks resize (got %gx%g)", sub.frame.size.width, sub.frame.size.height);

	[view setBoundsSize:NSMakeSize(300, 150)];
	BOOL sublayerMatchesBounds = fabs(sub.frame.size.width - 300.0) < 0.5 && fabs(sub.frame.size.height - 150.0) < 0.5;
	CHECK(sublayerMatchesBounds, "AVPlayerLayer frame tracks setBoundsSize: (got %gx%g)", sub.frame.size.width, sub.frame.size.height);

	[view release];
}

static void testPlaybackBoundsAndKeys(NSString *fixturePath)
{
	AVPlayerView *view = [[AVPlayerView alloc] initWithFrame:NSMakeRect(0, 0, 200, 100)];
	ReadyObserver *observer = [[ReadyObserver alloc] init];
	NSKeyValueObservingOptions oldNew = NSKeyValueObservingOptionOld | NSKeyValueObservingOptionNew;
	[view addObserver:observer forKeyPath:@"readyForDisplay" options:oldNew context:kReadyContext];
	[view addObserver:observer forKeyPath:@"player" options:oldNew context:kPlayerContext];
	[view addObserver:observer forKeyPath:@"videoGravity" options:oldNew context:kGravityContext];

	NSURL *url = [NSURL fileURLWithPath:fixturePath];
	AVPlayer *player = [AVPlayer playerWithURL:url];
	view.player = player;
	CHECK(view.player == player, "player property reflects attached AVPlayer");
	CHECK(observer->playerChanges == 1, "setting player fires KVO once (got %d)", observer->playerChanges);

	BOOL becameReady = spin(5.0, ^BOOL {
		return observer->sawReadyYes && [view isReadyForDisplay];
	});
	CHECK(becameReady, "readyForDisplay KVO fired and isReadyForDisplay became YES");
	CHECK(observer->readyChanges == 1, "readyForDisplay KVO fired once (got %d)", observer->readyChanges);
	CHECK(observer->sawReadyOldNoNewYes, "readyForDisplay KVO delivered old=NO, new=YES");

	CALayer *backing = [view layer];
	CALayer *playerSublayer = nil;
	for (CALayer *layer in [backing sublayers]) {
		if ([layer isKindOfClass:[AVPlayerLayer class]]) {
			playerSublayer = layer;
			break;
		}
	}
	CHECK(playerSublayer != nil, "backing layer contains AVPlayerLayer sublayer");
	CHECK([playerSublayer contents] != nil, "AVPlayerLayer sublayer has non-nil contents");

	// redblue-h264.mp4 is 64x48 (4:3) inside a 200x100 view.
	BOOL gotSize = spin(2.0, ^BOOL {
		CGSize s = player.currentItem.presentationSize;
		return s.width > 0 && s.height > 0;
	});
	CHECK(gotSize, "currentItem reports positive presentationSize");

	observer->gravityChanges = 0;
	view.videoGravity = AVLayerVideoGravityResize;
	CHECK(observer->gravityChanges == 1, "setting videoGravity fires KVO once (got %d)", observer->gravityChanges);
	NSRect rResize = view.videoBounds;
	CHECK(rectNear(rResize, 0.0, 0.0, 200.0, 100.0),
	      "Resize videoBounds expected (0,0,200,100), got (%g,%g,%g,%g)",
	      rResize.origin.x, rResize.origin.y, rResize.size.width, rResize.size.height);

	view.videoGravity = AVLayerVideoGravityResizeAspect;
	NSRect rAspect = view.videoBounds;
	CHECK(rectNear(rAspect, 100.0 / 3.0, 0.0, 400.0 / 3.0, 100.0),
	      "ResizeAspect videoBounds expected (33.33,0,133.33,100), got (%g,%g,%g,%g)",
	      rAspect.origin.x, rAspect.origin.y, rAspect.size.width, rAspect.size.height);

	view.videoGravity = AVLayerVideoGravityResizeAspectFill;
	NSRect rFill = view.videoBounds;
	CHECK(rectNear(rFill, 0.0, -25.0, 200.0, 150.0),
	      "ResizeAspectFill videoBounds expected (0,-25,200,150), got (%g,%g,%g,%g)",
	      rFill.origin.x, rFill.origin.y, rFill.size.width, rFill.size.height);

	// Setting videoGravity to nil resets to ResizeAspect.
	view.videoGravity = nil;
	CHECK([view.videoGravity isEqualToString:AVLayerVideoGravityResizeAspect], "nil videoGravity defaults to ResizeAspect");

	// Space keyDown: toggles play/pause.
	CHECK(player.rate == 0.0f, "player starts paused before Space keyDown:");
	NSEvent *space = [NSEvent keyEventWithType:NSEventTypeKeyDown
	                                  location:NSZeroPoint
	                             modifierFlags:0
	                                 timestamp:0.0
	                              windowNumber:0
	                                   context:nil
	                                characters:@" "
	               charactersIgnoringModifiers:@" "
	                                 isARepeat:NO
	                                   keyCode:49];
	CHECK(space != nil, "synthesized Space keyDown event");
	[view keyDown:space];
	CHECK(player.rate != 0.0f, "first Space keyDown: starts playback (rate=%g)", player.rate);
	[view keyDown:space];
	CHECK(player.rate == 0.0f, "second Space keyDown: pauses playback (rate=%g)", player.rate);

	// Detaching player clears player and resets videoBounds to NSZeroRect.
	observer->playerChanges = 0;
	view.player = nil;
	CHECK(view.player == nil, "player can be detached with nil");
	CHECK(observer->playerChanges == 1, "setting player to nil fires KVO once (got %d)", observer->playerChanges);
	BOOL zeroAfterDetach = NSEqualRects(view.videoBounds, NSZeroRect);
	CHECK(zeroAfterDetach, "videoBounds is NSZeroRect after player = nil");

	[view removeObserver:observer forKeyPath:@"videoGravity" context:kGravityContext];
	[view removeObserver:observer forKeyPath:@"player" context:kPlayerContext];
	[view removeObserver:observer forKeyPath:@"readyForDisplay" context:kReadyContext];
	[observer release];
	[view release];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		printf("usage: avkit-player-view fixture.mp4\n");
		return 1;
	}
	@autoreleasepool {
		NSString *path = [NSString stringWithUTF8String:argv[1]];
		if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil] isPlayable]) {
			printf("SKIP: %s cannot be opened (no host FFmpeg?)\n", argv[1]);
			return 77;
		}
		testDefaultsAndOverlay();
		testPlaybackBoundsAndKeys(path);
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: AVKit AVPlayerView\n");
	return 0;
}
