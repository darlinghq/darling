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

#ifndef _MEDIAPLAYER_MEDIAPLAYER_H_
#define _MEDIAPLAYER_MEDIAPLAYER_H_

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#import <AVFoundation/AVFoundation.h>
#import <AppKit/NSImage.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIView.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIImage.h>
#endif

#ifndef MP_EXTERN
#define MP_EXTERN FOUNDATION_EXPORT
#endif

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, MPNowPlayingPlaybackState) {
    MPNowPlayingPlaybackStateUnknown = 0,
    MPNowPlayingPlaybackStatePlaying,
    MPNowPlayingPlaybackStatePaused,
    MPNowPlayingPlaybackStateStopped,
    MPNowPlayingPlaybackStateInterrupted
};

typedef NS_ENUM(NSUInteger, MPNowPlayingInfoMediaType) {
    MPNowPlayingInfoMediaTypeNone = 0,
    MPNowPlayingInfoMediaTypeAudio,
    MPNowPlayingInfoMediaTypeVideo
};

typedef NS_ENUM(NSInteger, MPRemoteCommandHandlerStatus) {
    MPRemoteCommandHandlerStatusSuccess = 0,
    MPRemoteCommandHandlerStatusNoSuchContent = 100,
    MPRemoteCommandHandlerStatusNoActionableNowPlayingItem = 110,
    MPRemoteCommandHandlerStatusDeviceNotFound = 120,
    MPRemoteCommandHandlerStatusCommandFailed = 200
};

typedef NS_ENUM(NSInteger, MPShuffleType) {
    MPShuffleTypeOff,
    MPShuffleTypeItems,
    MPShuffleTypeCollections
};

typedef NS_ENUM(NSInteger, MPRepeatType) {
    MPRepeatTypeOff,
    MPRepeatTypeOne,
    MPRepeatTypeAll
};

MP_EXTERN NSString *const MPMediaItemPropertyMediaType;
MP_EXTERN NSString *const MPMediaItemPropertyPersistentID;
MP_EXTERN NSString *const MPMediaLibraryDidChangeNotification;
MP_EXTERN NSString *const MPMusicPlayerControllerPlaybackStateDidChangeNotification;
MP_EXTERN NSString *const MPMediaItemPropertyAlbumArtist;
MP_EXTERN NSString *const MPMediaItemPropertyAlbumTitle;
MP_EXTERN NSString *const MPMediaItemPropertyAlbumTrackCount;
MP_EXTERN NSString *const MPMediaItemPropertyAlbumTrackNumber;
MP_EXTERN NSString *const MPMediaItemPropertyArtist;
MP_EXTERN NSString *const MPMediaItemPropertyArtwork;
MP_EXTERN NSString *const MPMediaItemPropertyComposer;
MP_EXTERN NSString *const MPMediaItemPropertyDiscCount;
MP_EXTERN NSString *const MPMediaItemPropertyDiscNumber;
MP_EXTERN NSString *const MPMediaItemPropertyGenre;
MP_EXTERN NSString *const MPMediaItemPropertyPlaybackDuration;
MP_EXTERN NSString *const MPMediaItemPropertyPlayCount;
MP_EXTERN NSString *const MPMediaItemPropertyRating;
MP_EXTERN NSString *const MPMediaItemPropertyTitle;
MP_EXTERN NSString *const MPMediaItemPropertyAssetURL;
MP_EXTERN NSString *const MPMediaItemPropertyHasProtectedAsset;
MP_EXTERN NSString *const MPMediaItemPropertyIsCloudItem;
MP_EXTERN NSString *const MPMediaItemPropertyIsExplicit;
MP_EXTERN NSString *const MPMediaItemPropertyLyrics;
MP_EXTERN NSString *const MPMediaItemPropertyBookmarkTime;
MP_EXTERN NSString *const MPMediaItemPropertyBeatsPerMinute;
MP_EXTERN NSString *const MPMediaItemPropertySkipCount;
MP_EXTERN NSString *const MPMediaItemPropertyLastPlayedDate;
MP_EXTERN NSString *const MPMediaItemPropertyDateAdded;
MP_EXTERN NSString *const MPMediaItemPropertyPodcastTitle;
MP_EXTERN NSString *const MPMediaItemPropertyAlbumPersistentID;
MP_EXTERN NSString *const MPMediaItemPropertyArtistPersistentID;

