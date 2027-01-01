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

#import <AVKit/AVLegibleMediaOptionsMenuController.h>
#import <objc/runtime.h>

@implementation AVLegibleMediaOptionsMenuController

- (instancetype)initWithPlayer:(AVPlayer *)player
{
    self = [super init];
    if (self != nil) {
        _player = [player retain];
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_delegate, nil);
    [_player release];
    [super dealloc];
}

- (NSMenu *)menuWithContents:(AVLegibleMediaOptionsMenuContents)contents
{
    // Known difference: no track or caption appearance options are built here, so every request gets the
    // documented result for a menu that cannot be built. macOS 26.7.3 returns a menu of caption styles
    // and on/off items even without a player.
    return nil;
}

- (AVLegibleMediaOptionsMenuState)menuState
{
    // QUIRK: without a player the menu is disabled with reason 0. The number is not published. Evidence:
    // black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/avkit_legible_media_menu.m
    AVLegibleMediaOptionsMenuState state = { NO, 0 };
    return state;
}

- (AVPlayer *)player
{
    return _player;
}

- (void)setPlayer:(AVPlayer *)player
{
    [player retain];
    [_player release];
    _player = player;
}

- (id<AVLegibleMediaOptionsMenuControllerDelegate>)delegate
{
    return objc_loadWeak(&_delegate);
}

- (void)setDelegate:(id<AVLegibleMediaOptionsMenuControllerDelegate>)delegate
{
    objc_storeWeak(&_delegate, delegate);
}

@end
