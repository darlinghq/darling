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

#import <AppKit/NSShadow.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/NSRaise.h>
#import <Foundation/NSKeyedArchiver.h>
#import <UIFoundation/UIFoundationGraphicsContext.h>

// The shadow colour is an AppKit colour object, which gives its colour as a
// CGColor (owned by the colour object).
@protocol _UIFoundationShadowColor
- (CGColorRef) CGColor;
@end

@implementation NSShadow

// QUIRK: +shadow answers a new autoreleased shadow with the defaults of -init. Not in the public headers. Evidence:
// black-box observation on macOS 26.7.3 (tier 2): +[NSShadow shadow] exists and gives a shadow with no offset, no blur
// and the same colour as +alloc/-init. Test: tests/shadow-convenience-constructor.m
+ (NSShadow *) shadow {
    return [[[self alloc] init] autorelease];
}

- init {
    _offset = NSMakeSize(0, 0); // what is the default?
    // Black with one third alpha, supplied by AppKit.
    _color = [_UIFoundationTextColorForRole(_UIFoundationTextColorRoleShadow) retain];
    _blurRadius = 0;
    return self;
}

- (void) dealloc {
    [_color release];
    [super dealloc];
}

// Keyed archives keep the offset, blur radius and colour under the keys
// below; a zero offset component or blur radius is left out, and so is the
// colour while it is the default one. A colour set to nil is archived as nil.
// Keys and omissions as NSKeyedArchiver writes them on macOS 10.14.4 and
// 26.7.3. Test: tests/shadow-coding.m
static NSString *const NSShadowHorizKey = @"NSShadowHoriz";
static NSString *const NSShadowVertKey = @"NSShadowVert";
static NSString *const NSShadowBlurRadiusKey = @"NSShadowBlurRadius";
static NSString *const NSShadowColorKey = @"NSShadowColor";

+ (BOOL) supportsSecureCoding {
    return YES;
}

- initWithCoder: (NSCoder *) coder {
    if (![coder allowsKeyedCoding]) {
        NSUnimplementedMethod();
        [self release];
        return nil;
    }
    self = [self init];
    if (self == nil)
        return nil;

    _offset = NSMakeSize([coder decodeDoubleForKey: NSShadowHorizKey], [coder decodeDoubleForKey: NSShadowVertKey]);
    _blurRadius = [coder decodeDoubleForKey: NSShadowBlurRadiusKey];
    if ([coder containsValueForKey: NSShadowColorKey]) {
        Class colorClass = NSClassFromString(@"NSColor");
        id color = colorClass != Nil ? [coder decodeObjectOfClass: colorClass forKey: NSShadowColorKey]
                                     : [coder decodeObjectForKey: NSShadowColorKey];

        [_color release];
        _color = [color retain];
    }
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    if (![coder allowsKeyedCoding]) {
        NSUnimplementedMethod();
        return;
    }
    if (_offset.width != 0)
        [coder encodeDouble: _offset.width forKey: NSShadowHorizKey];
    if (_offset.height != 0)
        [coder encodeDouble: _offset.height forKey: NSShadowVertKey];
    if (_blurRadius != 0)
        [coder encodeDouble: _blurRadius forKey: NSShadowBlurRadiusKey];

    id defaultColor = _UIFoundationTextColorForRole(_UIFoundationTextColorRoleShadow);

    if (_color == nil || ![_color isEqual: defaultColor])
        [coder encodeObject: _color forKey: NSShadowColorKey];
}

- copyWithZone: (NSZone *) zone {
    NSShadow *copy = NSCopyObject(self, 0, zone);

    copy->_color = [_color copy];

    return copy;
}

- (NSSize) shadowOffset {
    return _offset;
}

- (NSColor *) shadowColor {
    return _color;
}

- (CGFloat) shadowBlurRadius {
    return _blurRadius;
}

- (void) setShadowOffset: (NSSize) offset {
    _offset = offset;
}

- (void) setShadowColor: (NSColor *) color {
    color = [color copy];
    [_color release];
    _color = color;
}

- (void) setShadowBlurRadius: (CGFloat) radius {
    _blurRadius = radius;
}

- (void) set {
    CGContextRef context = _UIFoundationCurrentCGContext();
    if (context == NULL)
        return;

    // A shadow without a colour turns the context's shadow off.
    CGColorRef color = [(id<_UIFoundationShadowColor>) _color CGColor];

    CGContextSetShadowWithColor(context, _offset, _blurRadius, color);
}

@end