MP_EXTERN NSString *const MPNowPlayingInfoPropertyElapsedPlaybackTime;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyCurrentPlaybackDate;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyMediaType;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyPlaybackProgress;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyPlaybackRate;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyDefaultPlaybackRate;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyPlaybackQueueIndex;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyPlaybackQueueCount;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyChapterNumber;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyChapterCount;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyIsLiveStream;
MP_EXTERN NSString *const MPNowPlayingInfoPropertyAssetURL;

@interface MPMediaItemArtwork : NSObject {
#if TARGET_OS_IPHONE
    UIImage *_image;
    CGRect _bounds;
    UIImage *_Nullable (^_requestHandler)(CGSize size);
}
- (instancetype) initWithBoundsSize: (CGSize) boundsSize requestHandler: (UIImage *_Nullable (^)(CGSize size)) requestHandler;
- (instancetype) initWithImage: (UIImage *) image;
- (nullable UIImage *) imageWithSize: (CGSize) size;
@property(readonly) CGRect bounds;
#else
    NSImage *_image;
    NSRect _bounds;
    NSImage *_Nullable (^_requestHandler)(NSSize size);
}
- (instancetype) initWithBoundsSize: (NSSize) boundsSize requestHandler: (NSImage *_Nullable (^)(NSSize size)) requestHandler;
- (instancetype) initWithImage: (NSImage *) image;
- (nullable NSImage *) imageWithSize: (NSSize) size;
@property(readonly) NSRect bounds;
#endif
@end

@interface MPNowPlayingInfoCenter : NSObject {
    NSDictionary<NSString *, id> *_nowPlayingInfo;
    MPNowPlayingPlaybackState _playbackState;
}

+ (MPNowPlayingInfoCenter *) defaultCenter;

@property(copy, nullable) NSDictionary<NSString *, id> *nowPlayingInfo;
@property MPNowPlayingPlaybackState playbackState;

@end

@class MPRemoteCommandEvent;

@interface MPRemoteCommand : NSObject {
    BOOL _enabled;
    NSMutableArray *_targets;
}
@property(getter=isEnabled) BOOL enabled;
- (void) addTarget: (id) target action: (SEL) action;
- (void) removeTarget: (id) target action: (nullable SEL) action;
- (void) removeTarget: (nullable id) target;
- (id) addTargetWithHandler: (MPRemoteCommandHandlerStatus (^)(MPRemoteCommandEvent *event)) handler;
@end

@interface MPSkipIntervalCommand : MPRemoteCommand {
    NSArray<NSNumber *> *_preferredIntervals;
}
@property(copy) NSArray<NSNumber *> *preferredIntervals;
@end

@interface MPFeedbackCommand : MPRemoteCommand {
    BOOL _active;
    NSString *_localizedTitle;
    NSString *_localizedShortTitle;
}
@property(getter=isActive) BOOL active;
@property(copy) NSString *localizedTitle;
@property(copy) NSString *localizedShortTitle;
@end

@interface MPRatingCommand : MPRemoteCommand {
    float _minimumRating;
    float _maximumRating;
}
@property float minimumRating;
@property float maximumRating;
@end

@interface MPChangePlaybackRateCommand : MPRemoteCommand {
    NSArray<NSNumber *> *_supportedPlaybackRates;
}
@property(copy) NSArray<NSNumber *> *supportedPlaybackRates;
@end

@interface MPChangePlaybackPositionCommand : MPRemoteCommand
@end

@interface MPChangeShuffleModeCommand : MPRemoteCommand {
    MPShuffleType _currentShuffleType;
}
@property MPShuffleType currentShuffleType;
@end

@interface MPChangeRepeatModeCommand : MPRemoteCommand {
    MPRepeatType _currentRepeatType;
}
@property MPRepeatType currentRepeatType;
@end

