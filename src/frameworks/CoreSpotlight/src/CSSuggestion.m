/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <CoreSpotlight/CSSuggestion.h>

@implementation CSSuggestion

@synthesize localizedAttributedSuggestion = _localizedAttributedSuggestion;

+ (BOOL)supportsSecureCoding { return YES; }

// GUESS from the name: Mail sends this in a Darling guest and nothing documents the result.
+ (instancetype)emptySuggestion
{
    return [[[self alloc] init] autorelease];
}

// GUESS: nothing documents an initializer; this is an empty suggestion of no kind.
- (instancetype)init
{
    if ((self = [super init])) {
        _localizedAttributedSuggestion = [[NSAttributedString alloc] initWithString:@""];
        _suggestionKind = CSSuggestionKindNone;
    }
    return self;
}

- (void)dealloc
{
    [_localizedAttributedSuggestion release];
    [super dealloc];
}

- (CSSuggestionKind)suggestionKind
{
    return (CSSuggestionKind)_suggestionKind;
}

// Immutable, so a copy is the same object.
- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

// CSSuggestionKindCustom is documented to sort custom suggestions together.
// GUESS: they come first, and the text orders each group.
- (NSComparisonResult)compare:(CSSuggestion *)other
{
    BOOL custom = _suggestionKind == CSSuggestionKindCustom;
    if (custom != ([other suggestionKind] == CSSuggestionKindCustom)) {
        return custom ? NSOrderedAscending : NSOrderedDescending;
    }
    return [[_localizedAttributedSuggestion string] compare:[[other localizedAttributedSuggestion] string]];
}

// GUESS: Darling ranks no suggestions, so none is ahead of another.
- (NSComparisonResult)compareByRank:(CSSuggestion *)other
{
    return NSOrderedSame;
}

// GUESS: the archive keys are not documented. Only the plain text is kept, not its attributes.
- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [coder encodeObject:[_localizedAttributedSuggestion string] forKey:@"suggestion"];
    [coder encodeInteger:_suggestionKind forKey:@"suggestionKind"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSString *text = [coder decodeObjectOfClass:[NSString class] forKey:@"suggestion"];
    NSInteger kind = [coder decodeIntegerForKey:@"suggestionKind"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) ||
        ![text isKindOfClass:[NSString class]] ||
        (kind != CSSuggestionKindNone && kind != CSSuggestionKindCustom && kind != CSSuggestionKindDefault)) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _localizedAttributedSuggestion = [[NSAttributedString alloc] initWithString:text];
        _suggestionKind = kind;
    }
    return self;
}

@end
