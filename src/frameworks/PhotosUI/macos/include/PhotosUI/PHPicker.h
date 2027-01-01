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

#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

@class PHPhotoLibrary, PHPickerViewController;

typedef NS_ENUM(NSInteger, PHPickerConfigurationAssetRepresentationMode) {
    PHPickerConfigurationAssetRepresentationModeAutomatic = 0,
    PHPickerConfigurationAssetRepresentationModeCurrent = 1,
    PHPickerConfigurationAssetRepresentationModeCompatible = 2,
} API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT;

typedef NS_ENUM(NSInteger, PHPickerConfigurationSelection) {
    PHPickerConfigurationSelectionDefault = 0,
    PHPickerConfigurationSelectionOrdered = 1,
    PHPickerConfigurationSelectionContinuous API_AVAILABLE(macos(14.0)) = 2,
    PHPickerConfigurationSelectionContinuousAndOrdered API_AVAILABLE(macos(14.0)) = 3,
} API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT;

typedef NS_ENUM(NSInteger, PHPickerMode) {
    PHPickerModeDefault = 0,
    PHPickerModeCompact = 1,
} API_AVAILABLE(macos(14.0)) NS_REFINED_FOR_SWIFT;

typedef NS_OPTIONS(NSUInteger, PHPickerCapabilities) {
    PHPickerCapabilitiesNone = 0,
    PHPickerCapabilitiesSearch = 1 << 0,
    PHPickerCapabilitiesStagingArea = 1 << 1,
    PHPickerCapabilitiesCollectionNavigation = 1 << 2,
    PHPickerCapabilitiesSelectionActions = 1 << 3,
    PHPickerCapabilitiesSensitivityAnalysisIntervention = 1 << 4,
} API_AVAILABLE(macos(14.0));

API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT
@interface PHPickerFilter : NSObject <NSCopying>
@property (class, nonatomic, readonly) PHPickerFilter *imagesFilter;
@property (class, nonatomic, readonly) PHPickerFilter *videosFilter;
@property (class, nonatomic, readonly) PHPickerFilter *livePhotosFilter;
@property (class, nonatomic, readonly) PHPickerFilter *depthEffectPhotosFilter;
@property (class, nonatomic, readonly) PHPickerFilter *burstsFilter;
@property (class, nonatomic, readonly) PHPickerFilter *panoramasFilter;
@property (class, nonatomic, readonly) PHPickerFilter *screenshotsFilter;
@property (class, nonatomic, readonly) PHPickerFilter *screenRecordingsFilter;
@property (class, nonatomic, readonly) PHPickerFilter *cinematicVideosFilter;
@property (class, nonatomic, readonly) PHPickerFilter *slomoVideosFilter;
@property (class, nonatomic, readonly) PHPickerFilter *timelapseVideosFilter;
+ (PHPickerFilter *)anyFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters;
+ (PHPickerFilter *)allFilterMatchingSubfilters:(NSArray<PHPickerFilter *> *)subfilters;
+ (PHPickerFilter *)notFilterOfSubfilter:(PHPickerFilter *)subfilter;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT
@interface PHPickerConfiguration : NSObject <NSCopying>
@property (nonatomic) PHPickerConfigurationAssetRepresentationMode preferredAssetRepresentationMode;
@property (nonatomic) PHPickerConfigurationSelection selection;
@property (nonatomic) NSInteger selectionLimit;
@property (nonatomic, copy, nullable) PHPickerFilter *filter;
@property (nonatomic, copy) NSArray<NSString *> *preselectedAssetIdentifiers;
@property (nonatomic) PHPickerMode mode API_AVAILABLE(macos(14.0));
@property (nonatomic) NSDirectionalRectEdge edgesWithoutContentMargins API_AVAILABLE(macos(14.0));
@property (nonatomic) PHPickerCapabilities disabledCapabilities API_AVAILABLE(macos(14.0));
- (instancetype)initWithPhotoLibrary:(PHPhotoLibrary *)photoLibrary;
- (instancetype)init;
@end

API_AVAILABLE(macos(14.0)) NS_REFINED_FOR_SWIFT
@interface PHPickerUpdateConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic) NSInteger selectionLimit;
@property (nonatomic) NSDirectionalRectEdge edgesWithoutContentMargins;
@end

API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT
@interface PHPickerResult : NSObject
@property (nonatomic, readonly) NSItemProvider *itemProvider;
@property (nonatomic, readonly, nullable) NSString *assetIdentifier;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(13.0)) NS_REFINED_FOR_SWIFT
@protocol PHPickerViewControllerDelegate <NSObject>
- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results;
@end

API_AVAILABLE(macos(13.0))
@interface PHPickerViewController : NSViewController
@property (nonatomic, copy, readonly) PHPickerConfiguration *configuration NS_REFINED_FOR_SWIFT;
@property (nonatomic, weak, nullable) id<PHPickerViewControllerDelegate> delegate NS_REFINED_FOR_SWIFT;
- (instancetype)initWithConfiguration:(PHPickerConfiguration *)configuration NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
- (void)updatePickerUsingConfiguration:(PHPickerUpdateConfiguration *)configuration API_AVAILABLE(macos(14.0)) NS_REFINED_FOR_SWIFT;
- (void)deselectAssetsWithIdentifiers:(NSArray<NSString *> *)identifiers;
- (void)moveAssetWithIdentifier:(NSString *)identifier afterAssetWithIdentifier:(nullable NSString *)afterIdentifier;
- (void)scrollToInitialPosition API_AVAILABLE(macos(14.0));
- (void)zoomIn API_AVAILABLE(macos(14.0));
- (void)zoomOut API_AVAILABLE(macos(14.0));
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil NS_UNAVAILABLE;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END
