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

#import "SPRemoteSurface.h"
#import "SPRemoteView.h"
#import <AppKit/DarlingMenuPresenter.h>

@interface SPRemoteMenuPresenter : NSObject <DarlingMenuPresenter> {
    SPRemoteConnection *_connection;
    SPRemoteSurface **_surfaces;
    NSMutableDictionary *_items;
    NSMenuItem *_choice, *_highlight;
    uint32_t _sequence, _cancelledSequence;
    BOOL _finished;
}
- (id)initWithConnection:(SPRemoteConnection *)connection surfaces:(SPRemoteSurface **)surfaces;
- (BOOL)isTracking;
- (void)cancel;
- (BOOL)receive:(SPRType)type payload:(SPRReader)reader;
@end

@interface SPRemoteMenuHost : NSObject <NSMenuDelegate> {
    SPRemoteConnection *_connection;
    NSMenu *_menu;
    uint32_t _sequence;
}
- (id)initWithConnection:(SPRemoteConnection *)connection;
- (BOOL)show:(SPRReader)reader inView:(SPRemoteView *)view sequence:(uint32_t)sequence;
- (BOOL)cancel:(uint32_t)sequence;
- (void)disconnect;
@end