@interface MPRemoteCommandEvent : NSObject {
    MPRemoteCommand *_command;
    NSTimeInterval _timestamp;
}
@property(readonly) MPRemoteCommand *command;
@property(readonly) NSTimeInterval timestamp;
@end

@interface MPChangePlaybackPositionCommandEvent : MPRemoteCommandEvent {
    NSTimeInterval _positionTime;
}
@property(readonly) NSTimeInterval positionTime;
@end

@interface MPChangePlaybackRateCommandEvent : MPRemoteCommandEvent {
    float _playbackRate;
}
@property(readonly) float playbackRate;
@end

MP_EXTERN NSString *const MPNowPlayingInfoPropertyExternalContentIdentifier;

@interface MPSkipIntervalCommandEvent : MPRemoteCommandEvent {
    NSTimeInterval _interval;
}
@property(readonly) NSTimeInterval interval;
@end

@interface MPRatingCommandEvent : MPRemoteCommandEvent {
    float _rating;
}
@property(readonly) float rating;
@end

@interface MPChangeRepeatModeCommandEvent : MPRemoteCommandEvent {
    MPRepeatType _repeatType;
    BOOL _preservesRepeatMode;
}
@property(readonly) MPRepeatType repeatType;
@property(readonly) BOOL preservesRepeatMode;
@end

@interface MPChangeShuffleModeCommandEvent : MPRemoteCommandEvent {
    MPShuffleType _shuffleType;
    BOOL _preservesShuffleMode;
}
@property(readonly) MPShuffleType shuffleType;
@property(readonly) BOOL preservesShuffleMode;
@end

@interface MPRemoteCommandCenter : NSObject {
    MPRemoteCommand *_pauseCommand;
    MPRemoteCommand *_playCommand;
    MPRemoteCommand *_stopCommand;
    MPRemoteCommand *_togglePlayPauseCommand;
    MPRemoteCommand *_enableLanguageOptionCommand;
    MPRemoteCommand *_disableLanguageOptionCommand;
    MPChangePlaybackRateCommand *_changePlaybackRateCommand;
    MPChangeRepeatModeCommand *_changeRepeatModeCommand;
    MPChangeShuffleModeCommand *_changeShuffleModeCommand;
    MPRemoteCommand *_nextTrackCommand;
    MPRemoteCommand *_previousTrackCommand;
    MPSkipIntervalCommand *_skipForwardCommand;
    MPSkipIntervalCommand *_skipBackwardCommand;
    MPRemoteCommand *_seekForwardCommand;
    MPRemoteCommand *_seekBackwardCommand;
    MPChangePlaybackPositionCommand *_changePlaybackPositionCommand;
    MPRatingCommand *_ratingCommand;
    MPFeedbackCommand *_likeCommand;
    MPFeedbackCommand *_dislikeCommand;
    MPFeedbackCommand *_bookmarkCommand;
}

+ (MPRemoteCommandCenter *) sharedCommandCenter;

@property(readonly) MPRemoteCommand *pauseCommand;
@property(readonly) MPRemoteCommand *playCommand;
@property(readonly) MPRemoteCommand *stopCommand;
@property(readonly) MPRemoteCommand *togglePlayPauseCommand;
@property(readonly) MPRemoteCommand *enableLanguageOptionCommand;
@property(readonly) MPRemoteCommand *disableLanguageOptionCommand;
@property(readonly) MPChangePlaybackRateCommand *changePlaybackRateCommand;
@property(readonly) MPChangeRepeatModeCommand *changeRepeatModeCommand;
@property(readonly) MPChangeShuffleModeCommand *changeShuffleModeCommand;
@property(readonly) MPRemoteCommand *nextTrackCommand;
@property(readonly) MPRemoteCommand *previousTrackCommand;
@property(readonly) MPSkipIntervalCommand *skipForwardCommand;
@property(readonly) MPSkipIntervalCommand *skipBackwardCommand;
@property(readonly) MPRemoteCommand *seekForwardCommand;
@property(readonly) MPRemoteCommand *seekBackwardCommand;
@property(readonly) MPChangePlaybackPositionCommand *changePlaybackPositionCommand;
@property(readonly) MPRatingCommand *ratingCommand;
@property(readonly) MPFeedbackCommand *likeCommand;
@property(readonly) MPFeedbackCommand *dislikeCommand;
@property(readonly) MPFeedbackCommand *bookmarkCommand;

