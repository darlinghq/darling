/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <CoreUI/CUINamedColor.h>
#import <darling-stub-forwarding.h>

@implementation CUINamedColor

@synthesize cgColor = _cgColor;
@synthesize systemColorName = _systemColorName;
@synthesize substituteWithSystemColor = _substituteWithSystemColor;
@synthesize appearance = _appearance;

- (instancetype)initWithName:(NSString *)name
                     cgColor:(CGColorRef)cgColor
             systemColorName:(NSString *)systemColorName
   substituteWithSystemColor:(BOOL)substituteWithSystemColor
                  appearance:(NSString *)appearance
{
    self = [super initWithName:name];
    if (self != nil) {
        if (cgColor != NULL) {
            _cgColor = CGColorRetain(cgColor);
        }
        _systemColorName = [systemColorName copy];
        _substituteWithSystemColor = substituteWithSystemColor ? YES : NO;
        _appearance = [(appearance ?: @"NSAppearanceNameSystem") copy];
    }
    return self;
}

- (void)dealloc
{
    if (_cgColor != NULL) {
        CGColorRelease(_cgColor);
        _cgColor = NULL;
    }
    [_systemColorName release];
    _systemColorName = nil;
    [_appearance release];
    _appearance = nil;
    [super dealloc];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
