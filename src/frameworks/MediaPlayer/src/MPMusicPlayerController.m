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

#import <MediaPlayer/MediaPlayer.h>

// The music players, as observed with the public API on macOS 26.7.3 with nothing to play: they accept every call, stay
// stopped and fail to prepare. Test: tests/src/mediaplayer_library.m

@implementation MPMusicPlayerQueueDescriptor

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}

- (void) encodeWithCoder: (NSCoder *) coder {
}

@end

static id ofClass(id object, Class class) {
    return [object isKindOfClass: class] ? object : nil;
}

@implementation MPMusicPlayerStoreQueueDescriptor

@synthesize storeIDs = _storeIDs, startItemID = _startItemID;

- (instancetype) init {
    return [self initWithStoreIDs: nil];
}

- (instancetype) initWithStoreIDs: (NSArray *) storeIDs {
    self = [super init];
    if (self) {
        _storeIDs = [storeIDs copy];
        _startTimes = [[NSMutableDictionary alloc] init];
        _endTimes = [[NSMutableDictionary alloc] init];
    }
    return self;
}

- (void) dealloc {
    [_storeIDs release];
    [_startItemID release];
    [_startTimes release];
    [_endTimes release];
    [super dealloc];
}

- (void) setStartTime: (NSTimeInterval) startTime forItemWithStoreID: (NSString *) storeID {
    _startTimes[storeID] = @(startTime);
}

- (void) setEndTime: (NSTimeInterval) endTime forItemWithStoreID: (NSString *) storeID {
    _endTimes[storeID] = @(endTime);
}

- (BOOL) isEqual: (id) object {
    if (![object isKindOfClass: [MPMusicPlayerStoreQueueDescriptor class]])
        return NO;
    MPMusicPlayerStoreQueueDescriptor *other = object;
    return (_storeIDs == other->_storeIDs || [_storeIDs isEqual: other->_storeIDs])
        && (_startItemID == other->_startItemID || [_startItemID isEqual: other->_startItemID])
        && [_startTimes isEqual: other->_startTimes] && [_endTimes isEqual: other->_endTimes];
}

- (NSUInteger) hash {
    return [_storeIDs hash];
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    NSSet *lists = [NSSet setWithObjects: [NSArray class], [NSString class], nil];
    NSSet *times = [NSSet setWithObjects: [NSDictionary class], [NSString class], [NSNumber class], nil];
    // Darling's unarchiver does not hold property list values to the classes.
    self = [self initWithStoreIDs: ofClass([coder decodeObjectOfClasses: lists forKey: @"storeIDs"], [NSArray class])];
    if (self) {
        _startItemID = [ofClass([coder decodeObjectOfClass: [NSString class] forKey: @"startItemID"], [NSString class]) copy];
        [_startTimes addEntriesFromDictionary: ofClass([coder decodeObjectOfClasses: times forKey: @"startTimes"], [NSDictionary class]) ?: @{}];
        [_endTimes addEntriesFromDictionary: ofClass([coder decodeObjectOfClasses: times forKey: @"endTimes"], [NSDictionary class]) ?: @{}];
    }
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: _storeIDs forKey: @"storeIDs"];
    [coder encodeObject: _startItemID forKey: @"startItemID"];
    [coder encodeObject: _startTimes forKey: @"startTimes"];
    [coder encodeObject: _endTimes forKey: @"endTimes"];
}

@end

// The queue never has items, so there is nothing to put a descriptor after or to remove.
@implementation MPMusicPlayerControllerQueue

- (NSArray *) items {
    return @[];
}

@end

@implementation MPMusicPlayerControllerMutableQueue

- (void) insertQueueDescriptor: (MPMusicPlayerQueueDescriptor *) queueDescriptor afterItem: (MPMediaItem *) item {
}

- (void) removeItem: (MPMediaItem *) item {
}

@end

