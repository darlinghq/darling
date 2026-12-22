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

#import <MediaLibrary/MLMediaGroup.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/medialibrary_constants.m
NSString * const MLPhotosAlbumTypeIdentifier = @"com.apple.Photos.Album";
NSString * const MLPhotosAlbumsGroupTypeIdentifier = @"com.apple.Photos.AlbumsGroup";
NSString * const MLPhotosAllCollectionsGroupTypeIdentifier = @"com.apple.Photos.AllCollectionsGroup";
NSString * const MLPhotosAllMomentsGroupTypeIdentifier = @"com.apple.Photos.AllMomentsGroup";
NSString * const MLPhotosAllPhotosAlbumTypeIdentifier = @"com.apple.Photos.AllPhotosAlbum";
NSString * const MLPhotosAllYearsGroupTypeIdentifier = @"com.apple.Photos.AllYearsGroup";
NSString * const MLPhotosAnimatedGroupTypeIdentifier = @"com.apple.Photos.AnimatedGroup";
NSString * const MLPhotosBurstGroupTypeIdentifier = @"com.apple.Photos.BurstGroup";
NSString * const MLPhotosCollectionGroupTypeIdentifier = @"com.apple.Photos.CollectionGroup";
NSString * const MLPhotosDepthEffectGroupTypeIdentifier = @"com.apple.Photos.DepthEffectGroup";
NSString * const MLPhotosFacesAlbumTypeIdentifier = @"com.apple.Photos.FacesAlbum";
NSString * const MLPhotosFavoritesGroupTypeIdentifier = @"com.apple.Photos.FavoritesGroup";
NSString * const MLPhotosFolderTypeIdentifier = @"com.apple.Photos.Folder";
NSString * const MLPhotosFrontCameraGroupTypeIdentifier = @"com.apple.Photos.FrontCameraGroup";
NSString * const MLPhotosLastImportGroupTypeIdentifier = @"com.apple.Photos.LastImportGroup";
NSString * const MLPhotosLivePhotosGroupTypeIdentifier = @"com.apple.Photos.LivePhotosGroup";
NSString * const MLPhotosLongExposureGroupTypeIdentifier = @"com.apple.Photos.LongExposureGroup";
NSString * const MLPhotosMomentGroupTypeIdentifier = @"com.apple.Photos.MomentGroup";
NSString * const MLPhotosMyPhotoStreamTypeIdentifier = @"com.apple.Photos.MyPhotoStream";
NSString * const MLPhotosPanoramasGroupTypeIdentifier = @"com.apple.Photos.PanoramasGroup";
NSString * const MLPhotosPublishedAlbumTypeIdentifier = @"com.apple.Photos.PublishedAlbum";
NSString * const MLPhotosRootGroupTypeIdentifier = @"com.apple.Photos.RootGroup";
NSString * const MLPhotosScreenshotGroupTypeIdentifier = @"com.apple.Photos.ScreenshotGroup";
NSString * const MLPhotosSharedGroupTypeIdentifier = @"com.apple.Photos.SharedGroup";
NSString * const MLPhotosSharedPhotoStreamTypeIdentifier = @"com.apple.Photos.SharedPhotoStream";
NSString * const MLPhotosSloMoGroupTypeIdentifier = @"com.apple.Photos.SloMoGroup";
NSString * const MLPhotosSmartAlbumTypeIdentifier = @"com.apple.Photos.SmartAlbum";
NSString * const MLPhotosTimelapseGroupTypeIdentifier = @"com.apple.Photos.TimelapseGroup";
NSString * const MLPhotosVideosGroupTypeIdentifier = @"com.apple.Photos.VideosGroup";
NSString * const MLPhotosYearGroupTypeIdentifier = @"com.apple.Photos.YearGroup";

@implementation MLMediaGroup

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
