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

// Observed on macOS via black-box runtime probe p-quicklookui (09h):
// QLWarpingWindowEffect -> QLAnimationWindowEffect -> QLWindowEffect -> NSObject
// in /System/Library/Frameworks/QuickLookUI.framework/Versions/A/QuickLookUI,
// with NSSecureCoding=0 and NSCopying=0. None of these are public API.
#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

@interface QLWindowEffect : NSObject
@end

@implementation QLWindowEffect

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

@interface QLAnimationWindowEffect : QLWindowEffect
@end

@implementation QLAnimationWindowEffect
@end

@interface QLWarpingWindowEffect : QLAnimationWindowEffect
@end

@implementation QLWarpingWindowEffect
@end
