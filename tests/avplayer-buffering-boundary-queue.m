// Copyright (C) 2026 Darling Developers
//
// Tests AVPlayerItem buffering state and KVO, AVPlayer boundary time observers,
// AVQueuePlayer queue management and auto-advance, and AVMakeRectWithAspectRatioInsideRect.
//
// Fixture: tests/avplayer-fixtures/redblue-h264.mp4 (64x48, 10 fps, 1.2 s H.264).
// Build:
//   guest-cc.sh -a x86_64 -o avplayer-buffering-boundary-queue \
//     tests/avplayer-buffering-boundary-queue.m \
//     -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreGraphics
// Exits 0 if everything passed, 77 if media cannot be opened, 1 on failure.

#import <AVFoundation/AVFoundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static double nowSeconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static BOOL spin(double timeout, BOOL (^condition)(void))
{
    double end = nowSeconds() + timeout;
    while (nowSeconds() < end) {
        if (condition && condition())
            return YES;
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    }
    return condition ? condition() : YES;
}

static BOOL rectNear(CGRect a, CGRect b)
{
    return fabs(a.origin.x - b.origin.x) < 1e-4 &&
           fabs(a.origin.y - b.origin.y) < 1e-4 &&
           fabs(a.size.width - b.size.width) < 1e-4 &&
           fabs(a.size.height - b.size.height) < 1e-4;
}

@interface BufferingKVOObserver : NSObject {
@public
    NSMutableSet *seenKeys;
}
@end

@implementation BufferingKVOObserver

- (instancetype)init
{
    if ((self = [super init]))
        seenKeys = [[NSMutableSet alloc] init];
    return self;
}

- (void)dealloc
{
    [seenKeys release];
    [super dealloc];
}

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
    [seenKeys addObject:keyPath];
}

@end

static void testBufferingState(NSString *path)
{
    NSURL *url = [NSURL fileURLWithPath:path];
    AVPlayerItem *item = [AVPlayerItem playerItemWithURL:url];

    CHECK(![item isPlaybackLikelyToKeepUp], "unknown item: playbackLikelyToKeepUp is NO");
    CHECK(![item isPlaybackBufferFull], "unknown item: playbackBufferFull is NO");
    CHECK([item isPlaybackBufferEmpty], "unknown item: playbackBufferEmpty is YES");
    CHECK([[item loadedTimeRanges] count] == 0, "unknown item: loadedTimeRanges is empty");
    CHECK([[item seekableTimeRanges] count] == 0, "unknown item: seekableTimeRanges is empty");

    NSArray *keys = @[
        @"playbackLikelyToKeepUp",
        @"playbackBufferFull",
        @"playbackBufferEmpty",
        @"loadedTimeRanges",
        @"seekableTimeRanges"
    ];
    BufferingKVOObserver *kvo = [[[BufferingKVOObserver alloc] init] autorelease];
    for (NSString *key in keys)
        [item addObserver:kvo forKeyPath:key options:NSKeyValueObservingOptionNew context:NULL];

    AVPlayer *player = [AVPlayer playerWithPlayerItem:item];
    CHECK(spin(3.0, ^BOOL { return [item status] == AVPlayerItemStatusReadyToPlay; }), "item becomes ready");

    for (NSString *key in keys) {
        CHECK([kvo->seenKeys containsObject:key], "KVO fired for %s", [key UTF8String]);
        [item removeObserver:kvo forKeyPath:key];
    }

    CHECK([item isPlaybackLikelyToKeepUp], "ready item: playbackLikelyToKeepUp is YES");
    CHECK([item isPlaybackBufferFull], "ready item: playbackBufferFull is YES");
    CHECK(![item isPlaybackBufferEmpty], "ready item: playbackBufferEmpty is NO");

    NSArray<NSValue *> *loaded = [item loadedTimeRanges];
    NSArray<NSValue *> *seekable = [item seekableTimeRanges];
    CHECK([loaded count] == 1, "ready item: 1 loadedTimeRange (got %lu)", (unsigned long)[loaded count]);
    CHECK([seekable count] == 1, "ready item: 1 seekableTimeRange (got %lu)", (unsigned long)[seekable count]);
    if ([loaded count] == 1 && [seekable count] == 1) {
        CMTimeRange lr = [[loaded objectAtIndex:0] CMTimeRangeValue];
        CMTimeRange sr = [[seekable objectAtIndex:0] CMTimeRangeValue];
        double dur = CMTimeGetSeconds([item duration]);
        CHECK(CMTimeCompare(lr.start, kCMTimeZero) == 0, "loaded start is 0");
        CHECK(fabs(CMTimeGetSeconds(lr.duration) - dur) < 0.01, "loaded duration matches item duration");
        CHECK(CMTimeCompare(sr.start, kCMTimeZero) == 0, "seekable start is 0");
        CHECK(fabs(CMTimeGetSeconds(sr.duration) - dur) < 0.01, "seekable duration matches item duration");
    }
    (void)player;

    AVPlayerItem *badItem = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:@"/nonexistent/missing.mp4"]];
    AVPlayer *badPlayer = [AVPlayer playerWithPlayerItem:badItem];
    CHECK(spin(3.0, ^BOOL { return [badItem status] == AVPlayerItemStatusFailed; }), "missing item fails");
    CHECK(![badItem isPlaybackLikelyToKeepUp], "failed item: playbackLikelyToKeepUp is NO");
    CHECK(![badItem isPlaybackBufferFull], "failed item: playbackBufferFull is NO");
    CHECK([badItem isPlaybackBufferEmpty], "failed item: playbackBufferEmpty is YES");
    CHECK([[badItem loadedTimeRanges] count] == 0, "failed item: loadedTimeRanges is empty");
    CHECK([[badItem seekableTimeRanges] count] == 0, "failed item: seekableTimeRanges is empty");
    (void)badPlayer;
}

