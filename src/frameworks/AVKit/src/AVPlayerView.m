/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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

#import <AVKit/AVPlayerView.h>
#import <QuartzCore/QuartzCore.h>
#import <darling-stub-forwarding.h>
#include <math.h>

static void * const AVPlayerViewReadyForDisplayContext = (void *)&AVPlayerViewReadyForDisplayContext;

@implementation AVPlayerView

@synthesize controlsStyle = _controlsStyle;
@synthesize showsFrameSteppingButtons = _showsFrameSteppingButtons;
@synthesize showsSharingServiceButton = _showsSharingServiceButton;
@synthesize showsFullScreenToggleButton = _showsFullScreenToggleButton;
@synthesize updatesNowPlayingInfoCenter = _updatesNowPlayingInfoCenter;
@synthesize allowsPictureInPicturePlayback = _allowsPictureInPicturePlayback;
@synthesize actionPopUpButtonMenu = _actionPopUpButtonMenu;

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    if ([key isEqualToString:@"player"] || [key isEqualToString:@"videoGravity"]) {
        return NO;
    }
    return [super automaticallyNotifiesObserversForKey:key];
}

- (void)_commonInit
{
    if (_playerLayer != nil)
        return;

    _controlsStyle = AVPlayerViewControlsStyleDefault;
    _updatesNowPlayingInfoCenter = YES;
    _videoGravity = [AVLayerVideoGravityResizeAspect copy];

    [self setWantsLayer:YES];
    CALayer *backingLayer = [self layer];
    if (!backingLayer) {
        backingLayer = [CALayer layer];
        [self setLayer:backingLayer];
    }

    _playerLayer = [[AVPlayerLayer alloc] init];
    _playerLayer.videoGravity = _videoGravity;
    _playerLayer.frame = self.bounds;
    [backingLayer insertSublayer:_playerLayer atIndex:0];

    [_playerLayer addObserver:self
                   forKeyPath:@"readyForDisplay"
                      options:NSKeyValueObservingOptionPrior
                      context:AVPlayerViewReadyForDisplayContext];
    _observingPlayerLayer = YES;
}