@end

// The media library and the music player. Darling has neither: the library may not be used, and no player has a queue.

MP_EXTERN NSString *const MPErrorDomain;

typedef NS_ENUM(NSInteger, MPErrorCode) {
    MPErrorUnknown,
    MPErrorPermissionDenied,
    MPErrorCloudServiceCapabilityMissing,
    MPErrorNetworkConnectionFailed,
    MPErrorNotFound,
    MPErrorNotSupported
};

MP_EXTERN NSString *const MPMediaEntityPropertyPersistentID;

typedef uint64_t MPMediaEntityPersistentID;

typedef NS_OPTIONS(NSUInteger, MPMediaType) {
    MPMediaTypeMusic = 1 << 0,
    MPMediaTypePodcast = 1 << 1,
    MPMediaTypeAudioBook = 1 << 2,
    MPMediaTypeAudioITunesU = 1 << 3,
    MPMediaTypeAnyAudio = 0x00ff,
    MPMediaTypeMovie = 1 << 8,
    MPMediaTypeTVShow = 1 << 9,
    MPMediaTypeVideoPodcast = 1 << 10,
    MPMediaTypeMusicVideo = 1 << 11,
    MPMediaTypeVideoITunesU = 1 << 12,
    MPMediaTypeHomeVideo = 1 << 13,
    MPMediaTypeAnyVideo = 0xff00,
    MPMediaTypeAny = ~0UL
};

typedef NS_ENUM(NSInteger, MPMediaGrouping) {
    MPMediaGroupingTitle,
    MPMediaGroupingAlbum,
    MPMediaGroupingArtist,
    MPMediaGroupingAlbumArtist,
    MPMediaGroupingComposer,
    MPMediaGroupingGenre,
    MPMediaGroupingPlaylist,
    MPMediaGroupingPodcastTitle
};

typedef NS_ENUM(NSInteger, MPMediaPredicateComparison) {
    MPMediaPredicateComparisonEqualTo,
    MPMediaPredicateComparisonContains
};

typedef NS_ENUM(NSInteger, MPMediaLibraryAuthorizationStatus) {
    MPMediaLibraryAuthorizationStatusNotDetermined = 0,
    MPMediaLibraryAuthorizationStatusDenied,
    MPMediaLibraryAuthorizationStatusRestricted,
    MPMediaLibraryAuthorizationStatusAuthorized
};

@interface MPMediaEntity : NSObject <NSSecureCoding>
+ (BOOL) canFilterByProperty: (NSString *) property;
@property(readonly) MPMediaEntityPersistentID persistentID;
- (nullable id) valueForProperty: (NSString *) property;
- (nullable id) objectForKeyedSubscript: (id) key;
- (void) enumerateValuesForProperties: (NSSet<NSString *> *) properties usingBlock: (void (^)(NSString *property, id value, BOOL *stop)) block;
@end

// Without a library there are no items, so the properties that read single values are left out.
@interface MPMediaItem : MPMediaEntity <NSCopying>
+ (NSString *) persistentIDPropertyForGroupingType: (MPMediaGrouping) groupingType;
+ (NSString *) titlePropertyForGroupingType: (MPMediaGrouping) groupingType;
@end

@interface MPMediaPredicate : NSObject <NSSecureCoding>
@end

@interface MPMediaPropertyPredicate : MPMediaPredicate {
    id _value;
    NSString *_property;
    MPMediaPredicateComparison _comparisonType;
}
+ (MPMediaPropertyPredicate *) predicateWithValue: (nullable id) value forProperty: (NSString *) property;
+ (MPMediaPropertyPredicate *) predicateWithValue: (nullable id) value forProperty: (NSString *) property comparisonType: (MPMediaPredicateComparison) comparisonType;
@property(readonly, copy) NSString *property;
@property(readonly, copy, nullable) id value;
@property(readonly) MPMediaPredicateComparison comparisonType;
@end