static void testBoundaryObserver(NSString *path)
{
    NSURL *url = [NSURL fileURLWithPath:path];
    AVPlayer *player = [AVPlayer playerWithURL:url];
    CHECK(spin(3.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; }), "boundary player becomes ready");

    // Edge cases: empty times, invalid times, nil block must not crash.
    id inert1 = [player addBoundaryTimeObserverForTimes:@[] queue:nil usingBlock:^{}];
    id inert2 = [player addBoundaryTimeObserverForTimes:@[[NSValue valueWithCMTime:kCMTimeInvalid], [NSValue valueWithCMTime:kCMTimeIndefinite]] queue:nil usingBlock:^{}];
    id inert3 = [player addBoundaryTimeObserverForTimes:@[[NSValue valueWithCMTime:CMTimeMakeWithSeconds(0.2, 600)]] queue:nil usingBlock:nil];
    [player removeTimeObserver:inert1];
    [player removeTimeObserver:inert2];
    [player removeTimeObserver:inert3];

    dispatch_queue_t q = dispatch_queue_create("boundary.test", DISPATCH_QUEUE_SERIAL);
    __block int hits = 0;
    NSArray *times = @[
        [NSValue valueWithCMTime:CMTimeMakeWithSeconds(0.25, 600)],
        [NSValue valueWithCMTime:CMTimeMakeWithSeconds(0.55, 600)]
    ];
    id obs = [player addBoundaryTimeObserverForTimes:times queue:q usingBlock:^{
        __sync_fetch_and_add(&hits, 1);
    }];

    // Seek past 0.25s while paused must not fire.
    __block BOOL sought = NO;
    [player seekToTime:CMTimeMakeWithSeconds(0.4, 600) completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek past boundary finishes");
    spin(0.1, nil);
    CHECK(__sync_fetch_and_add(&hits, 0) == 0, "seeking past boundary while paused does not fire (got %d)", hits);

    // Seek back to 0.0s re-arms both boundaries; playing crosses both exactly once.
    sought = NO;
    [player seekToTime:kCMTimeZero completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek back to 0 finishes");
    [player play];
    CHECK(spin(3.0, ^BOOL { return __sync_fetch_and_add(&hits, 0) >= 2; }), "playing crosses both boundaries (got %d)", hits);
    [player pause];
    dispatch_sync(q, ^{});
    CHECK(__sync_fetch_and_add(&hits, 0) == 2, "boundary observer fired exactly twice (got %d)", hits);

    // Remove observer, drain queue, seek back to 0, play again: must not fire again.
    [player removeTimeObserver:obs];
    dispatch_sync(q, ^{});
    int countAfterRemove = __sync_fetch_and_add(&hits, 0);
    sought = NO;
    [player seekToTime:kCMTimeZero completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek to 0 after removeTimeObserver finishes");
    [player play];
    spin(0.7, nil);
    [player pause];
    dispatch_sync(q, ^{});
    CHECK(__sync_fetch_and_add(&hits, 0) == countAfterRemove, "removed boundary observer stops firing (before %d, after %d)", countAfterRemove, hits);

    // Seek forward past a boundary while playing must not fire.
    sought = NO;
    [player seekToTime:kCMTimeZero completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek to 0 before playing-seek test finishes");
    __block int seekWhilePlayingHits = 0;
    id obs2 = [player addBoundaryTimeObserverForTimes:@[[NSValue valueWithCMTime:CMTimeMakeWithSeconds(0.45, 600)]] queue:q usingBlock:^{
        __sync_fetch_and_add(&seekWhilePlayingHits, 1);
    }];
    [player play];
    CHECK(spin(2.0, ^BOOL { return CMTimeGetSeconds([player currentTime]) > 0.08; }), "player advances before forward seek");
    sought = NO;
    [player seekToTime:CMTimeMakeWithSeconds(0.75, 600) completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "forward seek while playing finishes");
    spin(0.15, nil);
    [player pause];
    [player removeTimeObserver:obs2];
    dispatch_sync(q, ^{});
    CHECK(__sync_fetch_and_add(&seekWhilePlayingHits, 0) == 0, "seeking forward past boundary while playing does not fire (got %d)", seekWhilePlayingHits);

    dispatch_release(q);
}

// A playing queue goes on playing when its current item is skipped or removed, or when an observer sets the rate at the end.
static void testQueueContinues(NSString *path)
{
    NSMutableArray *items = [NSMutableArray array];
    for (int i = 0; i < 4; i++)
        [items addObject:[AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]]];
    AVQueuePlayer *player = [AVQueuePlayer queuePlayerWithItems:items];
    [player advanceToNextItem];
    CHECK([player currentItem] == items[1] && [player rate] == 0, "a paused queue stays paused when it advances");
    [player play];
    [player advanceToNextItem];
    CHECK([player currentItem] == items[2] && [player rate] == 1, "a playing queue plays the next item (rate %g)", [player rate]);
    [player removeItem:items[2]];
    CHECK([player currentItem] == items[3] && [player rate] == 1, "a playing queue plays on without its current item (rate %g)", [player rate]);
    [player removeAllItems];
    CHECK([player rate] == 0, "an empty queue does not play");

    AVPlayerItem *first = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]];
    AVPlayerItem *second = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]];
    player = [AVQueuePlayer queuePlayerWithItems:@[first, second]];
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:AVPlayerItemDidPlayToEndTimeNotification object:first queue:nil
                                                                usingBlock:^(NSNotification *note) { [player setRate:0.5]; }];
    [player play];
    CHECK(spin(6.0, ^BOOL { return [player currentItem] == second; }), "the queue advances at the end");
    CHECK([player rate] == 0.5, "the rate set at the end is the rate of the next item (rate %g)", [player rate]);
    [[NSNotificationCenter defaultCenter] removeObserver:observer];
    [player pause];
}

