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

#import <MediaLibrary/MLMediaSource.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/medialibrary_constants.m
NSString * const MLMediaSourceApertureIdentifier = @"com.apple.Aperture";
NSString * const MLMediaSourceAppDefinedFoldersIdentifier = @"com.apple.iLifeMediaBrowser.AppDefFolder";
NSString * const MLMediaSourceCustomFoldersIdentifier = @"com.apple.iLifeMediaBrowser.FolderManager";
NSString * const MLMediaSourceFinalCutIdentifier = @"com.apple.FinalCut";
NSString * const MLMediaSourceGarageBandIdentifier = @"com.apple.GarageBand";
NSString * const MLMediaSourceLogicIdentifier = @"com.apple.Logic";
NSString * const MLMediaSourceMoviesFolderIdentifier = @"com.apple.iLifeMediaBrowser.MoviesFolder";
NSString * const MLMediaSourcePhotoBoothIdentifier = @"com.apple.PhotoBooth";
NSString * const MLMediaSourcePhotosIdentifier = @"com.apple.Photos";
NSString * const MLMediaSourceiMovieIdentifier = @"com.apple.iMovie";
NSString * const MLMediaSourceiPhotoIdentifier = @"com.apple.iPhoto";
NSString * const MLMediaSourceiTunesIdentifier = @"com.apple.iTunes";

@implementation MLMediaSource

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
