/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef WATCHLISTKIT_H
#define WATCHLISTKIT_H

#import <Foundation/Foundation.h>

#ifndef WATCHLISTKIT_EXPORT
#define WATCHLISTKIT_EXPORT __attribute__((visibility("default")))
#endif

WATCHLISTKIT_EXPORT extern NSString * const TVASTVAppGroupSharedContainer;

WATCHLISTKIT_EXPORT @interface WLKAMSMediaProxy : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAccountMonitor : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAdamIDToCanonicalIDResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppInstaller : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppLibrary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppProxy : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppSettings : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppSettingsFacade : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKArtworkVariant : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKArtworkVariantListing : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBackgroundUpdateController : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBadgingUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentMetadata : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentRequestResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBrowseItem : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCache : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesSiriResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannel : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelDetails : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelsResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKComingSoonInfo : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConfigurationManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConfigurationRequest : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConsentServiceReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContentRating : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinuationMetadataBase : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingCollection : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDebouncingQueue : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDecoratedPlaybackSummary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDictionaryResponseProcessor : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKEvent : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKExternalMediaContentManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFavorite : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFeature : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFeatureEnablement : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFederatedAnalyticsReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFederatedPunchout : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKGenre : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLaunchConfiguration : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLocale : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLocationManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLookupBasedInstallable : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMescal : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClip : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClipAsset : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClipPreviewArtwork : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestReauthCoordinator : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNotificationCenter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOfferListing : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOfferManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOnboarding : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityMetadata : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayEvent : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayable : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayableUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlaybackReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlaybackSummary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlayCache : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlayManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlaySettings : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKRequest : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAddToUpNextRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKAsyncOperation : NSOperation @end
WATCHLISTKIT_EXPORT @interface WLKBasicEpisodeMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicMovieMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicSeasonMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicShowMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicSportingEventMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKContinuationMetadata : WLKContinuationMetadataBase @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKDeltaContinuationMetadata : WLKContinuationMetadataBase @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKPlayHistoryRemoveRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestOperation : WLKAsyncOperation @end
WATCHLISTKIT_EXPORT @interface WLKUTSNetworkRequestOperation : WLKNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKAdamIDToCanonicalIDRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesSiriRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKChannelLookupOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKChannelsRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesModificationRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKMarkAsWatchedRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateEBSOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateLiveOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateVODOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayHistoryRemoveRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerRequestOperation : WLKCanonicalPlayablesRequestOperation @end

#endif
