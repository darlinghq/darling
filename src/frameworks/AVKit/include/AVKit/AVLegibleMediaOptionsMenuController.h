/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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
#import <AppKit/NSMenu.h>

NS_ASSUME_NONNULL_BEGIN

@class AVPlayer;
@class AVLegibleMediaOptionsMenuController;

// No constants are declared for these two types: Apple does not publish their values.
typedef NSInteger AVLegibleMediaOptionsMenuContents
    API_AVAILABLE(macos(26.4), ios(26.4), macCatalyst(26.4), visionos(26.4));
// Available from macOS 26.4. Not marked, because the older struct below has a field of this type.
typedef NSInteger AVLegibleMediaOptionsMenuStateChangeReason;

typedef struct API_AVAILABLE(macos(10.9), ios(8.0), macCatalyst(13.0), visionos(1.0))
AVLegibleMediaOptionsMenuState {
    BOOL enabled;
    AVLegibleMediaOptionsMenuStateChangeReason reason;
} AVLegibleMediaOptionsMenuState;

API_AVAILABLE(macos(26.4), ios(26.4), macCatalyst(26.4), visionos(26.4))
@protocol AVLegibleMediaOptionsMenuControllerDelegate <NSObject>
@optional
- (void)legibleMenuController:(AVLegibleMediaOptionsMenuController *)menuController
           didChangeMenuState:(AVLegibleMediaOptionsMenuState)state;
- (void)legibleMenuController:(AVLegibleMediaOptionsMenuController *)menuController
    didRequestCaptionPreviewForProfileID:(NSString *)profileID;
- (void)legibleMenuControllerDidRequestStoppingSubtitleCaptionPreview:
    (AVLegibleMediaOptionsMenuController *)menuController;
@end

API_AVAILABLE(macos(26.4), ios(26.4), macCatalyst(26.4), visionos(26.4))
@interface AVLegibleMediaOptionsMenuController : NSObject
{
@private
    AVPlayer *_player;
    id _delegate;
}

- (instancetype)initWithPlayer:(nullable AVPlayer *)player;

- (nullable NSMenu *)menuWithContents:(AVLegibleMediaOptionsMenuContents)contents;

@property (nonatomic, readonly) AVLegibleMediaOptionsMenuState menuState;

// Not nullable, as on Apple's page, although it is nil for a controller made without a player.
@property (nonatomic, retain) AVPlayer *player;

@property (nonatomic, weak, nullable) id<AVLegibleMediaOptionsMenuControllerDelegate> delegate;

@end

NS_ASSUME_NONNULL_END
