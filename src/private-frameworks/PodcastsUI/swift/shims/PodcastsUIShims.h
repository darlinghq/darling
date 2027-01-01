/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// The Objective-C and C side of PodcastsUI. Only the names are known: the classes have no members, superclasses and
// signatures are guesses, and enumerations have a case of our own (PROVENANCE.md).
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#define PUI_EXPORT __attribute__((visibility("default")))

// A class of MediaPlayer that one signature mentions; nothing here defines or uses it.
@interface MPModelPodcastEpisode : NSObject
@end

typedef NS_ENUM(NSInteger, MTPodcastSkipDuration) { MTPodcastSkipDurationUnknown };
typedef NS_ENUM(NSInteger, PUIRestrictionsIntent) { PUIRestrictionsIntentUnknown };

PUI_EXPORT @interface IMAVPlayer : NSObject @end
PUI_EXPORT @interface IMExpandingLabel : UILabel @end
PUI_EXPORT @interface IMImageStore : NSObject @end
PUI_EXPORT @interface IMMediaRemoteController : NSObject @end
PUI_EXPORT @interface IMPlayerItem : NSObject @end
PUI_EXPORT @interface IMPlayerManifest : NSObject @end
PUI_EXPORT @interface MTAlertController : NSObject @end
PUI_EXPORT @interface MTImageDownloader : NSObject @end
PUI_EXPORT @interface MTImageStore : NSObject @end
PUI_EXPORT @interface MTNowPlayingIndicatorView : UIView @end
PUI_EXPORT @interface MTUIFocusedTouchGestureRecognizer : UIGestureRecognizer @end
PUI_EXPORT @interface MTURLSessionManager : NSObject @end
PUI_EXPORT @interface PUIApplicationStateMonitor : NSObject @end
PUI_EXPORT @interface PUIAssetDownloaders : NSObject @end
PUI_EXPORT @interface PUIFeedManagerArtworkBridge : NSObject @end
PUI_EXPORT @interface PUIModalSheet : NSObject @end
PUI_EXPORT @interface PUIObjCArtworkProvider : NSObject @end
PUI_EXPORT @interface PUIRestrictionsController : NSObject @end

#define PUI_STRINGS(X) \
	X(IMAVMetadataItemExtendedLanguageTag) \
	X(IMAVPlayerNotificationKey_CurrentPlayheadTime) \
	X(IMAVPlayerNotificationKey_DidSleepAtAssetEnd) \
	X(IMAVPlayerNotificationKey_Error) \
	X(IMAVPlayerNotificationKey_FromMediaRemote) \
	X(IMAVPlayerNotificationKey_NewMediaItem) \
	X(IMAVPlayerNotificationKey_NewPlayheadTime) \
	X(IMAVPlayerNotificationKey_OldMediaItem) \
	X(IMAVPlayerNotificationKey_OldPlayheadTime) \
	X(IMAVPlayerNotificationKey_PlaybackInterrupted) \
	X(IMAVPlayerNotification_ErrorDidOccur) \
	X(IMAVPlayerNotification_FailedToPlayToEndTime) \
	X(IMAVPlayerNotification_MediaItemDidChange) \
	X(IMAVPlayerNotification_MediaItemWillChange) \
	X(IMAVPlayerNotification_PeriodicUpdate) \
	X(IMAVPlayerNotification_PlayerHeadWillChange) \
	X(IMAVPlayerNotification_RateChanged) \
	X(IMAVPlayerNotification_StateDidChange) \
	X(IMMediaItemDidLoadChaptersNotification) \
	X(IMPlayerManifestCurrentItemDidChange) \
	X(IMPlayerManifestDidChange) \
	X(IMPlayerManifestDidLoadAdditionalItems) \
	X(MTImageDownloaderArtworkDidLoadCacheKeys) \
	X(MTImageDownloaderArtworkDidLoadEntityUuids) \
	X(kMTImageDownloaderArtworkDidLoadNotification) \
	X(kPodcastsPlayerID)

#define PUI_DECLARE_STRING(name) PUI_EXPORT extern NSString *const name;
PUI_STRINGS(PUI_DECLARE_STRING)
#undef PUI_DECLARE_STRING

PUI_EXPORT extern const CGFloat kMTCollectionViewInterItemSpacing;
PUI_EXPORT extern const CGFloat kMTCollectionViewInterLineSpacing;
PUI_EXPORT extern const CGFloat kMTCollectionViewVerticalSectionInset;

PUI_EXPORT BOOL isMac(void);
PUI_EXPORT BOOL isPad(void);
PUI_EXPORT BOOL isTV(void);
PUI_EXPORT BOOL isTouch(void);

PUI_EXPORT CGRect CGRectCenterRectInRect(CGRect rect, CGRect bounds);
PUI_EXPORT CGRect IMRectCenteredXInRectScale(CGRect rect, CGRect bounds, CGFloat scale);
PUI_EXPORT CGRect IMRectCenteredYInRectScale(CGRect rect, CGRect bounds, CGFloat scale);
PUI_EXPORT CGFloat IMRoundToPixel(CGFloat value);
