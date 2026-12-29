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


// Characters that one glyph, or a few glyphs placed by CoreText, stand for together: an emoji sequence, or a cluster of a
// script whose letters join or move, as Arabic and those of India. As NSLayoutManager
// does on macOS 26.7.3 (black-box), glyph indexes stay character indexes; the first character has the glyph, the others
// have null glyphs that take no room. Test: tests/src/uifoundation_emoji_sequences.m

#import <CoreText/CoreText.h>
#import <AppKit/NSLayoutManager.h>
#import <Foundation/Foundation.h>

@interface _UIFGlyphSequence : NSObject {
    @public
    NSRange _range; // of characters, and of glyphs
    CGFloat _width;
    NSUInteger _count; // of the glyphs that are drawn
    CGGlyph *_glyphs;
    CGPoint *_positions; // from the start of the sequence, y up
    CTFontRef *_fonts; // one for each glyph
    id _shared; // the sequence that owns the arrays above, when another does
}
@end

// The sequences of a paragraph that CoreText lays out, in order; nil when there are none, which is quick to find out.
// They are made with the fonts that the layout manager lays the text out with.
NSArray *_UIFGlyphSequencesInParagraph(NSAttributedString *text, NSRange paragraph, NSLayoutManager *layoutManager);