- (instancetype)initWithFrame:(NSRect)frameRect
{
    self = [super initWithFrame:frameRect];
    if (self) {
        [self _commonInit];
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)decoder
{
    self = [super initWithCoder:decoder];
    if (self) {
        [self _commonInit];
    }
    return self;
}

- (void)dealloc
{
    if (_observingPlayerLayer && _playerLayer) {
        [_playerLayer removeObserver:self
                          forKeyPath:@"readyForDisplay"
                             context:AVPlayerViewReadyForDisplayContext];
        _observingPlayerLayer = NO;
    }
    _playerLayer.player = nil;
    [_playerLayer removeFromSuperlayer];
    [_playerLayer release];
    _playerLayer = nil;
    [_videoGravity release];
    _videoGravity = nil;
    [_contentOverlayView release];
    _contentOverlayView = nil;
    [_actionPopUpButtonMenu release];
    _actionPopUpButtonMenu = nil;
    [super dealloc];
}

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
    if (context == AVPlayerViewReadyForDisplayContext) {
        BOOL isPrior = [[change objectForKey:NSKeyValueChangeNotificationIsPriorKey] boolValue];
        if (isPrior) {
            [self willChangeValueForKey:@"readyForDisplay"];
            if (!_suppressVideoBoundsFromLayerKVO) {
                [self willChangeValueForKey:@"videoBounds"];
            }
        } else {
            if (!_suppressVideoBoundsFromLayerKVO) {
                [self didChangeValueForKey:@"videoBounds"];
            }
            [self didChangeValueForKey:@"readyForDisplay"];
        }
        return;
    }
    [super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
}

- (AVPlayer *)player
{
    return _playerLayer.player;
}

- (void)setPlayer:(AVPlayer *)player
{
    if (_playerLayer.player == player)
        return;
    [self willChangeValueForKey:@"player"];
    [self willChangeValueForKey:@"videoBounds"];
    _suppressVideoBoundsFromLayerKVO = YES;
    _playerLayer.player = player;
    _suppressVideoBoundsFromLayerKVO = NO;
    [self didChangeValueForKey:@"videoBounds"];
    [self didChangeValueForKey:@"player"];
}

- (AVLayerVideoGravity)videoGravity
{
    return _videoGravity;
}

- (void)setVideoGravity:(AVLayerVideoGravity)videoGravity
{
    AVLayerVideoGravity effective = videoGravity ?: AVLayerVideoGravityResizeAspect;
    if ([_videoGravity isEqualToString:effective])
        return;
    [self willChangeValueForKey:@"videoGravity"];
    [self willChangeValueForKey:@"videoBounds"];
    [_videoGravity release];
    _videoGravity = [effective copy];
    _playerLayer.videoGravity = _videoGravity;
    [self didChangeValueForKey:@"videoBounds"];
    [self didChangeValueForKey:@"videoGravity"];
}

- (BOOL)isReadyForDisplay
{
    return [_playerLayer isReadyForDisplay];
}

- (BOOL)canBeginTrimming
{
    return NO;
}

- (NSRect)videoBounds
{
    AVPlayerItem *item = _playerLayer.player.currentItem;
    if (!item)
        return NSZeroRect;

    CGSize videoSize = item.presentationSize;
    NSRect bounds = self.bounds;
    if (!isfinite(videoSize.width) || !isfinite(videoSize.height) ||
        !(videoSize.width > 0.0) || !(videoSize.height > 0.0) ||
        !isfinite(bounds.size.width) || !isfinite(bounds.size.height) ||
        !(bounds.size.width > 0.0) || !(bounds.size.height > 0.0)) {
        return NSZeroRect;
    }

    if ([_videoGravity isEqualToString:AVLayerVideoGravityResize]) {
        return bounds;
    }

    CGFloat scaleX = bounds.size.width / videoSize.width;
    CGFloat scaleY = bounds.size.height / videoSize.height;
    CGFloat scale;
    if ([_videoGravity isEqualToString:AVLayerVideoGravityResizeAspectFill]) {
        scale = (scaleX > scaleY) ? scaleX : scaleY;
    } else {
        scale = (scaleX < scaleY) ? scaleX : scaleY;
    }

    CGFloat width = videoSize.width * scale;
    CGFloat height = videoSize.height * scale;
    CGFloat x = bounds.origin.x + (bounds.size.width - width) * 0.5;
    CGFloat y = bounds.origin.y + (bounds.size.height - height) * 0.5;
    return NSMakeRect(x, y, width, height);
}

- (NSView *)contentOverlayView
{
    if (!_contentOverlayView) {
        _contentOverlayView = [[NSView alloc] initWithFrame:self.bounds];
        [_contentOverlayView setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
        [self addSubview:_contentOverlayView];
    }
    return _contentOverlayView;
}

- (void)_updateSublayerFrames
{
    NSRect bounds = self.bounds;
    if (_playerLayer) {
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        _playerLayer.frame = bounds;
        [CATransaction commit];
    }
    if (_contentOverlayView) {
        [_contentOverlayView setFrame:bounds];
    }
}

- (void)layout
{
    [super layout];
    [self _updateSublayerFrames];
}

- (void)resizeSubviewsWithOldSize:(NSSize)oldSize
{
    [super resizeSubviewsWithOldSize:oldSize];
    [self _updateSublayerFrames];
}

- (void)setFrameSize:(NSSize)newSize
{
    [super setFrameSize:newSize];
    [self _updateSublayerFrames];
}

- (void)setBounds:(NSRect)bounds
{
    [super setBounds:bounds];
    [self _updateSublayerFrames];
}

- (BOOL)acceptsFirstResponder
{
    return YES;
}

- (void)keyDown:(NSEvent *)event
{
    if ([[event charactersIgnoringModifiers] isEqualToString:@" "]) {
        AVPlayer *player = self.player;
        if (player) {
            if (player.rate != 0.0f) {
                [player pause];
            } else {
                [player play];
            }
            return;
        }
    }
    [super keyDown:event];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
