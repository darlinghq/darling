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
#import <AppKit/NSTextLayoutManager.h>
#import <UIFoundation/NSTextLayoutFragment.h>

// The rendering attribute API of NSTextLayoutManager (public, macOS 12), written from the public documentation. Rendering
// attributes colour and decorate text when it is drawn and never change its layout: they sit on top of the content's own
// attributes. They follow the characters through edits, and edits of the characters drop the ones in the replaced range (also
// ones set for it while the edit is processed, when the edit does not change the text's length).
// Drawn here: NSForegroundColorAttributeName and NSBackgroundColorAttributeName; other keys are kept and reported only.

@interface NSTextLayoutManager (UIFoundationRenderingAttributes)

// Called for each layout fragment when it is laid out and when its rendering attributes are invalidated, to set the
// rendering attributes of its range (syntax colouring).
@property(copy) void (^renderingAttributesValidator)(NSTextLayoutManager *textLayoutManager, NSTextLayoutFragment *layoutFragment);

// Replaces the rendering attributes of the range with exactly these.
- (void) setRenderingAttributes: (NSDictionary *) renderingAttributes forTextRange: (NSTextRange *) textRange;
// Sets one rendering attribute over the range; a nil value removes it.
- (void) addRenderingAttribute: (NSString *) renderingAttribute value: (id) value forTextRange: (NSTextRange *) textRange;
- (void) removeRenderingAttribute: (NSString *) renderingAttribute forTextRange: (NSTextRange *) textRange;
// Calls the block for each run of text that has rendering attributes, from the one containing the location forward (backward
// with reverse; a nil location is the start, or the end with reverse), until it returns NO. Runs without rendering
// attributes are skipped.
- (void) enumerateRenderingAttributesFromLocation: (id<NSTextLocation>) location
                                          reverse: (BOOL) reverse
                                       usingBlock: (BOOL (^)(NSTextLayoutManager *textLayoutManager, NSDictionary *attributes,
                                                             NSTextRange *textRange)) block;
// Calls the validator again for the laid out fragments that intersect the range.
- (void) invalidateRenderingAttributesForTextRange: (NSTextRange *) textRange;

@end
