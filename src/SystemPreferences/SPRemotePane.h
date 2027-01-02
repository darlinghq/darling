/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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
#import <PreferencePanes/PreferencePanes.h>
#import "SPRemoteView.h"
#import "SPRelaunch.h"

@class SPRemotePane, SPRemoteMenuHost;

@protocol SPRemotePaneDelegate <NSObject>
- (void)remotePaneDidLoad:(SPRemotePane *)controller;
- (void)remotePane:(SPRemotePane *)controller failed:(NSString *)message;
// Asked when the pane has not answered for a while; an answer that arrives meanwhile aborts the modal session.
- (BOOL)remotePaneShouldForceQuit:(SPRemotePane *)controller whileOpening:(BOOL)opening;
@end

@interface SPRemotePane : NSPreferencePane <SPRemoteConnectionDelegate, NSWindowDelegate> {
    SPRemoteConnection *_connection;
    SPRemoteMenuHost *_menus;
    id<SPRemotePaneDelegate> _remoteDelegate;
    SPRemoteView *_views[SPRMaxSurface];
    NSWindow *_windows[SPRMaxSurface];
    uint32_t _parents[SPRMaxSurface], _kinds[SPRMaxSurface];
    uint32_t _openRequest, _leaveRequest, _leftRequest;
    pid_t _child;
    NSTimer *_timer;
    CGFloat _fitHeight;
    BOOL _selected, _askingForceQuit, _finished;
}
+ (NSString *)helperPath;
- (id)initWithBundle:(NSBundle *)bundle architecture:(SPArchitecture)architecture
            delegate:(id<SPRemotePaneDelegate>)delegate error:(int *)error;
- (void)stop;
@end
