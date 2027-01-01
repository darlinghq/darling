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

#import <UIKit/UIKit.h>
#import <darling-stub-forwarding.h>

// The AVKit classes of Mac Catalyst that are built on UIKit. Picture in picture is not supported: the controllers
// report it unsupported and impossible, which the documentation asks apps to check, and starting it does nothing.
// The player view controller keeps its player but does not draw video yet.

NS_ASSUME_NONNULL_BEGIN

@class AVPlayer, AVPictureInPictureController, AVSampleBufferDisplayLayer, AVPlayerLayer;

@interface AVPictureInPictureVideoCallViewController : UIViewController
@end

@interface AVPictureInPictureControllerContentSource : NSObject
- (instancetype)initWithActiveVideoCallSourceView:(UIView *)sourceView contentViewController:(AVPictureInPictureVideoCallViewController *)contentViewController;
- (instancetype)initWithPlayerLayer:(AVPlayerLayer *)playerLayer;
@property (nonatomic, weak, readonly, nullable) UIView *activeVideoCallSourceView;
@property (nonatomic, readonly, nullable) AVPictureInPictureVideoCallViewController *activeVideoCallContentViewController;
@property (nonatomic, readonly, nullable) AVPlayerLayer *playerLayer;
@end

@protocol AVPictureInPictureControllerDelegate <NSObject>
@optional
- (void)pictureInPictureController:(AVPictureInPictureController *)controller failedToStartPictureInPictureWithError:(NSError *)error;
@end

@interface AVPictureInPictureController : NSObject
+ (BOOL)isPictureInPictureSupported;
- (nullable instancetype)initWithContentSource:(AVPictureInPictureControllerContentSource *)contentSource;
- (nullable instancetype)initWithPlayerLayer:(AVPlayerLayer *)playerLayer;
@property (nonatomic, strong, nullable) AVPictureInPictureControllerContentSource *contentSource;
@property (nonatomic, weak, nullable) id<AVPictureInPictureControllerDelegate> delegate;
@property (nonatomic, readonly, getter=isPictureInPicturePossible) BOOL pictureInPicturePossible;
@property (nonatomic, readonly, getter=isPictureInPictureActive) BOOL pictureInPictureActive;
@property (nonatomic, readonly, getter=isPictureInPictureSuspended) BOOL pictureInPictureSuspended;
@property (nonatomic) BOOL canStartPictureInPictureAutomaticallyFromInline;
@property (nonatomic) BOOL requiresLinearPlayback;
- (void)startPictureInPicture;
- (void)stopPictureInPicture;
- (void)invalidatePlaybackState;
@end

@interface AVPlayerViewController : UIViewController
@property (nonatomic, strong, nullable) AVPlayer *player;
@property (nonatomic) BOOL showsPlaybackControls;
@property (nonatomic, copy) NSString *videoGravity;
@property (nonatomic) BOOL allowsPictureInPicturePlayback;
@property (nonatomic) BOOL entersFullScreenWhenPlaybackBegins;
@property (nonatomic) BOOL exitsFullScreenWhenPlaybackEnds;
@property (nonatomic) BOOL canStartPictureInPictureAutomaticallyFromInline;
@property (nonatomic, readonly, getter=isReadyForDisplay) BOOL readyForDisplay;
@property (nonatomic, readonly) UIView *contentOverlayView;
@end

// An interaction that reports the presses of hardware capture buttons. Darling has none, so the handler is never
// called.
@interface AVCaptureEventInteraction : NSObject <UIInteraction>
- (instancetype)initWithEventHandler:(void (^)(id event))handler;
- (instancetype)initWithPrimaryEventHandler:(void (^)(id event))primaryHandler
                      secondaryEventHandler:(void (^)(id event))secondaryHandler;
@property (nonatomic, weak, readonly, nullable) UIView *view;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@end

@implementation AVCaptureEventInteraction {
    __weak UIView *_view;
}

- (instancetype)initWithEventHandler:(void (^)(id))handler
{
    if ((self = [super init])) {
        _enabled = YES;
    }
    return self;
}

- (instancetype)initWithPrimaryEventHandler:(void (^)(id))primaryHandler
                      secondaryEventHandler:(void (^)(id))secondaryHandler
{
    return [self initWithEventHandler:primaryHandler];
}

- (nullable UIView *)view
{
    return _view;
}

- (void)willMoveToView:(nullable UIView *)view
{
}

- (void)didMoveToView:(nullable UIView *)view
{
    _view = view;
}

@end

NS_ASSUME_NONNULL_END

@implementation AVPictureInPictureVideoCallViewController
@end

@implementation AVPictureInPictureControllerContentSource

- (instancetype)initWithActiveVideoCallSourceView:(UIView *)sourceView contentViewController:(AVPictureInPictureVideoCallViewController *)contentViewController
{
	if (!(self = [super init]))
		return nil;
	_activeVideoCallSourceView = sourceView;
	_activeVideoCallContentViewController = contentViewController;
	return self;
}

- (instancetype)initWithPlayerLayer:(AVPlayerLayer *)playerLayer
{
	if (!(self = [super init]))
		return nil;
	_playerLayer = playerLayer;
	return self;
}

@end

@implementation AVPictureInPictureController

+ (BOOL)isPictureInPictureSupported
{
	return NO;
}

- (instancetype)initWithContentSource:(AVPictureInPictureControllerContentSource *)contentSource
{
	if (!(self = [super init]))
		return nil;
	_contentSource = contentSource;
	return self;
}

- (instancetype)initWithPlayerLayer:(AVPlayerLayer *)playerLayer
{
	return [self initWithContentSource: [[AVPictureInPictureControllerContentSource alloc] initWithPlayerLayer: playerLayer]];
}

- (BOOL)isPictureInPicturePossible { return NO; }
- (BOOL)isPictureInPictureActive { return NO; }
- (BOOL)isPictureInPictureSuspended { return NO; }

- (void)startPictureInPicture
{
}

- (void)stopPictureInPicture
{
}

- (void)invalidatePlaybackState
{
}

@end

@implementation AVPlayerViewController {
	UIView *_overlay;
}

- (instancetype)initWithNibName:(NSString *)nibNameOrNil bundle:(NSBundle *)nibBundleOrNil
{
	if (!(self = [super initWithNibName: nibNameOrNil bundle: nibBundleOrNil]))
		return nil;
	// The documented defaults.
	_showsPlaybackControls = YES;
	_videoGravity = @"AVLayerVideoGravityResizeAspect";
	_allowsPictureInPicturePlayback = YES;
	return self;
}

- (BOOL)isReadyForDisplay
{
	return NO;
}

- (UIView *)contentOverlayView
{
	if (!_overlay) {
		_overlay = [[UIView alloc] initWithFrame: self.view.bounds];
		_overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
		[self.view addSubview: _overlay];
	}
	return _overlay;
}

@end

// Private, Books links it. A plain view here, which logs unknown messages and answers them with nil.
@interface AVBackgroundView : UIView
@end

@implementation AVBackgroundView

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end

@interface AVRoutePickerView : UIView
@property (nonatomic, weak) id delegate;
@property (nonatomic, strong) UIColor *activeTintColor;
@property (nonatomic) BOOL prioritizesVideoDevices;
@end

@implementation AVRoutePickerView

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
