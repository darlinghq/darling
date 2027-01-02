/* Copyright (c) 2006-2007 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import "UIFoundation-ExtraIvars.h"
#import <AppKit/NSGlyphInfo.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSString.h>
#import <CoreText/CoreText.h>

@implementation NSGlyphInfo

- initWithCharacterIdentifier: (NSUInteger) identifier
                   collection: (NSCharacterCollection) collection
                    glyphName: (NSString *) glyphName
{
    UIF_EXTRA_NSGlyphInfo(self)->_identifier = identifier;
    UIF_EXTRA_NSGlyphInfo(self)->_collection = collection;
    UIF_EXTRA_NSGlyphInfo(self)->_glyphName = [glyphName copy];
    return self;
}

- (void) dealloc {
    [UIF_EXTRA_NSGlyphInfo(self)->_font release];
    [UIF_EXTRA_NSGlyphInfo(self)->_baseString release];
    [UIF_EXTRA_NSGlyphInfo(self)->_glyphName release];
    UIF_EXTRA_FREE(NSGlyphInfo, self);
    [super dealloc];
}

+ (NSGlyphInfo *)
        glyphInfoWithCharacterIdentifier: (NSUInteger) identifier
                              collection: (NSCharacterCollection) collection
                              baseString: (NSString *) baseString
{
    if (baseString == nil)
        return nil;
    NSGlyphInfo *info = [[[self alloc] initWithCharacterIdentifier: identifier collection: collection
                                                       glyphName: nil] autorelease];
    UIF_EXTRA_NSGlyphInfo(info)->_baseString = [baseString copy];
    return info;
}

+ (NSGlyphInfo *) glyphInfoWithGlyph: (NSGlyph) glyph
                             forFont: (NSFont *) font
                          baseString: (NSString *) baseString
{
    if (glyph > (CGGlyph) -1)
        return nil;
    return [self glyphInfoWithCGGlyph: (CGGlyph) glyph forFont: font baseString: baseString];
}

+ (NSGlyphInfo *) glyphInfoWithGlyphName: (NSString *) glyphName
                                 forFont: (NSFont *) font
                              baseString: (NSString *) baseString
{
    if (glyphName == nil)
        return nil;
    NSGlyph glyph = [font glyphWithName: glyphName];
    if (glyph == 0 && ![glyphName isEqualToString: @".notdef"])
        return nil;
    NSGlyphInfo *info = [self glyphInfoWithCGGlyph: (CGGlyph) glyph forFont: font baseString: baseString];
    UIF_EXTRA_NSGlyphInfo(info)->_glyphName = [glyphName copy];
    return info;
}

// Made from a glyph, it does not tell the name of the glyph (macOS 10.14.4 and 27.3).
+ (NSGlyphInfo *) glyphInfoWithCGGlyph: (CGGlyph) glyph
                               forFont: (NSFont *) font
                            baseString: (NSString *) baseString {
    if (baseString == nil || glyph >= [font numberOfGlyphs])
        return nil;
    NSGlyphInfo *info = [[[self alloc] initWithCharacterIdentifier: 0 collection: NSIdentityMappingCharacterCollection
                                                         glyphName: nil] autorelease];
    UIF_EXTRA_NSGlyphInfo(info)->_font = [font retain];
    UIF_EXTRA_NSGlyphInfo(info)->_glyphID = glyph;
    UIF_EXTRA_NSGlyphInfo(info)->_baseString = [baseString copy];
    return info;
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

// The collection is in the top byte of NSCID_RO and the character identifier below it.
- (instancetype) initWithCoder: (NSCoder *) coder {
    unsigned int identifier = (unsigned int) [coder decodeIntForKey: @"NSCID_RO"];
    self = [self initWithCharacterIdentifier: identifier & 0xFFFFFF collection: identifier >> 24
                                   glyphName: [coder decodeObjectOfClass: [NSString class] forKey: @"NSGlyphName"]];
    if (self != nil) {
        UIF_EXTRA_NSGlyphInfo(self)->_font = [[coder decodeObjectOfClass: NSClassFromString(@"NSFont") forKey: @"NSFont"] retain];
        UIF_EXTRA_NSGlyphInfo(self)->_glyphID = [coder decodeIntForKey: @"NSGlyph"];
        UIF_EXTRA_NSGlyphInfo(self)->_baseString = [[coder decodeObjectOfClass: [NSString class] forKey: @"NSString"] copy];
    }
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: [self baseString] forKey: @"NSString"];
    NSFont *font = UIF_EXTRA_NSGlyphInfo(self)->_font;
    if (font == nil) {
        [coder encodeInt: (int) ([self characterCollection] << 24 | ([self characterIdentifier] & 0xFFFFFF))
                  forKey: @"NSCID_RO"];
        return;
    }
    [coder encodeObject: font forKey: @"NSFont"];
    [coder encodeInt: [self glyphID] forKey: @"NSGlyph"];
    if ([self glyphName] != nil)
        [coder encodeObject: [self glyphName] forKey: @"NSGlyphName"];
}

- (NSString *) baseString {
    return UIF_EXTRA_NSGlyphInfo(self)->_baseString;
}

- (CGGlyph) glyphID {
    return UIF_EXTRA_NSGlyphInfo(self)->_glyphID;
}

- (NSUInteger) characterIdentifier {
    return UIF_EXTRA_NSGlyphInfo(self)->_identifier;
}

- (NSCharacterCollection) characterCollection {
    return UIF_EXTRA_NSGlyphInfo(self)->_collection;
}

- (NSString *) glyphName {
    return UIF_EXTRA_NSGlyphInfo(self)->_glyphName;
}

@end
