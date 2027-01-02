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
#import "SPRemoteConnection.h"

@interface SPRemoteSurface : NSObject {
    SPRemoteConnection *_connection;
    NSWindow *_window;
    uint32_t _number, _width, _height, _capacity, _outstanding;
    int _backing;
    void *_mapping;
    CGFloat _scale;
    NSRect _pending;
    BOOL _whole, _publishing;
}
- (id)initWithWindow:(NSWindow *)window connection:(SPRemoteConnection *)connection number:(uint32_t)number;
- (void)displayIfNeeded;
- (void)addDamage:(NSRect)rect; // in the window's coordinates
- (BOOL)frameTaken:(uint32_t)sequence;
- (void)setScale:(CGFloat)scale;
- (void)refresh;
- (NSWindow *)window;
- (uint32_t)number;
@end

void SPRSetWindowFocus(NSWindow *window, BOOL focused);
// The location and the content view's own coordinates count from its bottom left corner in the protocol.
NSPoint SPRWindowPoint(NSWindow *window, NSPoint location);
NSEvent *SPREventFromPacket(SPRType type, SPRReader reader, NSWindow *window);
void SPRWriteImage(SPRWriter *writer, NSImage *image);
void SPRWriteViewImage(SPRWriter *writer, NSView *view);
uint32_t SPRCursorKind(NSCursor *cursor);
