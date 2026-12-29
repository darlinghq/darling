/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSShadow.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextSelection.h>
#import <objc/runtime.h>

static NSInteger compareTextRanges(id a, id b, void *context) {
    NSTextRange *ra = a, *rb = b;
    NSComparisonResult startCmp = [ra.location compare: rb.location];
    if (startCmp != NSOrderedSame)
        return startCmp;
    return [ra.endLocation compare: rb.endLocation];
}

// Sorts the ranges and merges the ones that overlap, as the header of the public API describes. Ranges that only
// touch stay separate. Objects that are not text ranges are stored unchanged.
static NSArray<NSTextRange *> *normalizedTextRanges(NSArray<NSTextRange *> *textRanges) {
    if (textRanges == nil || [textRanges count] == 0)
        return [NSArray array];

    for (id item in textRanges) {
        if (![item isKindOfClass: [NSTextRange class]])
            return [[textRanges copy] autorelease];
    }

    NSArray<NSTextRange *> *sorted = [textRanges sortedArrayUsingFunction: compareTextRanges context: NULL];

    NSMutableArray<NSTextRange *> *merged = [NSMutableArray arrayWithCapacity: [sorted count]];
    for (NSTextRange *range in sorted) {
        NSTextRange *last = [merged lastObject];
        if (last != nil && [range.location compare: last.endLocation] == NSOrderedAscending) {
            NSTextRange *combined = [last textRangeByFormingUnionWithTextRange: range];
            if (combined != nil) {
                [merged replaceObjectAtIndex: [merged count] - 1 withObject: combined];
                continue;
            }
        }
        [merged addObject: range];
    }

    return [[merged copy] autorelease];
}

static NSSet<Class> *typingAttributeAllowedClasses(NSSet<Class> *callerClasses) {
    NSMutableSet<Class> *classes = [NSMutableSet setWithObjects:
        [NSDictionary class], [NSString class], [NSNumber class], [NSValue class],
        [NSData class], [NSArray class], [NSDate class], [NSURL class],
        [NSAttributedString class],
        [NSParagraphStyle class], [NSShadow class], [NSTextAttachment class],
        nil];
    static const char *const extraClassNames[] = {
        // NSColor and NSFont are AppKit's, above UIFoundation: looked up by name.
        "NSColor", "NSFont", "NSTextAlternatives", "NSPresentationIntent"
    };
    for (size_t i = 0; i < sizeof(extraClassNames) / sizeof(extraClassNames[0]); i++) {
        Class cls = objc_getClass(extraClassNames[i]);
        if (cls != Nil)
            [classes addObject: cls];
    }
    if (callerClasses != nil)
        [classes unionSet: callerClasses];
    return classes;
}

// Public API (macOS 12). The text ranges are archived as they are: NSTextRange does not adopt NSCoding, so
// archiving a selection that has ranges fails in the coder, as it does on macOS.
@implementation NSTextSelection

@synthesize textRanges = _textRanges;
@synthesize granularity = _granularity;
@synthesize affinity = _affinity;
@synthesize transient = _transient;

+ (BOOL) supportsSecureCoding {
    return YES;
}

// -init is only marked unavailable in the header; the call works and yields an empty upstream selection.
- (instancetype) init {
    return [self initWithRanges: [NSArray array]
                       affinity: NSTextSelectionAffinityUpstream
                    granularity: NSTextSelectionGranularityCharacter];
}

- (instancetype) initWithRanges: (NSArray<NSTextRange *> *) textRanges
                       affinity: (NSTextSelectionAffinity) affinity
                    granularity: (NSTextSelectionGranularity) granularity
{
    self = [super init];
    if (self == nil)
        return nil;

    _textRanges = [normalizedTextRanges(textRanges) retain];
    _affinity = affinity;
    _granularity = granularity;
    _transient = NO;
    _anchorPositionOffset = 0.0;
    _logical = NO;
    _secondarySelectionLocation = nil;
    _typingAttributes = [[NSDictionary alloc] init];
    return self;
}

