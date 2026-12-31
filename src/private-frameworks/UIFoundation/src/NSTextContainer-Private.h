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

// No TextKit 2 imports: NSTextContainer.m is also built for PowerPC, which cannot take the block syntax of those headers.
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSParagraphStyle.h>

@class NSTextLayoutManager;

// AppKit's NSTextContainer header does not declare these; UIFoundation implements them in NSTextContainer.m.
@interface NSTextContainer (UIFoundationTextLayoutManager)
// The TextKit 2 layout manager whose container this is (macOS 12); nil for a container of a text view's own layout manager.
- (NSTextLayoutManager *) textLayoutManager;
// The layout manager calls these: the pointer is unretained, and only the manager it points at may clear it.
- (void) _darlingSetTextLayoutManager: (NSTextLayoutManager *) textLayoutManager;
- (void) _darlingDetachFromTextLayoutManager: (NSTextLayoutManager *) textLayoutManager;
@end


@interface NSTextContainer (UIFoundationLineBreakMode)
- (NSLineBreakMode) lineBreakMode;
- (void) setLineBreakMode: (NSLineBreakMode) mode;
@end

static inline BOOL UIFIsTruncatingLineBreakMode(NSLineBreakMode mode) {
    return mode == NSLineBreakByTruncatingHead || mode == NSLineBreakByTruncatingMiddle ||
           mode == NSLineBreakByTruncatingTail;
}