@interface MPMediaQuery : NSObject <NSSecureCoding, NSCopying> {
    NSSet *_filterPredicates;
    MPMediaGrouping _groupingType;
}
- (instancetype) initWithFilterPredicates: (nullable NSSet<MPMediaPredicate *> *) filterPredicates;
@property(strong, nullable) NSSet<MPMediaPredicate *> *filterPredicates;
- (void) addFilterPredicate: (MPMediaPredicate *) predicate;
- (void) removeFilterPredicate: (MPMediaPredicate *) predicate;
@property MPMediaGrouping groupingType;
@property(readonly, nullable) NSArray<MPMediaItem *> *items;
@property(readonly, nullable) NSArray *collections;
@property(readonly, nullable) NSArray *itemSections;
@property(readonly, nullable) NSArray *collectionSections;
+ (MPMediaQuery *) albumsQuery;
+ (MPMediaQuery *) artistsQuery;
+ (MPMediaQuery *) songsQuery;
+ (MPMediaQuery *) playlistsQuery;
+ (MPMediaQuery *) podcastsQuery;
+ (MPMediaQuery *) audiobooksQuery;
+ (MPMediaQuery *) compilationsQuery;
+ (MPMediaQuery *) composersQuery;
+ (MPMediaQuery *) genresQuery;
@end

@class MPMediaPlaylist, MPMediaPlaylistCreationMetadata;

@interface MPMediaLibrary : NSObject <NSSecureCoding> {
    NSDate *_lastModifiedDate;
}
+ (MPMediaLibrary *) defaultMediaLibrary;
@property(readonly) NSDate *lastModifiedDate;
- (void) beginGeneratingLibraryChangeNotifications;
- (void) endGeneratingLibraryChangeNotifications;
+ (MPMediaLibraryAuthorizationStatus) authorizationStatus;
+ (void) requestAuthorization: (void (^)(MPMediaLibraryAuthorizationStatus status)) completionHandler;
- (void) addItemWithProductID: (NSString *) productID completionHandler: (void (^_Nullable)(NSArray<MPMediaEntity *> *_Nullable entities, NSError *_Nullable error)) completionHandler;
- (void) getPlaylistWithUUID: (NSUUID *) uuid creationMetadata: (nullable MPMediaPlaylistCreationMetadata *) creationMetadata completionHandler: (void (^)(MPMediaPlaylist *_Nullable playlist, NSError *_Nullable error)) completionHandler;
@end

typedef NS_ENUM(NSInteger, MPMusicPlaybackState) {
    MPMusicPlaybackStateStopped,
    MPMusicPlaybackStatePlaying,
    MPMusicPlaybackStatePaused,
    MPMusicPlaybackStateInterrupted,
    MPMusicPlaybackStateSeekingForward,
    MPMusicPlaybackStateSeekingBackward
};

typedef NS_ENUM(NSInteger, MPMusicRepeatMode) {
    MPMusicRepeatModeDefault,
    MPMusicRepeatModeNone,
    MPMusicRepeatModeOne,
    MPMusicRepeatModeAll
};

typedef NS_ENUM(NSInteger, MPMusicShuffleMode) {
    MPMusicShuffleModeDefault,
    MPMusicShuffleModeOff,
    MPMusicShuffleModeSongs,
    MPMusicShuffleModeAlbums
};

@protocol MPMediaPlayback
- (void) prepareToPlay;
@property(readonly) BOOL isPreparedToPlay;
- (void) play;
- (void) pause;
- (void) stop;
@property NSTimeInterval currentPlaybackTime;
@property float currentPlaybackRate;
- (void) beginSeekingForward;
- (void) beginSeekingBackward;
- (void) endSeeking;
@end

@interface MPMusicPlayerQueueDescriptor : NSObject <NSSecureCoding>
@end

