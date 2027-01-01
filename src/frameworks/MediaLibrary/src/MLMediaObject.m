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

#import <MediaLibrary/MLMediaObject.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/medialibrary_constants.m
NSString * const MLMediaObjectAlbumKey = @"Album";
NSString * const MLMediaObjectArtistKey = @"Artist";
NSString * const MLMediaObjectBitRateKey = @"Bit Rate";
NSString * const MLMediaObjectChannelCountKey = @"channel count";
NSString * const MLMediaObjectCommentsKey = @"Comment";
NSString * const MLMediaObjectDurationKey = @"Duration";
NSString * const MLMediaObjectGenreKey = @"Genre";
NSString * const MLMediaObjectKeywordsKey = @"ILMediaObjectKeywordsAttribute";
NSString * const MLMediaObjectKindKey = @"Kind";
NSString * const MLMediaObjectProtectedKey = @"Protected";
NSString * const MLMediaObjectResolutionStringKey = @"resolutionString";
NSString * const MLMediaObjectSampleRateKey = @"Sample Rate";
NSString * const MLMediaObjectTrackNumberKey = @"Track Number";

@implementation MLMediaObject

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
