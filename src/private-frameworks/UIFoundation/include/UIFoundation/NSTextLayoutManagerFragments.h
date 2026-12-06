/*
 This file is part of Darling.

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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#import <AppKit/NSTextLayoutManager.h>
#import <UIFoundation/NSTextLayoutFragment.h>

// The layout fragment API of NSTextLayoutManager (public, macOS 12), written from the public documentation.

typedef NS_OPTIONS(NSUInteger, NSTextLayoutFragmentEnumerationOptions) {
    NSTextLayoutFragmentEnumerationOptionsNone = 0,
    NSTextLayoutFragmentEnumerationOptionsReverse = (1 << 0),
    NSTextLayoutFragmentEnumerationOptionsEstimatesSize = (1 << 1),
    NSTextLayoutFragmentEnumerationOptionsEnsuresLayout = (1 << 2),
    NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment = (1 << 3),
};

@interface NSTextLayoutManager (UIFoundationLayoutFragments)

// Calls the block for the layout fragment that contains the location, then for the fragments after it (before it, starting
// with the one holding the character before the location, with Reverse) until the block returns NO or the text ends. A nil
// location starts at the beginning (the end with Reverse). Fragments are always laid out when the block sees them, so
// EstimatesSize and EnsuresLayout change nothing. EnsuresExtraLineFragment adds the empty line after a final separator
// (or of an empty text) as a last fragment. Returns where the enumeration stopped: the end of the last fragment visited
// (its start with Reverse), or the location given when there was none. The block may edit the text: the enumeration goes on
// at the same text. Do not enumerate inside an open beginEditing/endEditing batch: the layout hears of its edits at the end.
- (id<NSTextLocation>) enumerateTextLayoutFragmentsFromLocation: (id<NSTextLocation>) location
                                                        options: (NSTextLayoutFragmentEnumerationOptions) options
                                                     usingBlock: (BOOL (^)(NSTextLayoutFragment *layoutFragment)) block;
// The fragment whose frame, with its margins, contains the point's y in the text container's coordinate space; nil above the
// first fragment's frame or below the last (the extra line fragment included when the text ends with a separator).
- (NSTextLayoutFragment *) textLayoutFragmentForPosition: (CGPoint) position;
// The fragment that contains the location; the one holding the last character for the end of the text, or the extra line
// fragment when the text ends with a separator or is empty. nil for a location that is not in the document.
- (NSTextLayoutFragment *) textLayoutFragmentForLocation: (id<NSTextLocation>) location;

@end