@interface MPMusicPlayerStoreQueueDescriptor : MPMusicPlayerQueueDescriptor {
    NSArray *_storeIDs;
    NSString *_startItemID;
    NSMutableDictionary *_startTimes;
    NSMutableDictionary *_endTimes;
}
- (instancetype) initWithStoreIDs: (nullable NSArray<NSString *> *) storeIDs;
@property(copy, nullable) NSArray<NSString *> *storeIDs;
@property(copy, nullable) NSString *startItemID;
- (void) setStartTime: (NSTimeInterval) startTime forItemWithStoreID: (NSString *) storeID;
- (void) setEndTime: (NSTimeInterval) endTime forItemWithStoreID: (NSString *) storeID;
@end

@protocol MPSystemMusicPlayerController <NSObject>
- (void) openToPlayQueueDescriptor: (MPMusicPlayerQueueDescriptor *) queueDescriptor;
@end

@class MPMediaItemCollection, MPMusicPlayerApplicationController;

@interface MPMusicPlayerController : NSObject <MPMediaPlayback> {
    MPMusicRepeatMode _repeatMode;
    MPMusicShuffleMode _shuffleMode;
}
@property(class, readonly) MPMusicPlayerController *applicationMusicPlayer;
@property(class, readonly) MPMusicPlayerApplicationController *applicationQueuePlayer;
@property(class, readonly) MPMusicPlayerController<MPSystemMusicPlayerController> *systemMusicPlayer;
@property(class, readonly) MPMusicPlayerController *iPodMusicPlayer;
@property(readonly) MPMusicPlaybackState playbackState;
@property MPMusicRepeatMode repeatMode;
@property MPMusicShuffleMode shuffleMode;
@property float volume;
@property(copy, nullable) MPMediaItem *nowPlayingItem;
@property(readonly) NSUInteger indexOfNowPlayingItem;
- (void) setQueueWithQuery: (MPMediaQuery *) query;
- (void) setQueueWithItemCollection: (MPMediaItemCollection *) itemCollection;
- (void) setQueueWithStoreIDs: (NSArray<NSString *> *) storeIDs;
- (void) setQueueWithDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor;
- (void) prependQueueDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor;
- (void) appendQueueDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor;
- (void) prepareToPlayWithCompletionHandler: (void (^)(NSError *_Nullable error)) completionHandler;
- (void) skipToNextItem;
- (void) skipToBeginning;
- (void) skipToPreviousItem;
- (void) beginGeneratingPlaybackNotifications;
- (void) endGeneratingPlaybackNotifications;
@end

@interface MPMusicPlayerControllerQueue : NSObject
@property(readonly, copy) NSArray<MPMediaItem *> *items;
@end

@interface MPMusicPlayerControllerMutableQueue : MPMusicPlayerControllerQueue
- (void) insertQueueDescriptor: (MPMusicPlayerQueueDescriptor *) queueDescriptor afterItem: (nullable MPMediaItem *) item;
- (void) removeItem: (MPMediaItem *) item;
@end

@interface MPMusicPlayerApplicationController : MPMusicPlayerController
- (void) performQueueTransaction: (void (^)(MPMusicPlayerControllerMutableQueue *queue)) queueTransaction completionHandler: (void (^)(MPMusicPlayerControllerQueue *queue, NSError *_Nullable error)) completionHandler;
@end

#if TARGET_OS_IPHONE
@interface MPVolumeView : UIView
@property (nonatomic) BOOL showsVolumeSlider;
@property (nonatomic) BOOL showsRouteButton;
@property (nonatomic, readonly, getter=areWirelessRoutesAvailable) BOOL wirelessRoutesAvailable;
@property (nonatomic, readonly, getter=isWirelessRouteActive) BOOL wirelessRouteActive;
- (void)setMinimumVolumeSliderImage:(nullable UIImage *)image forState:(UIControlState)state;
- (void)setMaximumVolumeSliderImage:(nullable UIImage *)image forState:(UIControlState)state;
- (void)setVolumeThumbImage:(nullable UIImage *)image forState:(UIControlState)state;
- (void)setRouteButtonImage:(nullable UIImage *)image forState:(UIControlState)state;
@end
#endif

NS_ASSUME_NONNULL_END

#endif
