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

@interface SPRemoteView : NSView <NSTextInputClient, NSMenuItemValidation> {
    SPRemoteConnection *_connection;
    uint32_t _surface, _pixelWidth, _pixelHeight, _editState;
    NSMutableData *_pixels;
    NSTrackingArea *_tracking;
    NSCursor *_remoteCursor;
    NSRange _selected, _marked;
    NSRect _candidate;
    BOOL _hasFocus, _applicationActive, _showsToolTip, _pointerInside;
    NSEvent *_interpreting;
    BOOL _interpreted;
}
- (id)initWithFrame:(NSRect)frame connection:(SPRemoteConnection *)connection surface:(uint32_t)surface;
- (BOOL)takeFrame:(SPRReader)reader pixels:(const void *)pixels;
- (void)focusChanged;
- (void)sendViewport;
- (void)tabOutBackwards:(BOOL)backwards;
- (void)setRemoteEditState:(uint32_t)state;
- (void)setRemoteTextState:(SPRReader)reader;
- (void)setRemoteCursor:(SPRReader)reader;
- (void)showRemoteToolTip:(NSString *)text;
- (void)disconnect;
@end

NSRect SPRReadRect(SPRReader *reader);
void SPRWriteRect(SPRWriter *writer, NSRect rect);
NSRange SPRReadRange(SPRReader *reader);
void SPRWriteRange(SPRWriter *writer, NSRange range);
NSImage *SPRReadImage(SPRReader *reader);
SEL SPREditSelector(unsigned action);
