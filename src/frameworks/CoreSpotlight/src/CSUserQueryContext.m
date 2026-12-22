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

#import <CoreSpotlight/CSUserQueryContext.h>

@implementation CSUserQueryContext

@synthesize maxResultCount = _maxResultCount;
@synthesize maxSuggestionCount = _maxSuggestionCount;
@synthesize maxRankedResultCount = _maxRankedResultCount;
@synthesize enableRankedResults = _enableRankedResults;
@synthesize disableSemanticSearch = _disableSemanticSearch;

+ (BOOL)supportsSecureCoding { return YES; }

// GUESS: the page speaks of the current object without saying which; each call returns a new one.
+ (CSUserQueryContext *)userQueryContext
{
    return [[[self alloc] init] autorelease];
}

+ (CSUserQueryContext *)userQueryContextWithCurrentSuggestion:(CSSuggestion *)currentSuggestion
{
    CSUserQueryContext *context = [[[self alloc] init] autorelease];
    context->_internal = [currentSuggestion copy];
    return context;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _enableRankedResults = YES;
        // macOS SDK, CoreSpotlight/CSUserQuery.h: this one starts at 100, the other counts at 0.
        _maxRankedResultCount = 100;
    }
    return self;
}

- (void)dealloc
{
    [_internal release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    CSUserQueryContext *copy = [super copyWithZone:zone];
    copy->_maxResultCount = _maxResultCount;
    copy->_maxSuggestionCount = _maxSuggestionCount;
    copy->_maxRankedResultCount = _maxRankedResultCount;
    copy->_enableRankedResults = _enableRankedResults;
    copy->_disableSemanticSearch = _disableSemanticSearch;
    copy->_internal = [_internal copyWithZone:zone];
    return copy;
}

// GUESS: the archive keys are not documented.
- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [super encodeWithCoder:coder];
    [coder encodeInteger:_maxResultCount forKey:@"maxResultCount"];
    [coder encodeInteger:_maxSuggestionCount forKey:@"maxSuggestionCount"];
    [coder encodeInteger:_maxRankedResultCount forKey:@"maxRankedResultCount"];
    [coder encodeBool:_enableRankedResults forKey:@"enableRankedResults"];
    [coder encodeBool:_disableSemanticSearch forKey:@"disableSemanticSearch"];
    [coder encodeObject:_internal forKey:@"currentSuggestion"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if (!(self = [super initWithCoder:coder])) {
        return nil;
    }
    CSSuggestion *suggestion = [coder decodeObjectOfClass:[CSSuggestion class] forKey:@"currentSuggestion"];
    _maxResultCount = [coder decodeIntegerForKey:@"maxResultCount"];
    _maxSuggestionCount = [coder decodeIntegerForKey:@"maxSuggestionCount"];
    _maxRankedResultCount = [coder containsValueForKey:@"maxRankedResultCount"]
        ? [coder decodeIntegerForKey:@"maxRankedResultCount"] : 100;
    _enableRankedResults = ![coder containsValueForKey:@"enableRankedResults"] ||
                           [coder decodeBoolForKey:@"enableRankedResults"];
    _disableSemanticSearch = [coder decodeBoolForKey:@"disableSemanticSearch"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) ||
        (suggestion != nil && ![suggestion isKindOfClass:[CSSuggestion class]])) {
        [self release];
        return nil;
    }
    _internal = [suggestion copy];
    return self;
}

@end
