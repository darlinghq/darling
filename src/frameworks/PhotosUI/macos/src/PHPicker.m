/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import "PHPickerInternal.h"

@implementation PHPickerFilter {
    NSString *_kind;
    NSArray<PHPickerFilter *> *_subfilters;
}

- (instancetype)initWithKind:(NSString *)kind subfilters:(NSArray<PHPickerFilter *> *)subfilters
{
    if ((self = [super init])) {
        _kind = [kind copy];
        _subfilters = [subfilters copy];
    }
    return self;
}

+ (PHPickerFilter *)filterWithKind:(NSString *)kind subfilters:(NSArray<PHPickerFilter *> *)subfilters
{
    return [[PHPickerFilter alloc] initWithKind:kind subfilters:subfilters];
}

+ (PHPickerFilter *)imagesFilter { return [self filterWithKind:@"images" subfilters:@[]]; }
+ (PHPickerFilter *)videosFilter { return [self filterWithKind:@"videos" subfilters:@[]]; }
+ (PHPickerFilter *)livePhotosFilter { return [self filterWithKind:@"livePhotos" subfilters:@[]]; }
+ (PHPickerFilter *)depthEffectPhotosFilter { return [self filterWithKind:@"depthEffectPhotos" subfilters:@[]]; }
+ (PHPickerFilter *)burstsFilter { return [self filterWithKind:@"bursts" subfilters:@[]]; }
+ (PHPickerFilter *)panoramasFilter { return [self filterWithKind:@"panoramas" subfilters:@[]]; }
+ (PHPickerFilter *)screenshotsFilter { return [self filterWithKind:@"screenshots" subfilters:@[]]; }
+ (PHPickerFilter *)screenRecordingsFilter { return [self filterWithKind:@"screenRecordings" subfilters:@[]]; }
+ (PHPickerFilter *)cinematicVideosFilter { return [self filterWithKind:@"cinematicVideos" subfilters:@[]]; }
+ (PHPickerFilter *)slomoVideosFilter { return [self filterWithKind:@"slomoVideos" subfilters:@[]]; }
+ (PHPickerFilter *)timelapseVideosFilter { return [self filterWithKind:@"timelapseVideos" subfilters:@[]]; }

// QUIRK: an empty list ends the program. Undocumented; black-box observation on macOS 26.7.3 (tier 2), test photosui_picker.m.
+ (PHPickerFilter *)anyFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters
{
    NSParameterAssert(subfilters.count > 0);
    return [self filterWithKind:@"any" subfilters:subfilters];
}

+ (PHPickerFilter *)allFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters
{
    NSParameterAssert(subfilters.count > 0);
    return [self filterWithKind:@"all" subfilters:subfilters];
}

+ (PHPickerFilter *)notFilterOfSubfilter:(PHPickerFilter *)subfilter
{
    return [self filterWithKind:@"not" subfilters:@[subfilter]];
}

- (id)copyWithZone:(NSZone *)zone
{
    return self;
}

// A file does not tell the finer kinds (a panorama, a screenshot): those match nothing.
- (BOOL)_matchesImage:(BOOL)image video:(BOOL)video
{
    if ([_kind isEqual:@"images"])
        return image;
    if ([_kind isEqual:@"videos"])
        return video;
    if ([_kind isEqual:@"not"])
        return ![_subfilters[0] _matchesImage:image video:video];
    BOOL all = [_kind isEqual:@"all"];
    for (PHPickerFilter *filter in _subfilters) {
        if ([filter _matchesImage:image video:video] != all)
            return !all;
    }
    return all;
}

- (BOOL)isEqual:(id)object
{
    if (![object isKindOfClass:PHPickerFilter.class])
        return NO;
    PHPickerFilter *other = object;
    return [other->_kind isEqual:_kind] && [other->_subfilters isEqual:_subfilters];
}

- (NSUInteger)hash
{
    return _kind.hash ^ _subfilters.hash;
}

@end

@implementation PHPickerConfiguration {
    BOOL _hasPhotoLibrary;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _selectionLimit = 1;
        _preselectedAssetIdentifiers = @[];
    }
    return self;
}

- (instancetype)initWithPhotoLibrary:(PHPhotoLibrary *)photoLibrary
{
    if ((self = [self init]))
        _hasPhotoLibrary = YES;
    return self;
}

- (BOOL)_hasPhotoLibrary
{
    return _hasPhotoLibrary;
}

- (id)copyWithZone:(NSZone *)zone
{
    PHPickerConfiguration *copy = [[PHPickerConfiguration allocWithZone:zone] init];
    copy->_preferredAssetRepresentationMode = _preferredAssetRepresentationMode;
    copy->_selection = _selection;
    copy->_selectionLimit = _selectionLimit;
    copy->_filter = [_filter copy];
    copy->_preselectedAssetIdentifiers = _preselectedAssetIdentifiers;
    copy->_mode = _mode;
    copy->_edgesWithoutContentMargins = _edgesWithoutContentMargins;
    copy->_disabledCapabilities = _disabledCapabilities;
    copy->_hasPhotoLibrary = _hasPhotoLibrary;
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (![object isKindOfClass:PHPickerConfiguration.class])
        return NO;
    PHPickerConfiguration *other = object;
    return other->_preferredAssetRepresentationMode == _preferredAssetRepresentationMode && other->_selection == _selection
        && other->_selectionLimit == _selectionLimit && (other->_filter == _filter || [other->_filter isEqual:_filter])
        && [other->_preselectedAssetIdentifiers isEqual:_preselectedAssetIdentifiers] && other->_mode == _mode
        && other->_edgesWithoutContentMargins == _edgesWithoutContentMargins
        && other->_disabledCapabilities == _disabledCapabilities && other->_hasPhotoLibrary == _hasPhotoLibrary;
}

- (NSUInteger)hash
{
    return _filter.hash ^ _preselectedAssetIdentifiers.hash ^ (NSUInteger)_selectionLimit ^ ((NSUInteger)_selection << 8);
}

@end

@implementation PHPickerUpdateConfiguration

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
    if ((self = [super init])) {
        // QUIRK: undocumented; black-box observation on macOS 26.7.3 (tier 2), test photosui_picker.m.
        _selectionLimit = 1;
        _edgesWithoutContentMargins = NSDirectionalRectEdgeAll;
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _selectionLimit = [coder decodeIntegerForKey:@"selectionLimit"];
        _edgesWithoutContentMargins = (NSDirectionalRectEdge)[coder decodeIntegerForKey:@"edgesWithoutContentMargins"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_selectionLimit forKey:@"selectionLimit"];
    [coder encodeInteger:(NSInteger)_edgesWithoutContentMargins forKey:@"edgesWithoutContentMargins"];
}

- (id)copyWithZone:(NSZone *)zone
{
    PHPickerUpdateConfiguration *copy = [[PHPickerUpdateConfiguration allocWithZone:zone] init];
    copy->_selectionLimit = _selectionLimit;
    copy->_edgesWithoutContentMargins = _edgesWithoutContentMargins;
    return copy;
}

@end

@implementation PHPickerResult

- (instancetype)_initWithItemProvider:(NSItemProvider *)itemProvider assetIdentifier:(NSString *)assetIdentifier
{
    if ((self = [super init])) {
        _itemProvider = itemProvider;
        _assetIdentifier = [assetIdentifier copy];
    }
    return self;
}

@end