- (instancetype) initWithRange: (NSTextRange *) range
                      affinity: (NSTextSelectionAffinity) affinity
                   granularity: (NSTextSelectionGranularity) granularity
{
    NSArray<NSTextRange *> *ranges = range != nil ? [NSArray arrayWithObject: range] : [NSArray array];
    return [self initWithRanges: ranges affinity: affinity granularity: granularity];
}

- (instancetype) initWithLocation: (id<NSTextLocation>) location
                         affinity: (NSTextSelectionAffinity) affinity
{
    NSTextRange *range = location != nil
        ? [[[NSTextRange alloc] initWithLocation: location] autorelease]
        : nil;
    NSArray<NSTextRange *> *ranges = range != nil ? [NSArray arrayWithObject: range] : [NSArray array];
    return [self initWithRanges: ranges
                       affinity: affinity
                    granularity: NSTextSelectionGranularityCharacter];
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    self = [super init];
    if (self == nil)
        return nil;
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }

    NSSet *callerClasses = [coder allowedClasses];

    if ([coder containsValueForKey: @"NSTextRanges"]) {
        NSMutableSet *rangeClasses = [NSMutableSet setWithObjects: [NSArray class], [NSTextRange class], nil];
        if (callerClasses != nil)
            [rangeClasses unionSet: callerClasses];

        NSArray *decodedRanges = [coder decodeObjectOfClasses: rangeClasses forKey: @"NSTextRanges"];
        if (![decodedRanges isKindOfClass: [NSArray class]]) {
            [self release];
            return nil;
        }

        for (id item in decodedRanges) {
            if (![item isKindOfClass: [NSTextRange class]]) {
                [self release];
                return nil;
            }
        }
        _textRanges = [normalizedTextRanges(decodedRanges) retain];
    } else {
        _textRanges = [[NSArray alloc] init];
    }

    _affinity = [coder containsValueForKey: @"NSAffinity"]
        ? (NSTextSelectionAffinity) [coder decodeIntegerForKey: @"NSAffinity"]
        : NSTextSelectionAffinityDownstream;
    _granularity = [coder containsValueForKey: @"NSGranularity"]
        ? (NSTextSelectionGranularity) [coder decodeIntegerForKey: @"NSGranularity"]
        : NSTextSelectionGranularityCharacter;
    _transient = [coder decodeBoolForKey: @"NSTransient"];
    _anchorPositionOffset = (CGFloat) [coder decodeDoubleForKey: @"NSAnchorPositionOffset"];
    _logical = [coder containsValueForKey: @"NSLogical"]
        ? [coder decodeBoolForKey: @"NSLogical"]
        : NO;

    if ([coder containsValueForKey: @"NSSecondarySelectionLocation"]) {
        id secLoc = [coder decodeObjectOfClasses: callerClasses forKey: @"NSSecondarySelectionLocation"];
        if (secLoc == nil || ![secLoc conformsToProtocol: @protocol(NSTextLocation)]) {
            [self release];
            return nil;
        }
        _secondarySelectionLocation = [secLoc retain];
    }

    if ([coder containsValueForKey: @"NSTypingAttributes"]) {
        NSDictionary *attrs = [coder decodeObjectOfClasses: typingAttributeAllowedClasses(callerClasses)
                                                     forKey: @"NSTypingAttributes"];
        if (![attrs isKindOfClass: [NSDictionary class]]) {
            [self release];
            return nil;
        }
        _typingAttributes = [attrs copy];
    } else {
        _typingAttributes = [[NSDictionary alloc] init];
    }

    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    if (![coder allowsKeyedCoding])
        return;

    CGFloat anchorPositionOffset;
    BOOL logical;
    id<NSTextLocation> secondarySelectionLocation;
    NSDictionary<NSAttributedStringKey, id> *typingAttributes;
    @synchronized(self) {
        anchorPositionOffset = _anchorPositionOffset;
        logical = _logical;
        secondarySelectionLocation = [[(id) _secondarySelectionLocation retain] autorelease];
        typingAttributes = [[_typingAttributes retain] autorelease];
    }

    [coder encodeObject: _textRanges forKey: @"NSTextRanges"];
    [coder encodeInteger: _affinity forKey: @"NSAffinity"];
    [coder encodeInteger: _granularity forKey: @"NSGranularity"];
    [coder encodeBool: _transient forKey: @"NSTransient"];
    [coder encodeDouble: (double) anchorPositionOffset forKey: @"NSAnchorPositionOffset"];
    [coder encodeBool: logical forKey: @"NSLogical"];
    if (secondarySelectionLocation != nil)
        [coder encodeObject: secondarySelectionLocation forKey: @"NSSecondarySelectionLocation"];
    if ([typingAttributes count] > 0)
        [coder encodeObject: typingAttributes forKey: @"NSTypingAttributes"];
}