static void testQueuePlayer(NSString *path)
{
    NSURL *url = [NSURL fileURLWithPath:path];
    AVPlayerItem *i1 = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *i2 = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *i3 = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *i4 = [AVPlayerItem playerItemWithURL:url];

    AVQueuePlayer *qp = [AVQueuePlayer queuePlayerWithItems:@[i1, i2]];
    CHECK([qp isKindOfClass:[AVPlayer class]], "AVQueuePlayer is a subclass of AVPlayer");
    CHECK([qp actionAtItemEnd] == AVPlayerActionAtItemEndAdvance, "AVQueuePlayer defaults to ActionAtItemEndAdvance");
    CHECK([qp currentItem] == i1, "initial currentItem is item 1");
    CHECK([[qp items] isEqualToArray:(@[i1, i2])], "initial items are [i1, i2]");

    CHECK(![qp canInsertItem:nil afterItem:nil], "cannot insert nil");
    CHECK(![qp canInsertItem:i1 afterItem:nil], "cannot insert duplicate item");
    CHECK([qp canInsertItem:i3 afterItem:i1], "can insert new item after i1");

    [qp insertItem:i3 afterItem:i1];
    CHECK([[qp items] isEqualToArray:(@[i1, i3, i2])], "insertItem:afterItem: inserts in middle");

    [qp insertItem:i4 afterItem:nil];
    CHECK([[qp items] isEqualToArray:(@[i1, i3, i2, i4])], "insertItem:afterItem:nil appends to end");

    AVPlayerItem *unknownAfter = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *i5 = [AVPlayerItem playerItemWithURL:url];
    [qp insertItem:i5 afterItem:unknownAfter];
    CHECK([[qp items] isEqualToArray:(@[i1, i3, i2, i4, i5])], "insertItem:afterItem: with unknown afterItem appends to end");

    // replaceCurrentItemWithPlayerItem: moving an existing queued item to front must keep it alive and deduplicated.
    [qp replaceCurrentItemWithPlayerItem:i5];
    CHECK([qp currentItem] == i5 && [[qp items] isEqualToArray:(@[i5, i3, i2, i4])], "replaceCurrentItemWithPlayerItem: moves queued item to front");
    [qp replaceCurrentItemWithPlayerItem:i1];
    CHECK([qp currentItem] == i1 && [[qp items] isEqualToArray:(@[i1, i3, i2, i4])], "replaceCurrentItemWithPlayerItem: replaces head");

    [qp removeItem:i3];
    CHECK([[qp items] isEqualToArray:(@[i1, i2, i4])] && [qp currentItem] == i1, "removeItem: non-current keeps currentItem");

    [qp removeItem:i1];
    CHECK([[qp items] isEqualToArray:(@[i2, i4])] && [qp currentItem] == i2, "removeItem: current advances to next");

    [qp advanceToNextItem];
    CHECK([[qp items] isEqualToArray:(@[i4])] && [qp currentItem] == i4, "advanceToNextItem moves to i4");

    [qp removeAllItems];
    CHECK([[qp items] count] == 0 && [qp currentItem] == nil, "removeAllItems empties queue and clears currentItem");

    // Inserting into an empty queue sets currentItem.
    AVPlayerItem *a1 = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *a2 = [AVPlayerItem playerItemWithURL:url];
    [qp insertItem:a1 afterItem:nil];
    CHECK([qp currentItem] == a1 && [[qp items] count] == 1, "inserting into empty queue sets currentItem");
    [qp insertItem:a2 afterItem:nil];

    // Auto-advance on item end while playing.
    CHECK(spin(3.0, ^BOOL { return [a1 status] == AVPlayerItemStatusReadyToPlay; }), "queue item 1 becomes ready");
    __block BOOL sought = NO;
    [qp seekToTime:CMTimeMakeWithSeconds(0.95, 600) completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek near end of queue item 1");
    [qp play];
    CHECK(spin(3.0, ^BOOL { return [qp currentItem] == a2; }), "AVQueuePlayer auto-advances to item 2 at end");
    CHECK([[qp items] isEqualToArray:(@[a2])], "items after auto-advance is [a2]");
    CHECK(spin(2.0, ^BOOL { return CMTimeGetSeconds([qp currentTime]) > 0.1; }), "item 2 resumes playback after auto-advance");
    [qp pause];

    // actionAtItemEnd == AVPlayerActionAtItemEndPause must NOT auto-advance.
    AVPlayerItem *p1 = [AVPlayerItem playerItemWithURL:url];
    AVPlayerItem *p2 = [AVPlayerItem playerItemWithURL:url];
    AVQueuePlayer *qpPause = [AVQueuePlayer queuePlayerWithItems:@[p1, p2]];
    [qpPause setActionAtItemEnd:AVPlayerActionAtItemEndPause];
    CHECK(spin(3.0, ^BOOL { return [p1 status] == AVPlayerItemStatusReadyToPlay; }), "pause-mode item 1 ready");
    __block BOOL p1Ended = NO;
    id endTok = [[NSNotificationCenter defaultCenter] addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                                                                  object:p1
                                                                   queue:nil
                                                              usingBlock:^(NSNotification *n) { p1Ended = YES; }];
    sought = NO;
    [qpPause seekToTime:CMTimeMakeWithSeconds(0.95, 600) completionHandler:^(BOOL f) { sought = YES; }];
    CHECK(spin(3.0, ^BOOL { return sought; }), "seek near end of pause-mode item 1");
    [qpPause play];
    CHECK(spin(3.0, ^BOOL { return p1Ended; }), "pause-mode item 1 reaches end");
    [[NSNotificationCenter defaultCenter] removeObserver:endTok];
    spin(0.15, nil);
    CHECK([qpPause currentItem] == p1 && [[qpPause items] isEqualToArray:(@[p1, p2])], "ActionAtItemEndPause does not auto-advance");
}

static void testMakeRectWithAspectRatio(void)
{
    CGRect r1 = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(16, 9), CGRectMake(0, 0, 100, 100));
    CHECK(rectNear(r1, CGRectMake(0, 21.875, 100, 56.25)), "16:9 inside 100x100");

    CGRect r2 = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(9, 16), CGRectMake(10, 20, 100, 100));
    CHECK(rectNear(r2, CGRectMake(31.875, 20, 56.25, 100)), "9:16 inside (10,20,100,100)");

    CGRect r3 = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(4, 3), CGRectMake(5, 5, 400, 300));
    CHECK(rectNear(r3, CGRectMake(5, 5, 400, 300)), "exact aspect match");

    CGRect r4 = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(4, 3), CGRectMake(100, 100, -100, -100));
    CHECK(rectNear(r4, CGRectMake(0, 12.5, 100, 75)), "unstandardized boundingRect");

    CGRect rNull = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(16, 9), CGRectNull);
    CHECK(CGRectIsNull(rNull), "CGRectNull boundingRect returns CGRectNull");

    CGRect rZeroAspect = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(0, 9), CGRectMake(0, 0, 100, 100));
    CHECK(CGRectEqualToRect(rZeroAspect, CGRectZero), "zero aspectRatio width returns CGRectZero");

    CGRect rNegAspect = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(16, -9), CGRectMake(0, 0, 100, 100));
    CHECK(CGRectEqualToRect(rNegAspect, CGRectZero), "negative aspectRatio height returns CGRectZero");

    CGRect rZeroRect = AVMakeRectWithAspectRatioInsideRect(CGSizeMake(16, 9), CGRectZero);
    CHECK(CGRectEqualToRect(rZeroRect, CGRectZero), "CGRectZero boundingRect returns CGRectZero");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2) {
        printf("usage: avplayer-buffering-boundary-queue <fixture.mp4>\n");
        return 1;
    }
    @autoreleasepool {
        NSString *path = [NSString stringWithUTF8String:argv[1]];
        if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil] isPlayable]) {
            printf("SKIP: %s cannot be opened (no host FFmpeg?)\n", argv[1]);
            return 77;
        }
        testMakeRectWithAspectRatio();
        testBufferingState(path);
        testBoundaryObserver(path);
        testQueuePlayer(path);
        testQueueContinues(path);
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS: AVPlayer buffering, boundary observer, AVQueuePlayer, AVMakeRectWithAspectRatioInsideRect\n");
    return 0;
}