@interface MPMusicPlayerSystemController : MPMusicPlayerController <MPSystemMusicPlayerController>
@end

@implementation MPMusicPlayerSystemController

- (void) openToPlayQueueDescriptor: (MPMusicPlayerQueueDescriptor *) queueDescriptor {
}

@end

static NSError *failure(NSInteger code) {
    return [NSError errorWithDomain: @"MPMusicPlayerControllerErrorDomain" code: code userInfo: nil];
}

@implementation MPMusicPlayerController

@synthesize repeatMode = _repeatMode, shuffleMode = _shuffleMode;

+ (MPMusicPlayerController *) applicationMusicPlayer {
    return [self applicationQueuePlayer];
}

+ (MPMusicPlayerApplicationController *) applicationQueuePlayer {
    static MPMusicPlayerApplicationController *player;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        player = [[MPMusicPlayerApplicationController alloc] init];
    });
    return player;
}

+ (MPMusicPlayerController<MPSystemMusicPlayerController> *) systemMusicPlayer {
    static MPMusicPlayerSystemController *player;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        player = [[MPMusicPlayerSystemController alloc] init];
    });
    return player;
}

+ (MPMusicPlayerController *) iPodMusicPlayer {
    return [self systemMusicPlayer];
}

- (instancetype) init {
    self = [super init];
    if (self) {
        _repeatMode = MPMusicRepeatModeNone;
        _shuffleMode = MPMusicShuffleModeOff;
    }
    return self;
}

- (void) prepareToPlayWithCompletionHandler: (void (^)(NSError *error)) completionHandler {
    dispatch_async(dispatch_get_main_queue(), ^{
        completionHandler(failure(1));
    });
}

- (MPMusicPlaybackState) playbackState {
    return MPMusicPlaybackStateStopped;
}

- (BOOL) isPreparedToPlay {
    return NO;
}

- (NSTimeInterval) currentPlaybackTime {
    return 0;
}

- (float) currentPlaybackRate {
    return 0;
}

- (float) volume {
    return 0;
}

- (MPMediaItem *) nowPlayingItem {
    return nil;
}

- (NSUInteger) indexOfNowPlayingItem {
    return 0;
}

- (void) prepareToPlay {
}

- (void) play {
}

- (void) pause {
}

- (void) stop {
}

- (void) beginSeekingForward {
}

- (void) beginSeekingBackward {
}

- (void) endSeeking {
}

- (void) skipToNextItem {
}

- (void) skipToBeginning {
}

- (void) skipToPreviousItem {
}

- (void) beginGeneratingPlaybackNotifications {
}

- (void) endGeneratingPlaybackNotifications {
}

- (void) setCurrentPlaybackTime: (NSTimeInterval) time {
}

- (void) setCurrentPlaybackRate: (float) rate {
}

- (void) setVolume: (float) volume {
}

- (void) setNowPlayingItem: (MPMediaItem *) item {
}

- (void) setQueueWithQuery: (MPMediaQuery *) query {
}

- (void) setQueueWithItemCollection: (MPMediaItemCollection *) itemCollection {
}

- (void) setQueueWithStoreIDs: (NSArray *) storeIDs {
}

- (void) setQueueWithDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor {
}

- (void) prependQueueDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor {
}

- (void) appendQueueDescriptor: (MPMusicPlayerQueueDescriptor *) descriptor {
}

@end

@implementation MPMusicPlayerApplicationController

// Both blocks run before this returns, as on macOS.
- (void) performQueueTransaction: (void (^)(MPMusicPlayerControllerMutableQueue *queue)) queueTransaction completionHandler: (void (^)(MPMusicPlayerControllerQueue *queue, NSError *error)) completionHandler {
    queueTransaction([[[MPMusicPlayerControllerMutableQueue alloc] init] autorelease]);
    completionHandler([[[MPMusicPlayerControllerQueue alloc] init] autorelease], failure(10));
}

@end
