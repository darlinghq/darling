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

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, AVPlayerViewControlsStyle) {
    AVPlayerViewControlsStyleNone = 0,
    AVPlayerViewControlsStyleInline = 1,
    AVPlayerViewControlsStyleFloating = 2,
    AVPlayerViewControlsStyleMinimal = 3,
    AVPlayerViewControlsStyleDefault = AVPlayerViewControlsStyleInline,
};

@interface AVPlayerView : NSView {
@private
    AVPlayerLayer *_playerLayer;
    AVPlayerViewControlsStyle _controlsStyle;
    AVLayerVideoGravity _videoGravity;
    NSView *_contentOverlayView;
    BOOL _showsFrameSteppingButtons;
    BOOL _showsSharingServiceButton;
    BOOL _showsFullScreenToggleButton;
    BOOL _updatesNowPlayingInfoCenter;
    BOOL _allowsPictureInPicturePlayback;
    NSMenu *_actionPopUpButtonMenu;
    BOOL _observingPlayerLayer;
    BOOL _suppressVideoBoundsFromLayerKVO;
}

- (nullable instancetype)initWithCoder:(NSCoder *)decoder;

@property (nonatomic, retain, nullable) AVPlayer *player;
@property (nonatomic, assign) AVPlayerViewControlsStyle controlsStyle;
@property (nonatomic, copy, null_resettable) AVLayerVideoGravity videoGravity;
@property (nonatomic, readonly, getter=isReadyForDisplay) BOOL readyForDisplay;
@property (nonatomic, readonly) NSRect videoBounds;
@property (nonatomic, readonly, nullable) NSView *contentOverlayView;
@property (nonatomic, assign) BOOL showsFrameSteppingButtons;
@property (nonatomic, assign) BOOL showsSharingServiceButton;
@property (nonatomic, assign) BOOL showsFullScreenToggleButton;
@property (nonatomic, assign) BOOL updatesNowPlayingInfoCenter;
@property (nonatomic, assign) BOOL allowsPictureInPicturePlayback;
@property (nonatomic, readonly) BOOL canBeginTrimming;
@property (nonatomic, retain, nullable) NSMenu *actionPopUpButtonMenu;

@end

NS_ASSUME_NONNULL_END