- (void) dealloc {
    [_textRanges release];
    [(id) _secondarySelectionLocation release];
    [_typingAttributes release];
    [super dealloc];
}

- (CGFloat) anchorPositionOffset {
    @synchronized(self) {
        return _anchorPositionOffset;
    }
}

- (void) setAnchorPositionOffset: (CGFloat) offset {
    @synchronized(self) {
        _anchorPositionOffset = offset;
    }
}

- (BOOL) isLogical {
    @synchronized(self) {
        return _logical;
    }
}

- (void) setLogical: (BOOL) logical {
    @synchronized(self) {
        _logical = logical;
    }
}

- (id<NSTextLocation>) secondarySelectionLocation {
    @synchronized(self) {
        return [[(id) _secondarySelectionLocation retain] autorelease];
    }
}

- (void) setSecondarySelectionLocation: (id<NSTextLocation>) secondarySelectionLocation {
    @synchronized(self) {
        if (_secondarySelectionLocation != secondarySelectionLocation) {
            [(id) secondarySelectionLocation retain];
            [(id) _secondarySelectionLocation release];
            _secondarySelectionLocation = secondarySelectionLocation;
        }
        if (secondarySelectionLocation != nil)
            _logical = NO;
    }
}

- (NSDictionary<NSAttributedStringKey, id> *) typingAttributes {
    @synchronized(self) {
        return [[_typingAttributes retain] autorelease];
    }
}

- (void) setTypingAttributes: (NSDictionary<NSAttributedStringKey, id> *) typingAttributes {
    @synchronized(self) {
        if (_typingAttributes == typingAttributes)
            return;
        NSDictionary<NSAttributedStringKey, id> *copy = typingAttributes != nil
            ? [typingAttributes copy]
            : [[NSDictionary alloc] init];
        [_typingAttributes release];
        _typingAttributes = copy;
    }
}

- (NSTextSelection *) textSelectionWithTextRanges: (NSArray<NSTextRange *> *) textRanges {
    BOOL transient;
    CGFloat anchorPositionOffset;
    BOOL logical;
    id<NSTextLocation> secondarySelectionLocation;
    NSDictionary<NSAttributedStringKey, id> *typingAttributes;
    @synchronized(self) {
        transient = _transient;
        anchorPositionOffset = _anchorPositionOffset;
        logical = _logical;
        secondarySelectionLocation = [(id) _secondarySelectionLocation retain];
        typingAttributes = [_typingAttributes copy];
    }

    NSTextSelection *copy = [[[self class] alloc] initWithRanges: textRanges
                                                          affinity: _affinity
                                                       granularity: _granularity];
    if (copy == nil) {
        [(id) secondarySelectionLocation release];
        [typingAttributes release];
        return nil;
    }

    copy->_transient = transient;
    copy->_anchorPositionOffset = anchorPositionOffset;
    copy->_logical = logical;
    copy->_secondarySelectionLocation = secondarySelectionLocation;
    [copy->_typingAttributes release];
    copy->_typingAttributes = typingAttributes;
    return [copy autorelease];
}

// NSTextSelectionNavigation marks the selections of a drag in progress.
- (void) _darlingSetTransient: (BOOL) transient {
    _transient = transient;
}

@end
