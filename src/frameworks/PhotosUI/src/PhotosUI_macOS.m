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
#import <AppKit/AppKit.h>

// The macOS PhotosUI framework (the UIKit one for Mac Catalyst is PhotosUI.m). It has the Live Photo
// view, which keeps what it is given and plays nothing: there is no Live Photo playback here.
@interface PHLivePhotoView : NSView {
    id _livePhoto;
    id _delegate;
    NSInteger _contentMode;
    BOOL _muted;
}
@property (retain) id livePhoto;
@property (assign) id delegate;
@property NSInteger contentMode;
@property (getter=isMuted) BOOL muted;
@end

@implementation PHLivePhotoView
@synthesize livePhoto = _livePhoto;
@synthesize delegate = _delegate;
@synthesize contentMode = _contentMode;
@synthesize muted = _muted;

- (void)dealloc {
    [_livePhoto release];
    [super dealloc];
}
@end
