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

#import <Foundation/Foundation.h>
#import <CoreMedia/CMTimeRange.h>

NS_ASSUME_NONNULL_BEGIN

// Downloads of streams for later. Darling cannot make one yet: a download that is started fails.

@class AVAggregateAssetDownloadTask, AVAssetDownloadContentConfiguration, AVAssetDownloadTask, AVAssetDownloadURLSession, AVAssetVariant;
@class AVAssetVariantQualifier, AVMediaSelection, AVURLAsset;

API_AVAILABLE(macos(10.15))
@interface AVAssetDownloadTask : NSURLSessionTask {
    AVAssetDownloadURLSession *_session;
    AVURLAsset *_asset;
    NSDictionary *_options;
    NSUInteger _identifier;
    NSURLSessionTaskState _state;
    NSError *_error;
    NSString *_description;
    float _priority;
    id <NSURLSessionTaskDelegate> _delegate;
}
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) AVURLAsset *URLAsset;
@property (nonatomic, readonly, nullable) NSDictionary<NSString *, id> *options;
@property (nonatomic, readonly, nullable) NSArray<NSValue *> *loadedTimeRanges;
@end

API_AVAILABLE(macos(12.0))
@interface AVAssetDownloadConfiguration : NSObject {
    AVURLAsset *_asset;
    NSData *_artworkData;
    AVAssetDownloadContentConfiguration *_primaryContentConfiguration;
    NSArray *_auxiliaryContentConfigurations;
    BOOL _optimizesAuxiliaryContentConfigurations;
    BOOL _downloadsInterstitialAssets;
}
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)downloadConfigurationWithAsset:(AVURLAsset *)asset title:(NSString *)title;
@property (nonatomic, copy, nullable) NSData *artworkData;
@property (nonatomic, readonly) AVAssetDownloadContentConfiguration *primaryContentConfiguration;
@property (nonatomic, copy) NSArray<AVAssetDownloadContentConfiguration *> *auxiliaryContentConfigurations;
@property (nonatomic) BOOL optimizesAuxiliaryContentConfigurations;
@property (nonatomic) BOOL downloadsInterstitialAssets;
@end

API_AVAILABLE(macos(12.0))
@interface AVAssetDownloadContentConfiguration : NSObject <NSCopying> {
    NSArray *_variantQualifiers;
    NSArray *_mediaSelections;
}
@property (nonatomic, copy) NSArray<AVAssetVariantQualifier *> *variantQualifiers;
@property (nonatomic, copy) NSArray<AVMediaSelection *> *mediaSelections;
@end

@protocol AVAssetDownloadDelegate <NSURLSessionTaskDelegate>
@optional
- (void)URLSession:(NSURLSession *)session assetDownloadTask:(AVAssetDownloadTask *)assetDownloadTask willDownloadToURL:(NSURL *)location;
- (void)URLSession:(NSURLSession *)session assetDownloadTask:(AVAssetDownloadTask *)assetDownloadTask didFinishDownloadingToURL:(NSURL *)location;
- (void)URLSession:(NSURLSession *)session assetDownloadTask:(AVAssetDownloadTask *)assetDownloadTask didLoadTimeRange:(CMTimeRange)timeRange totalTimeRangesLoaded:(NSArray<NSValue *> *)loadedTimeRanges timeRangeExpectedToLoad:(CMTimeRange)timeRangeExpectedToLoad;
- (void)URLSession:(NSURLSession *)session assetDownloadTask:(AVAssetDownloadTask *)assetDownloadTask didResolveMediaSelection:(AVMediaSelection *)resolvedMediaSelection;
- (void)URLSession:(NSURLSession *)session assetDownloadTask:(AVAssetDownloadTask *)assetDownloadTask willDownloadVariants:(NSArray<AVAssetVariant *> *)variants;
- (void)URLSession:(NSURLSession *)session aggregateAssetDownloadTask:(AVAggregateAssetDownloadTask *)aggregateAssetDownloadTask willDownloadToURL:(NSURL *)location;
- (void)URLSession:(NSURLSession *)session aggregateAssetDownloadTask:(AVAggregateAssetDownloadTask *)aggregateAssetDownloadTask didCompleteForMediaSelection:(AVMediaSelection *)mediaSelection;
- (void)URLSession:(NSURLSession *)session aggregateAssetDownloadTask:(AVAggregateAssetDownloadTask *)aggregateAssetDownloadTask didLoadTimeRange:(CMTimeRange)timeRange totalTimeRangesLoaded:(NSArray<NSValue *> *)loadedTimeRanges timeRangeExpectedToLoad:(CMTimeRange)timeRangeExpectedToLoad forMediaSelection:(AVMediaSelection *)mediaSelection;
@end

// The tasks of other kinds that a session can make raise an exception here.
API_AVAILABLE(macos(10.15))
@interface AVAssetDownloadURLSession : NSURLSession {
    NSURLSessionConfiguration *_configuration;
    id <NSURLSessionDelegate> _delegate;
    NSOperationQueue *_delegateQueue;
    NSString *_sessionDescription;
    NSMutableArray *_tasks;
    NSUInteger _lastIdentifier;
    BOOL _invalid;
}
+ (AVAssetDownloadURLSession *)sessionWithConfiguration:(NSURLSessionConfiguration *)configuration assetDownloadDelegate:(nullable id <AVAssetDownloadDelegate>)delegate delegateQueue:(nullable NSOperationQueue *)delegateQueue;
- (nullable AVAssetDownloadTask *)assetDownloadTaskWithURLAsset:(AVURLAsset *)URLAsset assetTitle:(NSString *)title assetArtworkData:(nullable NSData *)artworkData options:(nullable NSDictionary<NSString *, id> *)options;
- (AVAssetDownloadTask *)assetDownloadTaskWithConfiguration:(AVAssetDownloadConfiguration *)downloadConfiguration;
- (nullable AVAggregateAssetDownloadTask *)aggregateAssetDownloadTaskWithURLAsset:(AVURLAsset *)URLAsset mediaSelections:(NSArray<AVMediaSelection *> *)mediaSelections assetTitle:(NSString *)title assetArtworkData:(nullable NSData *)artworkData options:(nullable NSDictionary<NSString *, id> *)options;
@end

NS_ASSUME_NONNULL_END
