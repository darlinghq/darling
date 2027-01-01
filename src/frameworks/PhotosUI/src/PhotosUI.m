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

#import <PhotosUI/PhotosUI.h>

// The picker has no photo library browser of its own yet: presenting it finishes at once with no results, the
// documented outcome of a picker the user cancelled. A live photo view does not animate.

@interface PHPickerFilter ()
@property (nonatomic, copy) NSString *kind;
@property (nonatomic, copy) NSArray<PHPickerFilter *> *subfilters;
- (instancetype)initPrivate;
@end

@implementation PHPickerFilter

+ (PHPickerFilter *)filterWithKind:(NSString *)kind subfilters:(NSArray<PHPickerFilter *> *)subfilters
{
	PHPickerFilter *filter = [[self alloc] initPrivate];
	filter.kind = kind;
	filter.subfilters = subfilters ?: @[];
	return filter;
}

- (instancetype)initPrivate
{
	return [super init];
}

+ (PHPickerFilter *)imagesFilter { return [self filterWithKind: @"images" subfilters: nil]; }
+ (PHPickerFilter *)videosFilter { return [self filterWithKind: @"videos" subfilters: nil]; }
+ (PHPickerFilter *)livePhotosFilter { return [self filterWithKind: @"livePhotos" subfilters: nil]; }
+ (PHPickerFilter *)anyFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters { return [self filterWithKind: @"any" subfilters: subfilters]; }
+ (PHPickerFilter *)allFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters { return [self filterWithKind: @"all" subfilters: subfilters]; }
+ (PHPickerFilter *)notFilterOfSubfilter:(PHPickerFilter *)subfilter { return [self filterWithKind: @"not" subfilters: @[subfilter]]; }

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [PHPickerFilter class]])
		return NO;
	PHPickerFilter *other = object;
	return [other.kind isEqualToString: _kind] && [other.subfilters isEqualToArray: _subfilters];
}

- (NSUInteger)hash
{
	return [_kind hash] ^ [_subfilters hash];
}

@end

@implementation PHPickerConfiguration

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	// The documented default: a single selection.
	_selectionLimit = 1;
	_preselectedAssetIdentifiers = @[];
	return self;
}

- (instancetype)initWithPhotoLibrary:(PHPhotoLibrary *)photoLibrary
{
	return [self init];
}

- (id)copyWithZone:(NSZone *)zone
{
	PHPickerConfiguration *copy = [[PHPickerConfiguration allocWithZone: zone] init];
	copy.preferredAssetRepresentationMode = _preferredAssetRepresentationMode;
	copy.selection = _selection;
	copy.selectionLimit = _selectionLimit;
	copy.filter = _filter;
	copy.preselectedAssetIdentifiers = _preselectedAssetIdentifiers;
	copy.mode = _mode;
	copy.edgesWithoutContentMargins = _edgesWithoutContentMargins;
	copy.disabledCapabilities = _disabledCapabilities;
	return copy;
}

@end

@implementation PHPickerUpdateConfiguration

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_selectionLimit = 1;
	_edgesWithoutContentMargins = NSDirectionalRectEdgeAll;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super init]))
		return nil;
	_selectionLimit = [coder decodeIntegerForKey: @"selectionLimit"];
	_edgesWithoutContentMargins = (NSDirectionalRectEdge)[coder decodeIntegerForKey: @"edgesWithoutContentMargins"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger: _selectionLimit forKey: @"selectionLimit"];
	[coder encodeInteger: (NSInteger)_edgesWithoutContentMargins forKey: @"edgesWithoutContentMargins"];
}

- (id)copyWithZone:(NSZone *)zone
{
	PHPickerUpdateConfiguration *copy = [[PHPickerUpdateConfiguration allocWithZone: zone] init];
	copy.selectionLimit = _selectionLimit;
	copy.edgesWithoutContentMargins = _edgesWithoutContentMargins;
	return copy;
}

@end

@implementation PHPickerResult

- (instancetype)_initWithItemProvider:(NSItemProvider *)itemProvider assetIdentifier:(NSString *)assetIdentifier
{
	if (!(self = [super init]))
		return nil;
	_itemProvider = itemProvider;
	_assetIdentifier = [assetIdentifier copy];
	return self;
}

@end

@implementation PHPickerViewController

- (instancetype)initWithConfiguration:(PHPickerConfiguration *)configuration
{
	if (!(self = [super initWithNibName: nil bundle: nil]))
		return nil;
	_configuration = [configuration copy];
	return self;
}

- (void)updatePickerUsingConfiguration:(PHPickerUpdateConfiguration *)configuration
{
	NSParameterAssert(configuration != nil);
	NSParameterAssert(configuration.selectionLimit >= 0);
}

- (void)viewDidAppear:(BOOL)animated
{
	[super viewDidAppear: animated];
	dispatch_async(dispatch_get_main_queue(), ^{
		[self.delegate picker: self didFinishPicking: @[]];
	});
}

@end

@implementation PHLivePhotoView

- (void)startPlaybackWithStyle:(PHLivePhotoViewPlaybackStyle)playbackStyle
{
}

- (void)stopPlayback
{
}

@end
